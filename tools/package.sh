#!/usr/bin/env bash
# Packs the release zips from a build folder. Zip names carry no version, so
# releases/latest/download/<name> always points at the newest build.
#
# Usage: bash tools/package.sh <build folder> <output folder>

set -euo pipefail
export LC_ALL=C

die() {
    printf 'package: %s\n' "$1" >&2
    exit 1
}

[ "$#" -eq 2 ] || die "usage: bash tools/package.sh <build folder> <output folder>"
build=$1
out=$2

missing=
for cmd in zip find mktemp cp mkdir rm dirname; do
    command -v "$cmd" >/dev/null 2>&1 || missing="$missing $cmd"
done
[ -z "$missing" ] || die "missing commands:$missing"

root=$(cd "$(dirname -- "$0")/.." && pwd) || exit 1
[ -d "$build" ] || die "no such folder: $build"
mkdir -p -- "$out"
out=$(cd "$out" && pwd) || exit 1

stage=$(mktemp -d "${TMPDIR:-/tmp}/package.XXXXXX")
trap 'rm -rf -- "$stage"' EXIT

# First match only. Reads find's whole output instead of piping into head,
# so pipefail never sees a SIGPIPE.
find_one() {
    local all
    all=$(find "$build" -type f -name "$1")
    printf '%s' "${all%%$'\n'*}"
}

all=$(find "$build" -type f -path '*minhook-src*' -name 'LICENSE*')
minhook_license=${all%%$'\n'*}
[ -n "$minhook_license" ] || die "MinHook's license file not found under $build"

made=0

# SH2EE OTS Camera
sh2_asi=$(find_one sh2_ots.asi)
if [ -n "$sh2_asi" ]; then
    dir=$stage/sh2
    mkdir -p -- "$dir"
    cp -- "$sh2_asi" "$dir/sh2_ots.asi"
    cp -- "$root/Silent_Hill_2_EE/sh2_ots.ini" "$dir/sh2_ots.ini"
    cp -- "$root/Silent_Hill_2_EE/README.md" "$dir/README.md"
    cp -- "$root/LICENSE" "$dir/LICENSE"
    cp -- "$minhook_license" "$dir/LICENSE_MinHook.txt"
    rm -f -- "$out/SH2EE_OTS_Camera.zip"
    (cd "$dir" && zip -q -X -r "$out/SH2EE_OTS_Camera.zip" .) || exit 1
    cp -- "$root/Silent_Hill_2_EE/sh2_linux.sh" "$out/sh2_linux.sh"
    cp -- "$root/Silent_Hill_2_EE/sh2_update.sh" "$out/sh2_update.sh"
    printf 'made %s, %s and %s\n' "$out/SH2EE_OTS_Camera.zip" "$out/sh2_linux.sh" "$out/sh2_update.sh"
    made=$((made + 1))
fi

# SH3 Linux Modernization. Everything in the zip goes straight into the game
# folder: our loader as dinput8.dll, the patch and its settings in scripts\,
# and our Xidi.ini (Xidi itself comes from its own release, fetched by
# sh3_linux.sh). The installer script ships beside the zip.
sh3_asi=$(find_one sh3_linux.asi)
if [ -n "$sh3_asi" ]; then
    sh3_loader=$(dirname -- "$sh3_asi")/dinput8.dll
    [ -f "$sh3_loader" ] || die "sh3_linux.asi was built but its dinput8.dll was not"
    dir=$stage/sh3
    mkdir -p -- "$dir/scripts"
    cp -- "$sh3_loader" "$dir/dinput8.dll"
    cp -- "$sh3_asi" "$dir/scripts/sh3_linux.asi"
    cp -- "$root/Silent_Hill_3/sh3_linux.ini" "$dir/scripts/sh3_linux.ini"
    cp -- "$root/Silent_Hill_3/Xidi.ini" "$dir/Xidi.ini"
    cp -- "$root/LICENSE" "$dir/sh3_linux_LICENSE.txt"
    cp -- "$minhook_license" "$dir/sh3_linux_LICENSE_MinHook.txt"
    rm -f -- "$out/SH3_Linux_Modernization.zip"
    (cd "$dir" && zip -q -X -r "$out/SH3_Linux_Modernization.zip" .) || exit 1
    cp -- "$root/Silent_Hill_3/sh3_linux.sh" "$out/sh3_linux.sh"
    cp -- "$root/Silent_Hill_3/sh3_update.sh" "$out/sh3_update.sh"
    printf 'made %s, %s and %s\n' "$out/SH3_Linux_Modernization.zip" "$out/sh3_linux.sh" "$out/sh3_update.sh"
    made=$((made + 1))
fi

# SH4 Linux Modernization, laid out the same way as SH3's
sh4_asi=$(find_one sh4_linux.asi)
if [ -n "$sh4_asi" ]; then
    sh4_loader=$(dirname -- "$sh4_asi")/dinput8.dll
    [ -f "$sh4_loader" ] || die "sh4_linux.asi was built but its dinput8.dll was not"
    dir=$stage/sh4
    mkdir -p -- "$dir/scripts"
    cp -- "$sh4_loader" "$dir/dinput8.dll"
    cp -- "$sh4_asi" "$dir/scripts/sh4_linux.asi"
    cp -- "$root/Silent_Hill_4/sh4_linux.ini" "$dir/scripts/sh4_linux.ini"
    cp -- "$root/Silent_Hill_4/Xidi.ini" "$dir/Xidi.ini"
    cp -- "$root/LICENSE" "$dir/sh4_linux_LICENSE.txt"
    cp -- "$minhook_license" "$dir/sh4_linux_LICENSE_MinHook.txt"
    rm -f -- "$out/SH4_Linux_Modernization.zip"
    (cd "$dir" && zip -q -X -r "$out/SH4_Linux_Modernization.zip" .) || exit 1
    cp -- "$root/Silent_Hill_4/sh4_linux.sh" "$out/sh4_linux.sh"
    cp -- "$root/Silent_Hill_4/sh4_update.sh" "$out/sh4_update.sh"
    printf 'made %s, %s and %s\n' "$out/SH4_Linux_Modernization.zip" "$out/sh4_linux.sh" "$out/sh4_update.sh"
    made=$((made + 1))
fi

[ "$made" -gt 0 ] || die "no plugins found under $build"
