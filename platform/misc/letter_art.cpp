// The game's word pictures as letters (port_letter_art.h).
#include "port_letter_art.h"

#include <math.h>
#include <stdlib.h>

extern "C" __attribute__((weak)) unsigned char* GXPC_TexturePackImage(const void* data, unsigned fmt, unsigned w,
                                                                      unsigned h, int* outW, int* outH);

namespace PortLetterArt {

typedef unsigned char u8;

namespace {
const unsigned kIA4 = 2, kRGB5A3 = 5; // GX_TF_*
const int kMaxW = 256, kMaxH = 52;

// How much of a digit's pixel is its coloured inside rather than its black outline.
float inside(float r, float g, float b, float a)
{
	const float most = fmaxf(r, fmaxf(g, b));
	return fminf(1.0f, fmaxf(0.0f, (most - 0.35f) / 0.3f)) * a;
}

unsigned rgb5a3Bytes(int w, int h) { return (unsigned)((w + 3) / 4) * ((h + 3) / 4) * 32; }
// Squared distances along a line to the nearest zero of f (Felzenszwalb and
// Huttenlocher's lower envelope of parabolas).
void distance1(const float* f, float* d, int n, int* v, float* z)
{
	int k = 0;
	v[0]  = 0;
	z[0]  = -1e20f;
	z[1]  = 1e20f;
	for (int q = 1; q < n; q++) {
		float s;
		while ((s = ((f[q] + q * q) - (f[v[k]] + v[k] * v[k])) / (2.0f * (q - v[k]))) <= z[k])
			k--;
		k++;
		v[k]     = q;
		z[k]     = s;
		z[k + 1] = 1e20f;
	}
	k = 0;
	for (int q = 0; q < n; q++) {
		while (z[k + 1] < q)
			k++;
		d[q] = (q - v[k]) * (q - v[k]) + f[v[k]];
	}
}

} // namespace

bool inkNew(Ink& ink, int w, int h)
{
	ink.w = w;
	ink.h = h;
	ink.v = (float*)calloc((size_t)w * h, sizeof(float));
	ink.a = (float*)calloc((size_t)w * h, sizeof(float));
	return ink.v && ink.a;
}

void inkFree(Ink& ink)
{
	free(ink.v);
	free(ink.a);
	ink.v = ink.a = nullptr;
}

unsigned ia4Bytes(int w, int h) { return (unsigned)((w + 7) / 8) * ((h + 3) / 4) * 32; }
unsigned ia8Bytes(int w, int h) { return (unsigned)((w + 3) / 4) * ((h + 3) / 4) * 32; }

bool decodeIA4(const Source& s, Ink& ink)
{
	if (!s.img || s.w <= 0 || s.w > kMaxW || s.h <= 0 || s.h > kMaxH || !inkNew(ink, s.w, s.h))
		return false;
	const u8* p = s.img;
	for (int by = 0; by < s.h; by += 4)
		for (int bx = 0; bx < s.w; bx += 8)
			for (int y = 0; y < 4; y++)
				for (int x = 0; x < 8; x++, p++)
					if (bx + x < s.w && by + y < s.h) {
						ink(bx + x, by + y)               = (*p & 15) * (*p >> 4) / 225.0f; // intensity x alpha
						ink.a[(by + y) * s.w + bx + x] = (*p >> 4) / 15.0f;
					}
	return true;
}

bool decodeRGB5A3(const Source& s, Ink& ink)
{
	if (!s.img || s.w <= 0 || s.w > kMaxW || s.h <= 0 || s.h > kMaxH || !inkNew(ink, s.w, s.h))
		return false;
	const u8* p = s.img;
	for (int by = 0; by < s.h; by += 4)
		for (int bx = 0; bx < s.w; bx += 4)
			for (int y = 0; y < 4; y++)
				for (int x = 0; x < 4; x++, p += 2) {
					if (bx + x >= s.w || by + y >= s.h)
						continue;
					const unsigned v = p[0] << 8 | p[1];
					float r, g, b, a = 1.0f;
					if (v & 0x8000) {
						r = (v >> 10 & 31) / 31.0f;
						g = (v >> 5 & 31) / 31.0f;
						b = (v & 31) / 31.0f;
					} else {
						a = (v >> 12 & 7) / 7.0f;
						r = (v >> 8 & 15) / 15.0f;
						g = (v >> 4 & 15) / 15.0f;
						b = (v & 15) / 15.0f;
					}
					ink(bx + x, by + y)            = inside(r, g, b, a);
					ink.a[(by + y) * s.w + bx + x] = a;
				}
	return true;
}

bool decodePack(const Source& s, unsigned fmt, int scale, Ink& ink)
{
	int w = 0, h = 0;
	u8* rgba = GXPC_TexturePackImage ? GXPC_TexturePackImage(s.img, fmt, s.w, s.h, &w, &h) : nullptr;
	const bool ok = rgba && w == s.w * scale && h == s.h * scale && inkNew(ink, w, h);
	for (int i = 0; ok && i < w * h; i++) {
		const u8* c = rgba + i * 4;
		ink.v[i] = fmt == kRGB5A3 ? inside(c[0] / 255.0f, c[1] / 255.0f, c[2] / 255.0f, c[3] / 255.0f)
		                          : (c[0] + c[1] + c[2]) / (3.0f * 255.0f) * (c[3] / 255.0f);
		ink.a[i] = c[3] / 255.0f;
	}
	free(rgba);
	return ok;
}

Source discPicture(const u8* file, unsigned size, unsigned fmt)
{
	Source s = { nullptr, 0, 0 };
	if (!file || size < 0x20 || file[0] != fmt)
		return s;
	const int w = file[2] << 8 | file[3], h = file[4] << 8 | file[5];
	const unsigned off = (unsigned)file[0x1C] << 24 | file[0x1D] << 16 | file[0x1E] << 8 | file[0x1F];
	if (off < 0x20 || off + (fmt == kIA4 ? ia4Bytes(w, h) : rgb5a3Bytes(w, h)) > size)
		return s;
	s.img = file + off;
	s.w   = w;
	s.h   = h;
	return s;
}

float* distances(const Ink& word)
{
	const int n = word.w > word.h ? word.w : word.h;
	float* d    = (float*)malloc(sizeof(float) * word.w * word.h);
	float* f    = (float*)malloc(sizeof(float) * n * 2);
	float* z    = (float*)malloc(sizeof(float) * (n + 1));
	int* v      = (int*)malloc(sizeof(int) * n);
	if (d && f && z && v) {
		for (int x = 0; x < word.w; x++) {
			for (int y = 0; y < word.h; y++)
				f[y] = word.at(x, y) >= 0.5f ? 0.0f : 1e20f;
			distance1(f, f + n, word.h, v, z);
			for (int y = 0; y < word.h; y++)
				d[y * word.w + x] = f[n + y];
		}
		for (int y = 0; y < word.h; y++) {
			distance1(d + y * word.w, f, word.w, v, z);
			for (int x = 0; x < word.w; x++)
				d[y * word.w + x] = sqrtf(f[x]);
		}
	} else {
		free(d);
		d = nullptr;
	}
	free(f);
	free(z);
	free(v);
	return d;
}

} // namespace PortLetterArt
