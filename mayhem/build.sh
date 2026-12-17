#!/usr/bin/env bash
#
# mayhem/build.sh — build the NativeScript Android runtime's fuzz harnesses and its host test suite.
#
# The runtime proper (test-app/runtime/src/main/cpp) needs the Android NDK, a prebuilt Android-only
# V8 and a JVM, none of which exist on a Linux host. What builds on the host is what upstream itself
# host-tests: the V8-free half of the runtime-common submodule (loader, package.json, import maps,
# code cache, HTTP module fetch policy, base64/UTF-8, v8Flags), built with its own CMake
# (NS_RUNTIME_COMMON_HOST_TESTS=ON, the vendored ada URL parser via NS_ADA_DIR), plus the standalone
# Android-side parser ExtendFileIdentifier.cpp.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
CPP="$SRC/test-app/runtime/src/main/cpp"
RC="$CPP/runtime-common"
ADA="$CPP/ada"
[ -f "$RC/CMakeLists.txt" ] || { echo "runtime-common submodule missing (git submodule update --init)" >&2; exit 1; }
OUT="$SRC/mayhem/out"
mkdir -p "$OUT"

# 1) runtime-common's V8-free core + its host URL parser (ada), instrumented for fuzzing.
#    -fsanitize=fuzzer-no-link adds the coverage instrumentation without libFuzzer's main.
FUZZ_CXXFLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS -O1"
cmake -S "$RC" -B "$SRC/mayhem/build-fuzz" -G Ninja \
  -DNS_RUNTIME_COMMON_HOST_TESTS=ON -DCMAKE_BUILD_TYPE=None \
  -DNS_ADA_DIR="$ADA" \
  -DCMAKE_CXX_FLAGS="$FUZZ_CXXFLAGS"
cmake --build "$SRC/mayhem/build-fuzz" -j"$MAYHEM_JOBS" --target ns_runtime_common ns_test_url

# The host tests' platform stand-in (ns/Platform.h, AppFiles, LoaderConfig, HTTP transport).
$CXX $FUZZ_CXXFLAGS -std=c++20 -fno-rtti -I"$RC/include" -I"$RC/src" -I"$RC/tests" \
  -c "$RC/tests/FakePlatform.cpp" -o "$OUT/FakePlatform.o"
$CXX $FUZZ_CXXFLAGS -std=c++20 -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

RC_LIBS=("$SRC/mayhem/build-fuzz/libns_runtime_common.a" "$SRC/mayhem/build-fuzz/libns_test_url.a")
HARN="$SRC/mayhem/harnesses"

# link <name> <objs/sources...>: the libFuzzer binary and its -standalone reproducer.
link() {
  local name="$1"; shift
  $CXX $FUZZ_CXXFLAGS -std=c++20 -fno-rtti -I"$RC/include" -I"$RC/src" -I"$RC/tests" \
    -I"$CPP" -I"$HARN" -c "$HARN/$name.cpp" -o "$OUT/$name.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/$name.o" "$@" "$OUT/lsan_off.o" \
    -lpthread -o "$SRC/mayhem/$name"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/$name.o" "$@" "$OUT/lsan_off.o" \
    -lpthread -o "$SRC/mayhem/$name-standalone"
}

for h in fuzz_package_json fuzz_import_map fuzz_url fuzz_require_resolver fuzz_code_cache \
         fuzz_http_fetch fuzz_base64_utf8 fuzz_v8_flags; do
  link "$h" "$OUT/FakePlatform.o" "${RC_LIBS[@]}"
done

# 2) The Android-side standalone parser.
$CXX $FUZZ_CXXFLAGS -std=c++20 -I"$CPP" -c "$CPP/ExtendFileIdentifier.cpp" -o "$OUT/ExtendFileIdentifier.o"
link fuzz_extend_file_identifier "$OUT/ExtendFileIdentifier.o"

# 3) Upstream's host test suite, with normal flags (the oracle mayhem/test.sh runs).
cmake -S "$RC" -B "$SRC/mayhem/build-test" -G Ninja \
  -DNS_RUNTIME_COMMON_HOST_TESTS=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DNS_ADA_DIR="$ADA" \
  -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$SRC/mayhem/build-test" -j"$MAYHEM_JOBS"
