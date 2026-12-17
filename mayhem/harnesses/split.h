// Shared by the harnesses: split the input into '\n'-separated lines and '\t'-separated fields.
#ifndef MAYHEM_SPLIT_H
#define MAYHEM_SPLIT_H
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

inline std::vector<std::string> SplitBy(const std::string& s, char sep) {
  std::vector<std::string> out;
  size_t start = 0;
  for (;;) {
    const size_t at = s.find(sep, start);
    if (at == std::string::npos) {
      out.push_back(s.substr(start));
      return out;
    }
    out.push_back(s.substr(start, at - start));
    start = at + 1;
  }
}

inline std::vector<std::string> Lines(const uint8_t* data, size_t size) {
  return SplitBy(std::string(reinterpret_cast<const char*>(data), size), '\n');
}
#endif
