#!/usr/bin/env bash
#
# mayhem/build.sh — build mxml's fuzz targets and its test program.
#
# Outputs (all under mayhem/out/, gitignored by mayhem/.gitignore):
#   mayhem/out/fuzz_*              libFuzzer harnesses (ASan+UBSan, DWARF 3)
#   mayhem/out/fuzz_*-standalone   run-once reproducers ($STANDALONE_FUZZ_MAIN)
#   mayhem/out/testmxml            upstream's testmxml, built with afl-clang-fast
#                                  (upstream's own `make afl` recipe) + sanitizers
#   mayhem/out/testmxml-test       testmxml with the project's normal flags (test.sh)
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=$(cd "$(dirname "$0")/.." && pwd)}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

# mxml-file.c calls its own string/fd/file reader and writer callbacks
# (mxml_read_cb_string(_mxml_stringbuf_t *, ...) etc.) through mxml_io_cb_t,
# whose first parameter is void *. UBSan's -fsanitize=function reports that on
# EVERY load/save, so only that one check is relaxed; ASan and the rest of
# UBSan stay on and halting.
FUZZ_FLAGS="$SANITIZER_FLAGS -fno-sanitize=function $DEBUG_FLAGS"

cd "$SRC"
OUT="$SRC/mayhem/out"
mkdir -p "$OUT/obj" "$OUT/afl"

LIBSRCS="mxml-attr.c mxml-file.c mxml-get.c mxml-index.c mxml-node.c mxml-options.c mxml-private.c mxml-search.c mxml-set.c"

# 1) Upstream's own build with its NORMAL flags: configure (generates config.h
#    and Makefile, both gitignored) and build testmxml for the functional suite.
env -u CFLAGS -u LDFLAGS ./configure CC="$CC" CFLAGS="$COVERAGE_FLAGS" LDFLAGS="$COVERAGE_FLAGS" \
  --disable-shared >/dev/null
make clean >/dev/null
make -j"$MAYHEM_JOBS" testmxml
cp -f testmxml "$OUT/testmxml-test"
make clean >/dev/null

# 2) The library itself, instrumented (ASan+UBSan halting, SanCov for
#    libFuzzer's coverage feedback, DWARF 3).
objs=()
for f in $LIBSRCS; do
  o="$OUT/obj/${f%.c}.o"
  $CC $FUZZ_FLAGS -fsanitize=fuzzer-no-link -I"$SRC" -D_THREAD_SAFE -D_REENTRANT -c "$SRC/$f" -o "$o"
  objs+=("$o")
done
$CC $FUZZ_FLAGS -c "$SRC/mayhem/lsan_off.c" -o "$OUT/obj/lsan_off.o"
$CC $FUZZ_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/obj/standalone_main.o"

# 3) libFuzzer harnesses + standalone reproducers.
for h in "$SRC"/mayhem/harnesses/fuzz_*.c; do
  name="$(basename "${h%.c}")"
  $CC $FUZZ_FLAGS $LIB_FUZZING_ENGINE -I"$SRC" "$h" \
    "${objs[@]}" "$OUT/obj/lsan_off.o" -lm -lpthread -o "$OUT/$name"
  $CC $FUZZ_FLAGS -I"$SRC" "$h" "$OUT/obj/standalone_main.o" \
    "${objs[@]}" "$OUT/obj/lsan_off.o" -lm -lpthread -o "$OUT/$name-standalone"
done

# 4) testmxml as an AFL target (upstream's `make afl` builds it with
#    afl-clang-fast): library + testmxml.c instrumented, sanitizers on.
aobjs=()
for f in $LIBSRCS testmxml.c; do
  o="$OUT/afl/${f%.c}.o"
  afl-clang-fast $FUZZ_FLAGS -I"$SRC" -D_THREAD_SAFE -D_REENTRANT -c "$SRC/$f" -o "$o"
  aobjs+=("$o")
done
afl-clang-fast $FUZZ_FLAGS -c "$SRC/mayhem/lsan_off.c" -o "$OUT/afl/lsan_off.o"
afl-clang-fast $FUZZ_FLAGS "${aobjs[@]}" "$OUT/afl/lsan_off.o" -lm -lpthread \
  -o "$OUT/testmxml"

echo "built:"; ls -1 "$OUT" | grep -v '^obj$\|^afl$'
