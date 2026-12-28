#!/bin/bash
# Make the two localized APKs and the source archive.
#
# usage: localization/package.sh <output folder>
#
# Needs libMAME4droid.so in jniLibs (tools/android/build_native.sh), the Android
# SDK, gradle, python3, zip and 7z.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$here")
app=$repo/android-MAME4droid
mkdir -p "$1"
out=$(cd "$1" && pwd)
version=$(sed -n "s/.*versionName '\(.*\)'.*/\1/p" "$app/app/build.gradle")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# --- data files -------------------------------------------------------------
base=$app/app/src/main/res/raw/files.zip
mo=language/Chinese_Simplified/strings.mo
unzip -q "$base" "$mo" cheat.7z 'plugins/*' -d "$work/old"
new=$work/new
mkdir -p "$new/$(dirname $mo)"

"$here/build_mo.py" "$work/old/$mo" "$new/$mo" &
"$here/build_cheats.py" "$work/old/cheat.7z" "$new/cheat.7z" &
wait -n
wait -n

# the names of the systems, and settings that suit a phone
cp "$here/names_zh.lst" "$new/"
unzip -q "$base" ui.ini.bak -d "$work/old"
set_option() {
	grep -q "^$1 " "$new/ui.ini.bak" && sed -i "s/^$1 .*/$1 $2/" "$new/ui.ini.bak" || echo "$1 $2" >> "$new/ui.ini.bak"
}
tr -d '\r' < "$work/old/ui.ini.bak" > "$new/ui.ini.bak"
set_option system_names names_zh.lst
set_option skip_warnings 1
set_option skip_biosmenu 1
set_option skip_partsmenu 1
set_option menu_pause 1
set_option menu_opacity 60
set_option cpu_overclock 100

# patches for games, off until they are turned on
mkdir "$new/ips"
cp "$here"/ips/*.zip "$new/ips/"

# plugins show the names of inputs: use the translated ones
"$here/patch_plugins.py" "$work/old/plugins" "$new/plugins"

for edition in cheat nocheat; do
	raw=$app/app/src/$edition/res/raw
	mkdir -p "$raw"
	cp "$base" "$raw/files.zip"
	(cd "$new" && zip -q -9 -r "$raw/files.zip" .)
done
zip -q -d "$raw/files.zip" cheat.7z cheat.txt
unzip -tq "$raw/files.zip"
unzip -tq "$app/app/src/cheat/res/raw/files.zip"

# --- APKs -------------------------------------------------------------------
export ASSETS_ID
ASSETS_ID=$(cd "$new" && find . -type f -print0 | sort -z | xargs -0 cat "$base" - | sha256sum | cut -c1-10)
(cd "$app" && gradle --no-daemon assembleCheatRelease assembleNocheatRelease)

name=$out/$version-MAME4droid街机模拟器汉化
cp "$app"/app/build/outputs/apk/cheat/release/*.apk "${name}金手指版.apk"
cp "$app"/app/build/outputs/apk/nocheat/release/*.apk "${name}非金手指版.apk"
cp "$here/金手指使用说明.txt" "${name}金手指版使用说明.txt"

# --- sources, without any font (this may be a copy of them, without git) -----
if [ -e "$repo/.git" ]; then
	src=$work/src/MAME4droid汉化源码
	mkdir -p "$src"
	git -C "$repo" archive HEAD | tar -x -C "$src"
	find "$src" -type f \( -iname '*.bdf' -o -iname '*.bdc' -o -iname '*.ttf' -o -iname '*.ttc' -o -iname '*.otf' -o -iname '*.pcf' \) -delete
	zip -q -d "$src/android-MAME4droid/app/src/main/res/raw/files.zip" '*.bdf' '*.bdc'
	(cd "$work/src" && zip -q -r "${name}源码.zip" .)
fi

# --- anything above 400 MB goes into 400 MB parts ---------------------------
for f in "$out"/*; do
	if [ "$(stat -c %s "$f")" -gt $((400 * 1024 * 1024)) ]; then
		(cd "$out" && zip -q -0 -s 400m "$(basename "${f%.*}")-分卷.zip" "$(basename "$f")")
		rm "$f"
	fi
done
ls -l "$out"
