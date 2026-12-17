// package.json parsing for require(): loader::ParsePackageJson (strict JSON scan of "main").
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "ns/loader/PackageJson.h"

using nativescript::common::loader::PackageInfo;
using nativescript::common::loader::ParsePackageJson;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  const PackageInfo info =
      ParsePackageJson(std::string_view(reinterpret_cast<const char*>(data), size));
  volatile size_t sink = info.error.size();
  if (info.main) sink += info.main->size();
  (void)sink;
  return 0;
}
