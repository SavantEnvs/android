// HTTP module URLs: platform::ParseModuleUrl (ada), http::CanonicalizeNormalizedHttpUrlKey,
// ModuleFetchHostClassOf, RemoteModuleAllowlistFromConfig + RemoteUrlAllowedByAllowlist, and the
// loader's module identity (CanonicalizeModuleKey, FileUrlToPath, ImportMetaFor, NormalizePath).
// Input: '\n'-separated lines. The first is the URL; the rest are the vocabulary: lines starting with
// "s:" strip-params, "d:" dev path prefixes, "p:" preserve-query prefixes, "a:" allowlist entries.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "FakePlatform.h"
#include "ns/LoaderConfig.h"
#include "ns/Platform.h"
#include "ns/http/ModuleFetch.h"
#include "ns/loader/ModuleIdentity.h"
#include "split.h"

using namespace nativescript::common;

namespace {
LoaderConfig MakeConfig() {
  LoaderConfig config;
  config.appRoot = "/data/app";
  config.virtualFileRoots = {"/app"};
  config.appRootAliases = {{"/data/alias", "/data"}};
  return config;
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  static const LoaderConfig config = MakeConfig();
  fake_platform::ClearMessages();
  std::vector<std::string> lines = Lines(data, size);
  const std::string url = lines[0];

  http::CanonicalizationConfig vocab;
  std::vector<std::optional<std::string>> allow;
  bool haveAllow = false;
  for (size_t i = 1; i < lines.size(); i++) {
    const std::string& l = lines[i];
    if (l.size() < 2 || l[1] != ':') continue;
    const std::string v = l.substr(2);
    switch (l[0]) {
      case 's': vocab.stripParams.push_back(v); break;
      case 'd': vocab.devPathPrefixes.push_back(v); break;
      case 'p': vocab.preserveQueryPrefixes.push_back(v); break;
      case 'a': haveAllow = true; allow.push_back(v); break;
      case 'n': haveAllow = true; allow.push_back(std::nullopt); break;
    }
  }

  volatile size_t sink = 0;
  platform::ModuleUrl parsed = platform::ParseModuleUrl(url, std::string_view());
  if (parsed.parsed && parsed.http) {
    sink += http::CanonicalizeNormalizedHttpUrlKey(parsed.href, nullptr).size();
    sink += http::CanonicalizeNormalizedHttpUrlKey(parsed.href, &vocab).size();
    sink += static_cast<size_t>(http::ModuleFetchHostClassOf(parsed.href));
    std::optional<std::vector<std::optional<std::string>>> items;
    if (haveAllow) items = allow;
    http::RemoteModuleAllowlist list = http::RemoteModuleAllowlistFromConfig(items);
    sink += http::RemoteUrlAllowedByAllowlist(parsed.href, list) ? 1 : 0;
  }
  sink += platform::BlobStoreUrl(url).size();
  // ImportMetaFor and ReportedModuleUrl take a registry key: give them the one the loader derives.
  const std::string key = loader::CanonicalizeModuleKey(url, config, &vocab);
  sink += key.size();
  std::optional<std::string> path = loader::FileUrlToPath(url, config);
  if (path) sink += path->size();
  sink += loader::NormalizePath(url).size();
  sink += loader::ModuleQuery(url).size();
  loader::ImportMetaStrings meta = loader::ImportMetaFor(key, std::string_view(), config);
  sink += meta.url.size();
  sink += loader::ReportedModuleUrl(key, config).size();
  (void)sink;
  return 0;
}
