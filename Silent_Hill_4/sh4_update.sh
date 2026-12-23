#!/usr/bin/env bash
# sh4_update.sh: updates sh4_linux in a game folder sh4_linux.sh already set up, to
# the newest release. Nothing else is touched: the bottle, the DLL overrides,
# Steam or Heroic settings and your own settings files stay as they are.
#
# Usage: ./sh4_update.sh [-z patch.zip] [-x xidi.zip] "/path/to/the/game folder"
#
# The game folder is the one holding "SILENT HILL 4.exe" and _sh4_linux_manifest.txt (written by
# sh4_linux.sh). For a first install, use sh4_linux.sh instead.

set -euo pipefail
export LC_ALL=C

REPO=NullAngst/Silent_Hill_Linux_Mods
PATCH_URL=https://github.com/$REPO/releases/latest/download/SH4_Linux_Modernization.zip
# ThirteenAG's Xidi fork, newest build (the pad bridge the patch uses)
XIDI_URL=https://github.com/ThirteenAG/Xidi/releases/download/latest/Xidi.zip
MANIFEST_NAME=_sh4_linux_manifest.txt
EXE='SILENT HILL 4.exe'
# Settings files that stay yours; the newest example lands beside each as .new
KEEP=(scripts/sh4_linux.ini Xidi.ini)

local_zip=
local_xidi=

if [ -t 1 ]; then
    bold=$'\033[1m'
    red=$'\033[31m'
    yellow=$'\033[33m'
    reset=$'\033[0m'
else
    bold=
    red=
    yellow=
    reset=
fi

say() {
    printf '%s\n' "$*"
}

step() {
    printf '%s==>%s %s\n' "$bold" "$reset" "$*"
}

warn() {
    printf '%swarning:%s %s\n' "$yellow" "$reset" "$*" >&2
}

die() {
    printf '%serror:%s %s\n' "$red" "$reset" "$*" >&2
    exit 1
}

usage() {
    cat <<EOF
Usage: ./sh4_update.sh [options] "/path/to/the/game folder"

Updates sh4_linux to the newest release in a game folder sh4_linux.sh already set up.

  -z PATH   update from a local SH4_Linux_Modernization.zip instead of the latest release
  -x PATH   update Xidi from a local Xidi.zip instead of its newest build
  -h        this help
EOF
}

while getopts ':z:x:h' opt; do
    case $opt in
        z) local_zip=$OPTARG ;;
        x) local_xidi=$OPTARG ;;
        h) usage; exit 0 ;;
        :) die "-$OPTARG needs a value (see -h)" ;;
        *) die "unknown option -$OPTARG (see -h)" ;;
    esac
done
shift $((OPTIND - 1))
[ "$#" -eq 1 ] || die "give the game folder, in quotes if it has spaces (see -h)"

missing=()
for cmd in curl unzip find mktemp sed awk dirname cp mkdir rm date; do
    command -v "$cmd" >/dev/null 2>&1 || missing+=("$cmd")
done
[ "${#missing[@]}" -eq 0 ] || die "missing commands: ${missing[*]}"

expand_path() {
    local p=$1
    case $p in
        \~) p=$HOME ;;
        \~/*) p=$HOME/${p#\~/} ;;
    esac
    while [ "${#p}" -gt 1 ] && [ "${p%/}" != "$p" ]; do
        p=${p%/}
    done
    printf '%s\n' "$p"
}

game=$(expand_path "$1")
[ -d "$game" ] || die "no such folder: $game"
[ -f "$game/$EXE" ] || die "$game has no $EXE"
game=$(cd -- "$game" && pwd) || die "cannot enter $game"
manifest=$game/$MANIFEST_NAME
[ -f "$manifest" ] || die "$game has no $MANIFEST_NAME, so sh4_linux.sh never set it up. Run sh4_linux.sh first"

work=$(mktemp -d "${TMPDIR:-/tmp}/sh4_update.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# ---- The newest release ----

zip=$work/patch.zip
if [ -n "$local_zip" ]; then
    local_zip=$(expand_path "$local_zip")
    [ -f "$local_zip" ] || die "no such file: $local_zip"
    cp -- "$local_zip" "$zip"
    version="local file $local_zip"
else
    # The release name, for the message only; the download works without it
    version=$(curl -fsSL --max-time 20 "https://api.github.com/repos/$REPO/releases/latest" 2>/dev/null |
        sed -n 's/^[[:space:]]*"tag_name":[[:space:]]*"\([^"]*\)".*/\1/p' | awk 'NR == 1') || version=
    [ -n "$version" ] || version=latest
    step "Downloading sh4_linux $version: $PATCH_URL"
    curl -fL --retry 3 -o "$zip" "$PATCH_URL" || die "download failed: $PATCH_URL"
