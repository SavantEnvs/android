// The app config's "v8Flags" string: V8FlagArgs, V8FlagsStackSizeKb, V8FlagsDisableLazyCompile,
// BackgroundCompileStackBytes.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ns/V8Flags.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  const std::string flags(reinterpret_cast<const char*>(data), size);
  std::vector<std::string> args = nativescript::common::V8FlagArgs(flags);
  volatile size_t sink = args.size();
  sink += nativescript::common::V8FlagsStackSizeKb(flags);
  sink += nativescript::common::V8FlagsDisableLazyCompile(flags) ? 1 : 0;
  sink += nativescript::common::BackgroundCompileStackBytes(flags);
  (void)sink;
  return 0;
}
