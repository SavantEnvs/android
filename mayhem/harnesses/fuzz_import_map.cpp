// Import maps: loader::AddImportMapEntry / ImportMapScopePrefix / FinishImportMap / LookupImportMap,
// then loader::ResolveSpecifier through that map.
// Input: '\n'-separated lines. All but the last are entries: "key\ttarget" (top-level "imports") or
// "scope\tkey\ttarget" (a "scopes" entry). The last line is "specifier\treferrer".
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "FakePlatform.h"
#include "ns/LoaderConfig.h"
#include "ns/loader/ImportMap.h"
#include "ns/loader/Resolver.h"
#include "split.h"

using namespace nativescript::common;
using namespace nativescript::common::loader;

namespace {
LoaderConfig MakeConfig() {
  LoaderConfig config;
  config.appRoot = "/data/app";
  config.virtualFileRoots = {"/app"};
  return config;
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  static const LoaderConfig config = MakeConfig();
  fake_platform::ClearMessages();
  std::vector<std::string> lines = Lines(data, size);
  const std::string lookup = lines.back();
  lines.pop_back();

  LoaderVocabulary vocabulary;
  ParsedImportMap& map = vocabulary.importMap;
  std::string error;
  for (const std::string& line : lines) {
    std::vector<std::string> f = SplitBy(line, '\t');
    if (f.size() == 2) {
      AddImportMapEntry(map.imports, "imports", f[0], f[1], &error);
    } else if (f.size() >= 3) {
      const std::string prefix = ImportMapScopePrefix(f[0], config);
      ImportMapSection* section = nullptr;
      for (auto& scope : map.scopes) {
        if (scope.first == prefix) section = &scope.second;
      }
      if (section == nullptr) {
        map.scopes.emplace_back(prefix, ImportMapSection());
        section = &map.scopes.back().second;
      }
      AddImportMapEntry(*section, "scopes", f[1], f[2], &error);
    }
  }
  FinishImportMap(map);

  std::vector<std::string> f = SplitBy(lookup, '\t');
  const std::string specifier = f[0];
  const std::string referrer = f.size() > 1 ? f[1] : "/data/app/main.mjs";
  std::optional<std::string> hit = LookupImportMap(map, specifier, referrer);
  volatile size_t sink = hit ? hit->size() : 0;
  vocabulary.volatilePatterns = {specifier};
  sink += IsVolatileUrl(vocabulary, referrer) ? 1 : 0;

  ResolveReferrer ref{referrer, referrer};
  ModuleResolution resolution = ResolveSpecifier(specifier, ref, vocabulary, config);
  sink += resolution.key.size() + UnresolvedModuleMessage(resolution).size();
  (void)sink;
  return 0;
}
