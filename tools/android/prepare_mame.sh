#!/bin/bash
# Lay this port over a pristine MAME source tree, ready for build_native.sh.
#   tools/android/prepare_mame.sh <mame tree>
# The tree must be the release the patches were cut from (README: MAME Core).
set -euo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
mame=$(cd "${1:?usage: $0 <mame source tree>}" && pwd)

[ -f "$mame/src/emu/emu.h" ] || { echo "$mame is not a MAME source tree" >&2; exit 1; }
[ ! -e "$mame/src/osd/myosd" ] || { echo "$mame has already been prepared" >&2; exit 1; }

cd "$repo"
# patches name files relative to the folder they sit in
git ls-files -co --exclude-standard src scripts | while read -r f; do
	case "$f" in
	*.patch)
		echo "patching ${f%.patch}"
		patch --no-backup-if-mismatch -s -p1 -d "$mame/$(dirname "$f")" < "$f"
		;;
	*)
		mkdir -p "$mame/$(dirname "$f")"
		cp "$f" "$mame/$f"
		;;
	esac
done
# myosd_droid.cpp includes the generated JNI header by relative path
jni=android-MAME4droid/app/src/main/jni
mkdir -p "$mame/$jni"
cp "$jni"/*.h "$mame/$jni/"
