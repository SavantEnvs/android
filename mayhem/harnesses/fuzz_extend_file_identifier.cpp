// tns::ExtendFileIdentifier: the Java-identifier form of a JS file path used for extend() class names.
#include <cstddef>
#include <cstdint>
#include <string>

#include "ExtendFileIdentifier.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  const std::string id =
      tns::ExtendFileIdentifier(std::string(reinterpret_cast<const char*>(data), size));
  volatile size_t sink = id.size();
  (void)sink;
  return 0;
}
