#!/usr/bin/env bash
# sh2_update.sh: updates the SH2EE OTS Camera in a game folder sh2_linux.sh already set up, to
# the newest release. Nothing else is touched: the bottle, the DLL overrides,
# Steam or Heroic settings and your own settings files stay as they are.
#
# Usage: ./sh2_update.sh [-z patch.zip] "/path/to/the/game folder"
#
# The game folder is the one holding sh2pc.exe and _sh2_linux_manifest.txt (written by
# sh2_linux.sh). For a first install, use sh2_linux.sh instead.

set -euo pipefail
export LC_ALL=C

REPO=NullAngst/Silent_Hill_Linux_Mods
PATCH_URL=https://github.com/$REPO/releases/latest/download/SH2EE_OTS_Camera.zip
MANIFEST_NAME=_sh2_linux_manifest.txt
EXE='sh2pc.exe'
# Settings files that stay yours; the newest example lands beside each as .new
KEEP=(sh2_ots.ini)

local_zip=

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
Usage: ./sh2_update.sh [options] "/path/to/the/game folder"

Updates the SH2EE OTS Camera to the newest release in a game folder sh2_linux.sh already set up.

  -z PATH   update from a local SH2EE_OTS_Camera.zip instead of the latest release
  -h        this help
EOF
}

while getopts ':z:h' opt; do
    case $opt in
        z) local_zip=$OPTARG ;;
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
[ -f "$manifest" ] || die "$game has no $MANIFEST_NAME, so sh2_linux.sh never set it up. Run sh2_linux.sh first"

work=$(mktemp -d "${TMPDIR:-/tmp}/sh2_update.XXXXXX")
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
    step "Downloading the SH2EE OTS Camera $version: $PATCH_URL"
    curl -fL --retry 3 -o "$zip" "$PATCH_URL" || die "download failed: $PATCH_URL"
fi
mkdir -p -- "$work/patch"
unzip -q -o "$zip" -d "$work/patch" || die "the zip is damaged"
[ -f "$work/patch/sh2_ots.asi" ] || die "the zip has no sh2_ots.asi"

# ---- Files ----

# The game-folder path of each file in the zip
target_of() {
    case $1 in
        sh2_ots.asi | sh2_ots.ini) printf '%s\n' "$1" ;;
        LICENSE | LICENSE_MinHook.txt) printf 'sh2_ots_%s\n' "$1" ;;
        *) return 1 ;;
    esac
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

say "${bold}the SH2EE OTS Camera is up to date ($version).${reset} Start the game the way you always do."
