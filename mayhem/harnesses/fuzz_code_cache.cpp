// On-disk V8 code-cache files ("NSCC" header, key, freshness token, payload): the input is written as
// the cache file of a fixed module, then loader::HasFreshCodeCache, FreshModuleFormat and
// LoadCodeCache read it back, as the loader does on the next launch.
#include <unistd.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

#include "FakePlatform.h"
#include "ns/AppFiles.h"
#include "ns/LoaderConfig.h"
#include "ns/loader/CodeCache.h"

using namespace nativescript::common;
using namespace nativescript::common::loader;

namespace {
std::string MakeCacheDir() {
  const char* base = std::getenv("TMPDIR");
  std::string pattern = std::string(base != nullptr && *base ? base : "/tmp");
  if (pattern.back() != '/') pattern += '/';
  pattern += "ns-code-cache-fuzz-XXXXXX";
  if (mkdtemp(pattern.data()) == nullptr) {
    std::perror("mkdtemp");
    std::abort();
  }
  return pattern;
}

CodeCacheEntry MakeEntry(CodeCacheKind kind) {
  LoaderConfig& config = fake_platform::MutableLoaderConfig();
  std::optional<CodeCacheEntry> entry =
      CodeCacheEntryFor("/data/app/m.mjs", kind, FileInfo{true, 42, "t"}, config);
  if (!entry) std::abort();
  return *entry;
}
}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  LoaderConfig& config = fake_platform::MutableLoaderConfig();
  config.appRoot = "/data/app";
  config.codeCacheEnabled = true;
  config.codeCacheDir = MakeCacheDir();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  static const CodeCacheEntry module = MakeEntry(CodeCacheKind::kEsModule);
  static const CodeCacheEntry script = MakeEntry(CodeCacheKind::kClassicScript);
  fake_platform::ClearMessages();
  volatile size_t sink = 0;
  for (const CodeCacheEntry* entry : {&module, &script}) {
    FILE* f = std::fopen(entry->file.c_str(), "wb");
    if (f == nullptr) std::abort();
    if (size > 0 && std::fwrite(data, 1, size, f) != size) std::abort();
    std::fclose(f);
    sink += HasFreshCodeCache(*entry) ? 1 : 0;
    std::optional<ModuleFormat> format = FreshModuleFormat(*entry);
    if (format) sink += static_cast<size_t>(*format);
    std::optional<CodeCacheBytes> bytes = LoadCodeCache(*entry);
    if (bytes && bytes->length > 0) sink += bytes->data[bytes->length - 1];
    unlink(entry->file.c_str());
  }
  (void)sink;
  return 0;
}
