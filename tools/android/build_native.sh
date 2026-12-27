#!/bin/bash
# Build libMAME4droid.so (arm64) from a tree prepared by prepare_mame.sh.
#
#   ANDROID_NDK_HOME=... tools/android/build_native.sh <mame tree> [make target...]
#
# SUBTARGET / SOURCES   build a subset, e.g. SUBTARGET=tiny2 SOURCES=src/mame/capcom/cps1.cpp
# SHARD=i/n             compile only every n-th source file, link nothing. With a
#                       shared ccache this splits the job over several machines.
# JOBS, OPTIMIZE        as for MAME's own makefile
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
mame=$(cd "${1:?usage: $0 <mame source tree> [target...]}" && pwd)
shift
: "${ANDROID_NDK_HOME:?ANDROID_NDK_HOME is not set}"
jobs=${JOBS:-$(nproc)}
sub=${SUBTARGET:-mame}
bin=$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin
cache=$(command -v ccache || true)

cd "$mame"
genie=3rdparty/genie/bin/linux/genie
args=(--target=mame --subtarget="$sub" --build-dir=build --osd=myosd --targetos=android
	--gcc=android-arm64 --gcc_version="$("$bin/clang" -dumpversion)" --PLATFORM=arm64 --with-android=29 --with-emulator
	--NOWERROR=1 --precompile=0
	--OPTIMIZE="${OPTIMIZE:-3}" --PYTHON_EXECUTABLE=python3)
[ -z "${SOURCES:-}" ] || args+=(--SOURCES="$SOURCES")

make IGNORE_GIT=1 REGENIE=1 -j"$jobs" generate > build-generate.log 2>&1 || { tail -30 build-generate.log; exit 1; }
"$genie" "${args[@]}" gmake

if [ "$sub" = mame ]; then dir=build/projects/myosd/mame; else dir=build/projects/myosd/mame$sub; fi
dir=$dir/gmake-android-arm64
mk=(make -C "$dir" --no-print-directory -j"$jobs" config=release
	CC="$cache $bin/clang" CXX="$cache $bin/clang++" AR="$bin/llvm-ar")

if [ -n "${SHARD:-}" ]; then
	exec python3 "$here/shard.py" "$dir" "$SHARD" "${mk[@]}"
fi
"${mk[@]}" "$@"
