// RVZ reader for GameCube discs. See rvz.h; format from Dolphin's docs/WiaAndRvz.md.
#include "rvz.h"

#include <errno.h>
#include <string.h>

#include <algorithm>

#include <zstd.h>

#include "port_host.h"

namespace gcdisc {
namespace {

uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
uint64_t be64(const uint8_t* p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }

const uint32_t kHeadSize        = 0x48;
const uint32_t kDiscSize        = 0xDC; // wia_disc_t, up to the end of compr_data
const uint32_t kDiscTypeGC      = 1;
const uint32_t kCompressionNone = 0;
const uint32_t kCompressionZstd = 5;
const uint32_t kRawEntrySize    = 24;
const uint32_t kGroupEntrySize  = 12;
const uint32_t kSector          = 0x8000;
const uint32_t kMaxChunk        = 64u << 20;

bool pread_all(int fd, void* buf, size_t n, uint64_t off)
{
	uint8_t* b = (uint8_t*)buf;
	while (n) {
		ssize_t r = port_pread(fd, b, n, off);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return false;
		b += r;
		n -= (size_t)r;
		off += (uint64_t)r;
	}
	return true;
}

// Lagged Fibonacci generator (f = xor, j = 32, k = 521) that made the discs' padding.
class JunkGenerator {
public:
	explicit JunkGenerator(const uint8_t* seed)
	{
		for (size_t i = 0; i < 17; i++)
			buffer_[i] = be32(seed + i * 4);
		for (size_t i = 17; i < kWords; i++)
			buffer_[i] = (buffer_[i - 17] << 23) ^ (buffer_[i - 16] >> 9) ^ buffer_[i - 1];
		for (int i = 0; i < 4; i++)
			forward();
	}

	void skip(size_t bytes)
	{
		pos_ += bytes;
		while (pos_ >= kWords * 4) {
			forward();
			pos_ -= kWords * 4;
		}
	}

	void generate(uint8_t* out, size_t n)
	{
		for (size_t i = 0; i < n; i++) {
			uint32_t word = buffer_[pos_ / 4];
			static const int kShift[4] = { 24, 18, 8, 0 }; // 18 is the disc format's, not 16
			out[i] = (uint8_t)(word >> kShift[pos_ % 4]);
			if (++pos_ == kWords * 4) {
				forward();
				pos_ = 0;
			}
		}
	}

private:
	static const size_t kWords = 521;

	void forward()
	{
		for (size_t i = 0; i < 32; i++)
			buffer_[i] ^= buffer_[i + kWords - 32];
		for (size_t i = 32; i < kWords; i++)
			buffer_[i] ^= buffer_[i - 32];
	}

