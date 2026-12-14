#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace rayforge {

// Binary PPM (P6): the simplest image format there is -- a text header
// followed by raw RGB bytes.
inline std::vector<unsigned char> encode_ppm(
    int width, int height, const std::vector<unsigned char>& rgb) {
  std::string header = "P6\n" + std::to_string(width) + " " +
                       std::to_string(height) + "\n255\n";
  std::vector<unsigned char> out(header.begin(), header.end());
  out.insert(out.end(), rgb.begin(), rgb.end());
  return out;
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
