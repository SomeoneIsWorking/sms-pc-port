// RVZ disc images (Dolphin's compressed format), GameCube discs only.
// Implemented from Dolphin's docs/WiaAndRvz.md.
#ifndef SMS_PORT_RVZ_H
#define SMS_PORT_RVZ_H

#include <stdint.h>

#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace gcdisc {

class RvzImage {
public:
	// Parses the headers and tables of the RVZ stored in `fd` at `base`.
	// Returns nullptr and sets `why` if the file is not a readable GameCube RVZ.
	static std::unique_ptr<RvzImage> open(int fd, uint64_t base, std::string& why);

	uint64_t size() const { return iso_size_; }
	// Reads `size` bytes of the decoded disc at `offset`; returns bytes read.
	uint32_t read(uint64_t offset, uint8_t* out, uint32_t size);

private:
	struct Group {
		uint64_t file_offset;
		uint32_t stored_size; // 0: all zero
		bool compressed;
		uint32_t packed_size; // 0: not RVZ-packed
		uint64_t disc_offset;
		uint32_t disc_size;
	};

	RvzImage(int fd, uint64_t base) : fd_(fd), base_(base) {}
	bool load_tables(const uint8_t* head, std::string& why);
	bool decompress(const std::vector<uint8_t>& in, uint8_t* out, size_t out_size) const;
	bool decode_group(const Group& g, std::vector<uint8_t>& out) const;
	const std::vector<uint8_t>* group_data(size_t index);

	int fd_;
	uint64_t base_;
	uint64_t iso_size_ = 0;
	uint32_t compression_ = 0;
	uint32_t chunk_size_ = 0;
	uint8_t dhead_[0x80] = {};
	std::vector<Group> groups_; // sorted by disc_offset
	std::mutex cache_lock_;
	size_t cached_index_ = SIZE_MAX;
	std::vector<uint8_t> cached_;
};

} // namespace gcdisc

#endif
