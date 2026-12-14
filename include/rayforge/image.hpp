#pragma once
#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace rayforge {

// ---- PPM -----------------------------------------------------------------
// Binary PPM (P6): a text header followed by raw RGB bytes.
inline std::vector<unsigned char> encode_ppm(
    int width, int height, const std::vector<unsigned char>& rgb) {
  std::string header = "P6\n" + std::to_string(width) + " " +
                       std::to_string(height) + "\n255\n";
  std::vector<unsigned char> out(header.begin(), header.end());
  out.insert(out.end(), rgb.begin(), rgb.end());
  return out;
}

// ---- PNG, encoded from scratch -------------------------------------------
// No zlib, no libpng. A PNG is a signature plus length/type/data/CRC
// chunks; the pixel data lives in IDAT as a zlib stream. Instead of real
// DEFLATE compression this encoder emits *stored* (uncompressed) DEFLATE
// blocks, which are a legal part of the format: each block is a header
// byte, a 16-bit length, its ones' complement, then raw bytes. Files are
// larger than a compressed PNG, but every decoder reads them and the
// encoder stays ~80 lines with zero dependencies. CRC32 and Adler32 are
// implemented here too.

inline uint32_t crc32(const unsigned char* data, size_t length) {
  static const std::array<uint32_t, 256> table = [] {
    std::array<uint32_t, 256> t{};
    for (uint32_t n = 0; n < 256; ++n) {
      uint32_t c = n;
      for (int k = 0; k < 8; ++k)
        c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
      t[n] = c;
    }
    return t;
  }();
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < length; ++i)
    crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
  return crc ^ 0xFFFFFFFFu;
}

inline uint32_t adler32(const unsigned char* data, size_t length) {
  const uint32_t mod = 65521;
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < length; ++i) {
    a = (a + data[i]) % mod;
    b = (b + a) % mod;
  }
  return (b << 16) | a;
}

namespace detail {

inline void append_u32be(std::vector<unsigned char>& out, uint32_t value) {
  out.push_back(static_cast<unsigned char>((value >> 24) & 0xFF));
  out.push_back(static_cast<unsigned char>((value >> 16) & 0xFF));
  out.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
  out.push_back(static_cast<unsigned char>(value & 0xFF));
}

inline void append_chunk(std::vector<unsigned char>& out, const char type[4],
                         const std::vector<unsigned char>& data) {
  append_u32be(out, static_cast<uint32_t>(data.size()));
  size_t crc_start = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), data.begin(), data.end());
  uint32_t crc = crc32(out.data() + crc_start, 4 + data.size());
  append_u32be(out, crc);
}

}  // namespace detail

inline std::vector<unsigned char> encode_png(
    int width, int height, const std::vector<unsigned char>& rgb) {
  // Raw scanlines: filter-type byte (0 = none) before each row.
  std::vector<unsigned char> raw;
  raw.reserve(static_cast<size_t>(height) * (1 + width * 3));
  for (int row = 0; row < height; ++row) {
    raw.push_back(0);
    const unsigned char* src =
        rgb.data() + static_cast<size_t>(row) * width * 3;
    raw.insert(raw.end(), src, src + static_cast<size_t>(width) * 3);
  }

  // zlib stream: 2-byte header, stored DEFLATE blocks (max 65535 bytes
  // each), Adler32 of the uncompressed data.
  std::vector<unsigned char> idat;
  idat.push_back(0x78);
  idat.push_back(0x01);  // no/low compression, check bits valid
  size_t offset = 0;
  while (true) {
    size_t remaining = raw.size() - offset;
    size_t block = remaining > 65535 ? 65535 : remaining;
    bool last = (offset + block == raw.size());
    idat.push_back(last ? 0x01 : 0x00);  // BFINAL bit, BTYPE = stored
    idat.push_back(static_cast<unsigned char>(block & 0xFF));
    idat.push_back(static_cast<unsigned char>((block >> 8) & 0xFF));
    uint16_t nlen = static_cast<uint16_t>(~static_cast<uint16_t>(block));
    idat.push_back(static_cast<unsigned char>(nlen & 0xFF));
    idat.push_back(static_cast<unsigned char>((nlen >> 8) & 0xFF));
    idat.insert(idat.end(), raw.begin() + static_cast<long>(offset),
                raw.begin() + static_cast<long>(offset + block));
    offset += block;
    if (last) break;
  }
  detail::append_u32be(idat, adler32(raw.data(), raw.size()));

  std::vector<unsigned char> ihdr;
  detail::append_u32be(ihdr, static_cast<uint32_t>(width));
  detail::append_u32be(ihdr, static_cast<uint32_t>(height));
  ihdr.push_back(8);  // bit depth
  ihdr.push_back(2);  // color type: truecolor RGB
  ihdr.push_back(0);  // compression method
  ihdr.push_back(0);  // filter method
  ihdr.push_back(0);  // no interlace

  std::vector<unsigned char> png = {137, 80, 78, 71, 13, 10, 26, 10};
  detail::append_chunk(png, "IHDR", ihdr);
  detail::append_chunk(png, "IDAT", idat);
  detail::append_chunk(png, "IEND", {});
  return png;
}

inline bool write_file(const std::string& path,
                       const std::vector<unsigned char>& bytes) {
  std::ofstream out(path, std::ios::binary);
  if (!out) return false;
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
  return static_cast<bool>(out);
}

}  // namespace rayforge
