#!/usr/bin/env bash
#
# mayhem/test.sh — run runtime-common's own host unit tests (built by mayhem/build.sh with normal
# flags). Each test binary asserts expected values (Expect/Check) and exits non-zero on any mismatch.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

BUILD="$SRC/mayhem/build-test"
# Upstream's host tests (runtime-common CMakeLists.txt NS_RUNTIME_COMMON_TESTS). Each one asserts
# expected values and, only when every assertion held, ends its output with a success line
# ("PackageJsonTest: ok", "all HTTP fetch tests passed", ...). A test passes when it exits 0 AND
# printed that line, so a binary that does nothing fails.
TESTS="Base64Test CodeCacheTest CompilePoolTest EvaluationPolicyTest FoundationTest HttpFetchTest
       HttpPolicyTest ImportMapTest ModuleIdentityTest ModuleRegistryTest PackageJsonTest
       RequireResolverTest ResolverTest"
passed=0; failed=0
for t in $TESTS; do
  if [ ! -x "$BUILD/$t" ]; then
    echo "FAIL $t: binary missing (mayhem/build.sh builds it)" >&2
    failed=$((failed + 1)); continue
  fi
  out=$(cd "$BUILD" && "./$t" 2>&1); rc=$?
  last=$(printf '%s\n' "$out" | grep -v '^[[:space:]]*$' | tail -1)
  if [ "$rc" -eq 0 ] && printf '%s' "$last" | grep -Eq '(: ok|passed)$'; then
    echo "PASS $t ($last)"; passed=$((passed + 1))
  else
    printf '%s\n' "$out" | tail -20 >&2
    echo "FAIL $t (exit $rc, last line: '$last')" >&2; failed=$((failed + 1))
  fi
done
emit_ctrf runtime-common-host-tests "$passed" "$failed"