fi
mkdir -p -- "$work/patch"
unzip -q -o "$zip" -d "$work/patch" || die "the zip is damaged"
[ -f "$work/patch/scripts/sh4_linux.asi" ] || die "the zip has no scripts/sh4_linux.asi"

# Xidi too, newest build; your Xidi.ini stays
xidi_zip=$work/xidi.zip
if [ -n "$local_xidi" ]; then
    local_xidi=$(expand_path "$local_xidi")
    [ -f "$local_xidi" ] || die "no such file: $local_xidi"
    cp -- "$local_xidi" "$xidi_zip"
elif ! curl -fsL --retry 3 -o "$xidi_zip" "$XIDI_URL"; then
    warn "could not download Xidi ($XIDI_URL); keeping the one installed"
    xidi_zip=
fi
if [ -n "$xidi_zip" ]; then
    mkdir -p -- "$work/xidi"
    if unzip -q -o "$xidi_zip" -d "$work/xidi"; then
        xidi_dll=$(find "$work/xidi" -type f -name 'Xidi.32.dll' | awk 'NR == 1')
        if [ -n "$xidi_dll" ]; then
            cp -- "$xidi_dll" "$work/patch/Xidi.32.dll"
            xidi_license=$(find "$work/xidi" -type f -name 'LICENSE*' | awk 'NR == 1')
            [ -n "$xidi_license" ] && cp -- "$xidi_license" "$work/patch/Xidi_LICENSE.txt"
        else
            warn "the Xidi zip has no Xidi.32.dll; keeping the one installed"
        fi
    else
        warn "the Xidi zip is damaged; keeping the one installed"
    fi
fi

# ---- Files ----

# The game-folder path of each file in the zip
target_of() {
    printf '%s\n' "$1"
}

placed=()
news=()
while IFS= read -r src; do
    rel=$(target_of "${src#"$work/patch/"}") || continue
    keep=0
    for k in "${KEEP[@]}"; do
        [ "$rel" = "$k" ] && [ -e "$game/$rel" ] && keep=1
    done
    mkdir -p -- "$(dirname -- "$game/$rel")"
    if [ "$keep" -eq 1 ]; then
        cp -- "$src" "$game/$rel.new"
        news+=("$rel.new")
        placed+=("$rel" "$rel.new")
        continue
    fi
    cp -- "$src" "$game/$rel"
    placed+=("$rel")
done < <(find "$work/patch" -type f)
step "Updated ${#placed[@]} files in $game"
for n in "${news[@]}"; do
    say "  kept your ${n%.new}; the newest example is ${n} (new settings show up there)"
done

# ---- Manifest: same install, new files and date ----

{
    while IFS= read -r line; do
        case $line in
            date=* | updated=* | file=* | version=*) ;;
            *) printf '%s\n' "$line" ;;
        esac
    done <"$manifest"
    printf 'updated=%s %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$version"
    case $version in
        local*) printf 'version=local\n' ;;
        *) printf 'version=%s\n' "$version" ;;
    esac
    {
        sed -n 's/^file=//p' "$manifest"
        printf '%s\n' "${placed[@]}"
    } | awk '!seen[$0]++ { print "file=" $0 }'
} >"$work/manifest"
cp -- "$work/manifest" "$manifest"

say "${bold}sh4_linux is up to date ($version).${reset} Start the game the way you always do."
