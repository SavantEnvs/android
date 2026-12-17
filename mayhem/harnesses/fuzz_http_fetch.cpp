// Remote ES module fetch: http::HttpFetchModule over the host tests' fake transport, whose server
// answer is decoded from the input — status, Content-Type, final (redirected) URL, Clear-Site-Data
// values and body. Exercises the status/redirect/MIME/Clear-Site-Data handling in ModuleFetch.cpp and
// ModuleResponse.cpp.
// Input: line 1 = status (decimal); line 2 = Content-Type; line 3 = final URL (empty: the request
// URL); line 4 = Clear-Site-Data values separated by ','; the rest = the body.
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "FakePlatform.h"
#include "http/Internal.h"
#include "ns/http/ModuleFetch.h"
#include "ns/http/ModuleTransport.h"
#include "split.h"

using namespace nativescript::common;
using namespace nativescript::common::http;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::vector<std::string> lines = Lines(data, size);
  AttemptOutcome outcome;
  outcome.arrived = true;
  outcome.status = static_cast<int>(std::strtol(lines[0].c_str(), nullptr, 10));
  if (lines.size() > 1) outcome.contentType = lines[1];
  if (lines.size() > 2) outcome.finalUrl = lines[2];
  if (lines.size() > 3 && !lines[3].empty()) outcome.clearSiteData = SplitBy(lines[3], ',');
  for (size_t i = 4; i < lines.size(); i++) {
    if (i > 4) outcome.body += '\n';
    outcome.body += lines[i];
  }

  // Fresh loader state for every input: debug config (remote modules allowed), no retry wait.
  HttpLoaderConfig config;
  config.isDebug = true;
  fake_platform::SetConfig(config);
  testing::Reset();
  testing::Timing timing;
  timing.retryDelay = std::chrono::milliseconds(0);
  testing::SetTiming(timing);
  fake_platform::Transport().Reset();
  fake_platform::ClearMessages();

  const std::string url = "https://cdn.example.com/dir/mod.js";
  fake_platform::Transport().SetResponder([&outcome, &url](const AttemptRequest&) {
    AttemptOutcome o = outcome;
    if (o.finalUrl.empty()) o.finalUrl = url;
    return o;
  });
  ModuleFetchResult result;
  HttpFetchModule(url, result);
  volatile size_t sink = result.body.size() + result.failureReason.size();
  (void)sink;
  fake_platform::Transport().SetResponder(nullptr);
  return 0;
}