	uint32_t buffer_[kWords];
	size_t pos_ = 0;
};

// RVZ packing: runs of {u32 size, data} or {u32 size | 1<<31, 68-byte junk seed}.
bool unpack(const uint8_t* in, size_t in_size, uint64_t disc_offset, uint8_t* out, size_t out_size)
{
	size_t ip = 0, op = 0;
	while (ip < in_size) {
		if (in_size - ip < 4)
			return false;
		uint32_t size = be32(in + ip);
		ip += 4;
		bool junk = (size & 0x80000000u) != 0;
		size &= 0x7FFFFFFFu;
		if (size > out_size - op)
			return false;
		if (junk) {
			if (in_size - ip < 68)
				return false;
			JunkGenerator gen(in + ip);
			ip += 68;
			gen.skip((size_t)((disc_offset + op) % kSector));
			gen.generate(out + op, size);
		} else {
			if (size > in_size - ip)
				return false;
			memcpy(out + op, in + ip, size);
			ip += size;
		}
		op += size;
	}
	return op == out_size;
}

} // namespace

bool RvzImage::decompress(const std::vector<uint8_t>& in, uint8_t* out, size_t out_size) const
{
	size_t n = ZSTD_decompress(out, out_size, in.data(), in.size());
	return !ZSTD_isError(n) && n == out_size;
}

std::unique_ptr<RvzImage> RvzImage::open(int fd, uint64_t base, std::string& why)
{
	uint8_t head[kHeadSize + kDiscSize];
	if (!pread_all(fd, head, sizeof head, base) || memcmp(head, "RVZ\x01", 4) != 0) {
		why = "bad RVZ header";
		return nullptr;
	}
	std::unique_ptr<RvzImage> img(new RvzImage(fd, base));
	if (!img->load_tables(head, why))
		return nullptr;
	return img;
}

bool RvzImage::load_tables(const uint8_t* head, std::string& why)
{
	const uint8_t* disc = head + kHeadSize;
	iso_size_          = be64(head + 0x24);
	compression_       = be32(disc + 0x04);
	chunk_size_        = be32(disc + 0x0C);
	memcpy(dhead_, disc + 0x10, sizeof dhead_);
	uint32_t n_raw     = be32(disc + 0xB4);
	uint64_t raw_off   = be64(disc + 0xB8);
	uint32_t raw_size  = be32(disc + 0xC0);
	uint32_t n_groups  = be32(disc + 0xC4);
	uint64_t group_off = be64(disc + 0xC8);
	uint32_t group_sz  = be32(disc + 0xD0);
	if (be32(disc) != kDiscTypeGC) {
		why = "RVZ of a Wii disc; only GameCube discs are supported";
		return false;
	}
	if (compression_ != kCompressionNone && compression_ != kCompressionZstd) {
		why = "RVZ compression other than Zstandard; reconvert in Dolphin with Zstandard";
		return false;
	}
	if (chunk_size_ < kSector || chunk_size_ > kMaxChunk || n_raw > (1u << 16) || n_groups > (1u << 24)) {
		why = "RVZ tables out of range";
		return false;
	}
	std::vector<uint8_t> raw((size_t)n_raw * kRawEntrySize), grp((size_t)n_groups * kGroupEntrySize);
	std::vector<uint8_t> stored;
	stored.resize(raw_size);
	if (!pread_all(fd_, stored.data(), stored.size(), base_ + raw_off)
	    || !(compression_ == kCompressionNone ? (memcpy(raw.data(), stored.data(), std::min(raw.size(), stored.size())), stored.size() >= raw.size())
	                                          : decompress(stored, raw.data(), raw.size()))) {
		why = "cannot read RVZ raw data table";
		return false;
	}
	stored.resize(group_sz);
	if (!pread_all(fd_, stored.data(), stored.size(), base_ + group_off)
	    || !(compression_ == kCompressionNone ? (memcpy(grp.data(), stored.data(), std::min(grp.size(), stored.size())), stored.size() >= grp.size())
	                                          : decompress(stored, grp.data(), grp.size()))) {
		why = "cannot read RVZ group table";
		return false;
	}
	for (uint32_t r = 0; r < n_raw; r++) {
		const uint8_t* e = &raw[(size_t)r * kRawEntrySize];
		uint64_t off     = be64(e);
		uint64_t end     = off + be64(e + 8);
		uint32_t first   = be32(e + 16);
		uint32_t count   = be32(e + 20);
		off -= off % kSector; // the first entry starts at 0x80 but holds data from 0
		if (end > iso_size_ || (uint64_t)first + count > n_groups) {
			why = "RVZ raw data entry out of range";
			return false;
		}
		for (uint32_t k = 0; k < count; k++) {
			const uint8_t* g = &grp[(size_t)(first + k) * kGroupEntrySize];
			Group out;
			out.disc_offset  = off + (uint64_t)k * chunk_size_;
			if (out.disc_offset >= end) {
				why = "RVZ group outside its raw data entry";
				return false;
			}
			out.disc_size    = (uint32_t)std::min<uint64_t>(chunk_size_, end - out.disc_offset);
			out.file_offset  = (uint64_t)be32(g) * 4;
			out.compressed   = (be32(g + 4) & 0x80000000u) != 0;
			out.stored_size  = be32(g + 4) & 0x7FFFFFFFu;
			out.packed_size  = be32(g + 8);
			groups_.push_back(out);
		}
	}
	std::sort(groups_.begin(), groups_.end(), [](const Group& a, const Group& b) { return a.disc_offset < b.disc_offset; });
	return true;
}

bool RvzImage::decode_group(const Group& g, std::vector<uint8_t>& out) const
{
	out.assign(g.disc_size, 0);
	if (g.stored_size == 0)
		return true;
	std::vector<uint8_t> stored(g.stored_size);
	if (!pread_all(fd_, stored.data(), stored.size(), base_ + g.file_offset))
		return false;
	size_t plain_size = g.packed_size ? g.packed_size : g.disc_size;
	std::vector<uint8_t> plain;
	if (g.compressed && compression_ == kCompressionZstd) {
		plain.resize(plain_size);
		if (!decompress(stored, plain.data(), plain.size()))
			return false;
	} else {
		if (stored.size() < plain_size)
			return false;
		stored.resize(plain_size); // NONE may carry padding
		plain.swap(stored);
	}
	if (!g.packed_size) {
		out.swap(plain);
		return true;
	}
	return unpack(plain.data(), plain.size(), g.disc_offset, out.data(), out.size());
}

const std::vector<uint8_t>* RvzImage::group_data(size_t index)
{
	if (index != cached_index_) {
		cached_index_ = SIZE_MAX;
		if (!decode_group(groups_[index], cached_))
			return nullptr;
		cached_index_ = index;
	}
	return &cached_;
}

uint32_t RvzImage::read(uint64_t offset, uint8_t* out, uint32_t size)
{
	std::lock_guard<std::mutex> lock(cache_lock_);
	uint32_t done = 0;
	while (done < size) {
		uint64_t pos = offset + done;
		auto it      = std::upper_bound(groups_.begin(), groups_.end(), pos, [](uint64_t p, const Group& g) { return p < g.disc_offset; });
		uint32_t n   = size - done;
		if (it == groups_.begin() || pos >= (it - 1)->disc_offset + (it - 1)->disc_size) {
			// Not covered by any group: zero, up to the next group.
			if (it != groups_.end())
				n = (uint32_t)std::min<uint64_t>(n, it->disc_offset - pos);
			memset(out + done, 0, n);
		} else {
			const Group& g                  = *(it - 1);
			const std::vector<uint8_t>* data = group_data((size_t)(it - 1 - groups_.begin()));
			if (!data)
				return done;
			uint32_t in = (uint32_t)(pos - g.disc_offset);
			n           = std::min(n, g.disc_size - in);
			memcpy(out + done, data->data() + in, n);
		}
		done += n;
	}
	if (offset < sizeof dhead_)
		memcpy(out, dhead_ + offset, (size_t)std::min<uint64_t>(size, sizeof dhead_ - offset));
	return done;
}

} // namespace gcdisc
