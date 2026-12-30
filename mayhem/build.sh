#!/usr/bin/env bash
#
# mayhem/build.sh — builds the plugin sources with sanitizers into two fuzz harnesses (+ standalone
# reproducers) and, with the normal flags, the functional self-test. librime and its headers come
# from the apt packages the Dockerfile installs (the plugin only builds against them).
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
B="$SRC/build"
INC="-I$SRC/src -I/usr/include/lua5.4"
LIBS="-lrime -lglog -lboost_regex -llua5.4 -lopencc"
SRCS_CC="$(ls src/*.cc src/lib/*.cc)"
SRCS_C="$(ls src/lib/*.c)"

# compile_set <objdir> <flags...>: one object per plugin source (re-runnable: make-style skip is
# not used, objects are simply rebuilt)
compile_set() {
  local d="$1"; shift
  mkdir -p "$d"
  local f o
  for f in $SRCS_CC; do
    o="$d/$(echo "$f" | tr / _).o"
    echo "$CXX -std=c++17 $* $INC -c $f -o $o"
  done
  for f in $SRCS_C; do
    o="$d/$(echo "$f" | tr / _).o"
    echo "$CC $* $INC -c $f -o $o"
  done
}

# 1) project objects, sanitized, DWARF 3
# fuzzer-no-link: SanCov edge instrumentation on the project (the engine itself links with the harness)
compile_set "$B/obj-fuzz" $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -O1 | xargs -P "$MAYHEM_JOBS" -I{} bash -c '{}'

# 2) lsan_off hook + standalone driver (C object so the C++ link keeps its C linkage)
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"

# 3) harnesses: fuzzer + standalone reproducer each
for t in fuzz_lua_script fuzz_lua_api; do
  $CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC -I"$SRC/mayhem" -c "mayhem/$t.cc" -o "$B/$t.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/$t.o" "$B"/obj-fuzz/*.o "$B/lsan_off.o" $LIBS -o "$SRC/$t"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/$t.o" "$B"/obj-fuzz/*.o "$B/lsan_off.o" "$B/standalone_main.o" $LIBS -o "$SRC/$t-standalone"
done

# 4) functional self-test with the project's NORMAL flags
mkdir -p "$B/tests"
compile_set "$B/obj-test" -O1 $COVERAGE_FLAGS | xargs -P "$MAYHEM_JOBS" -I{} bash -c '{}'
$CXX -std=c++17 -O1 $COVERAGE_FLAGS $INC -c mayhem/selftest.cc -o "$B/tests/selftest.o"
$CXX $COVERAGE_FLAGS "$B/tests/selftest.o" "$B"/obj-test/*.o $LIBS -o "$B/tests/selftest"
