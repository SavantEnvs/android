// CommonJS require() resolution: loader::ResolveRequire / ResolveEntry / RequireLookupPaths over a fake
// app tree (tests/FakePlatform) whose node_modules package carries a fuzzed package.json.
// Input: line 1 = the specifier; line 2 = the directory it is required from (relative to the app
// root); the rest = the package.json of /data/app/node_modules/pkg (also used as the app's own).
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "FakePlatform.h"
#include "ns/LoaderConfig.h"
#include "ns/loader/PackageJson.h"
#include "ns/loader/RequireResolver.h"
#include "split.h"

using namespace nativescript::common;
using namespace nativescript::common::loader;

namespace {
LoaderConfig MakeConfig() {
  LoaderConfig config;
  config.appRoot = "/data/app";
  config.virtualFileRoots = {"/app"};
  config.appRootAliases = {{"/data/alias", "/data"}};
  config.globalModuleRoots = {"/data/app/tns_modules"};
  config.nativeAddonExtensions = {".node"};
  config.nativeLibraryScheme = "lib";
  return config;
}

// The same tree for every input, so results depend only on the input.
void SetTree(const std::string& packageJson) {
  fake_platform::ClearFiles();
  for (const char* dir : {"/data", "/data/app", "/data/app/sub", "/data/app/node_modules",
                          "/data/app/node_modules/pkg", "/data/app/node_modules/pkg/lib",
                          "/data/app/tns_modules", "/data/app/dir"}) {
    fake_platform::SetDirectory(dir);
  }
  for (const char* file : {"/data/app/main.js", "/data/app/sub/a.js", "/data/app/sub/b.json",
                           "/data/app/sub/c.mjs", "/data/app/dir/index.js",
                           "/data/app/node_modules/pkg/index.js",
                           "/data/app/node_modules/pkg/lib/main.js",
                           "/data/app/node_modules/pkg/addon.node",
                           "/data/app/tns_modules/core.js"}) {
    fake_platform::SetFile(file, "", "t");
  }
  fake_platform::SetFile("/data/app/node_modules/pkg/package.json", packageJson, "t");
  fake_platform::SetFile("/data/app/package.json", packageJson, "t");
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  static const LoaderConfig config = MakeConfig();
  fake_platform::ClearMessages();
  std::vector<std::string> lines = Lines(data, size);
  const std::string specifier = lines[0];
  const std::string fromDir = "/data/app/" + (lines.size() > 1 ? lines[1] : std::string());
  std::string packageJson;
  for (size_t i = 2; i < lines.size(); i++) {
    if (i > 2) packageJson += '\n';
    packageJson += lines[i];
  }
  SetTree(packageJson);

  PackageJsonCache packages;
  volatile size_t sink = 0;
  RequireResolution r = ResolveRequire(specifier, fromDir, config, packages);
  sink += r.path.size() + RequireErrorMessage(r).size() + RequireErrorCode(r).size();
  RequireResolution e = ResolveEntry(specifier, fromDir, config, packages);
  sink += e.path.size() + RequireErrorMessage(e).size();
  RequireResolution m = ResolveMainEntry(config, packages);
  sink += m.path.size() + RequireErrorMessage(m).size();
  sink += RequireLookupPaths(fromDir, config).size();
  sink += static_cast<size_t>(RequireFormatOf(specifier, config));
  (void)sink;
  return 0;
}
