// atob/btoa core (base64::ForgivingDecode / Encode) and UTF-16 -> UTF-8 (Utf16ToExactUtf8).
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "ns/Base64.h"
#include "ns/Utf8.h"

namespace b64 = nativescript::common::base64;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::optional<std::vector<uint8_t>> decoded = b64::ForgivingDecode(data, size);
  if (decoded) {
    // Encode(decode(x)) must decode back to the same bytes.
    const std::string encoded = b64::Encode(decoded->data(), decoded->size());
    std::optional<std::vector<uint8_t>> again = b64::ForgivingDecode(
        reinterpret_cast<const uint8_t*>(encoded.data()), encoded.size());
    if (!again || *again != *decoded) abort();
  }
  std::vector<uint16_t> units(size / 2);
  for (size_t i = 0; i < units.size(); i++) {
    units[i] = static_cast<uint16_t>(data[2 * i] | (data[2 * i + 1] << 8));
  }
  std::optional<std::string> utf8 =
      nativescript::common::Utf16ToExactUtf8(units.data(), units.size());
  volatile size_t sink = utf8 ? utf8->size() : 0;
  (void)sink;
  return 0;
}
