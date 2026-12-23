#!/usr/bin/env bash
# sh3_linux.sh: puts Silent Hill 3 and this repo's SH3 patch into a Bottles
# bottle, or into a game folder Steam runs through Proton, ready to play. It
# never downloads the game itself.
#
# What it installs into the game folder:
#   dinput8.dll              this repo's loader (loads scripts\*.asi)
#   scripts/sh3_linux.asi    the patch
#   scripts/sh3_linux.ini    its settings (kept on updates)
#   Xidi.32.dll, Xidi.ini    Xidi (ThirteenAG's fork), the XInput pad bridge, newest build
#
# Rerunning it updates in place. -u undoes it. -s restores a save backup.
#
# Usage: ./sh3_linux.sh [-b "Bottle Name"] [-c /path/to/drive_c] [-g /path/to/game]
#                       [-p] [-r dxvk|wined3d] [-z patch.zip] [-x xidi.zip]
#                       [-s] [-u] [-y] [-h]

set -euo pipefail
export LC_ALL=C

REPO_URL=https://github.com/NullAngst/Silent_Hill_Linux_Mods
PATCH_URL=$REPO_URL/releases/latest/download/SH3_Linux_Modernization.zip
# ThirteenAG's Xidi fork: upstream Xidi plus force-feedback effects and action
# mapping. With upstream Xidi the game closes on the first pad input.
# The fork's "latest" release always holds its newest build under this name.
XIDI_URL=https://github.com/ThirteenAG/Xidi/releases/download/latest/Xidi.zip
FLATPAK_ID=com.usebottles.bottles
FLATPAK_ROOT=$HOME/.var/app/$FLATPAK_ID/data/bottles/bottles
NATIVE_ROOT=$HOME/.local/share/bottles/bottles
MANIFEST_NAME=_sh3_linux_manifest.txt
BACKUP_NAME=_sh3_linux_backup
INSTALL_KEY='SOFTWARE\KONAMI\SILENT HILL 3'

# sh3.exe builds the patch was checked against
KNOWN_HASHES=(
    "a51f956bd5be21fd704c4d19cf0674a175d002081da43b1d377be83226c36e5e PC 1.0, the no-DVD exe most installs use"
)

# Files other SH3 patches and DLL loaders leave in the game folder. They are
# moved into a backup folder, never deleted.
CONFLICTS=(
    # Steam006's PC Fix
    d3d8.dll d3d8R.dll Silent_Hill_3_PC_Fix.dll Silent_Hill_3_PC_Fix.ini
    d3d9on12.dll dxbcSigner.dll SH3FileValidator.exe SH3FixData
    # sh3proxy
    sh3proxy.ini sh3proxy.dll
    # FusionFix and the Widescreen Fix
    FusionFixHub.exe SilentHill3.WidescreenFix.asi
    scripts/SilentHill3.FusionFix.asi scripts/SilentHill3.FusionFix.cfg scripts/SilentHill3.FusionFix
    scripts/SilentHill3.WidescreenFix.asi scripts/SilentHill3.WidescreenFix.ini
    # Other DLL loaders and wrappers that load instead of Wine's own
    dsound.dll winmm.dll version.dll d3d9.dll dinput.dll ddraw.dll wininet.dll
    winhttp.dll vorbisFile.dll msacm32.dll msvfw32.dll xlive.dll
)

# Ours, but only replaced when the last run put them there. A copy from
# another patch (FusionFix ships dinput8.dll, Xidi.32.dll and Xidi.ini) is
# backed up first.
OWNED=(dinput8.dll Xidi.32.dll Xidi.ini)

# Settings files kept on updates once they exist
KEEP=(scripts/sh3_linux.ini Xidi.ini)

bottle_name="Silent Hill 3"
name_given=0
drive_c=
game_src=
renderer=dxvk
local_zip=
local_xidi=
uninstall=0
assume_yes=0
proton=0
restore=0
restore_name=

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
Usage: ./sh3_linux.sh [options]

Sets up Silent Hill 3 with the Silent_Hill_Linux_Mods patch in a Bottles
bottle, or with -p in a game folder you run through Steam and Proton.

  -b NAME   bottle name (default: "Silent Hill 3"); created if missing
  -c PATH   the bottle's drive_c folder, when the script cannot find the bottle
  -g PATH   folder holding sh3.exe and data/ to copy in; a folder already
            inside the bottle is used where it is; omit to find it there
  -p        Steam and Proton instead of Bottles: installs into the -g folder
            itself, then prints the Steam launch options to set
  -r NAME   renderer for a new bottle: dxvk (default) or wined3d
  -z PATH   install from a local SH3_Linux_Modernization.zip instead of the
            latest release
  -x PATH   install Xidi from a local Xidi.zip instead of downloading the
            newest build of ThirteenAG's fork
  -s        restore a save: lists the backups sh3_linux made of your saves,
            newest first, and puts back the one you pick
  -S NAME   restore the backup with this file name (from that list) without
            asking
  -u        uninstall: remove what the manifest lists, restore the backup,
            drop the DLL override
  -y        no prompts, take the defaults
  -h        this help
EOF
}

while getopts ':b:c:g:r:z:x:S:psuyh' opt; do
    case $opt in
        b) bottle_name=$OPTARG; name_given=1 ;;
        c) drive_c=$OPTARG ;;
        g) game_src=$OPTARG ;;
        r) renderer=$OPTARG ;;
        z) local_zip=$OPTARG ;;
        x) local_xidi=$OPTARG ;;
        p) proton=1 ;;
        s) restore=1 ;;
        S) restore=1 restore_name=$OPTARG ;;
        u) uninstall=1 ;;
        y) assume_yes=1 ;;
        h) usage; exit 0 ;;
        :) die "-$OPTARG needs a value (see -h)" ;;
        *) die "unknown option -$OPTARG (see -h)" ;;
    esac
done
shift $((OPTIND - 1))
[ "$#" -eq 0 ] || die "unexpected argument: $1 (see -h)"
case $renderer in
    dxvk | wined3d) ;;
    *) die "-r takes dxvk or wined3d, not $renderer" ;;
esac

# ---- 1. Commands ----

missing=()
for cmd in curl unzip find mktemp sed awk sort cut tr basename dirname mv cp mkdir rmdir rm date; do
    command -v "$cmd" >/dev/null 2>&1 || missing+=("$cmd")
done
if command -v sha256sum >/dev/null 2>&1; then
    sha_cmd=(sha256sum)
elif command -v shasum >/dev/null 2>&1; then
    sha_cmd=(shasum -a 256)
else
    missing+=("sha256sum (or shasum)")
fi
[ "${#missing[@]}" -eq 0 ] || die "missing commands: ${missing[*]}"

work=$(mktemp -d "${TMPDIR:-/tmp}/sh3_linux.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# Reads a line from the terminal. Returns the default with -y or no terminal.
ask() {
    local prompt=$1 default=$2 answer
    if [ "$assume_yes" -eq 1 ] || [ ! -t 0 ]; then
        printf '%s\n' "$default"
        return 0
    fi
    printf '%s ' "$prompt" >/dev/tty
    IFS= read -r answer </dev/tty || answer=
    printf '%s\n' "${answer:-$default}"
}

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

bottles_cli=()
data_root=

if [ "$proton" -eq 1 ]; then
    # ---- Steam and Proton: the game folder is used where it is ----
    [ -n "$game_src" ] || die "-p needs -g with the folder Steam runs sh3.exe from"
    game=$(expand_path "$game_src")
    [ -f "$game/sh3.exe" ] || die "$game has no sh3.exe"
    [ -d "$game/data" ] || die "$game has no data folder"
    game=$(cd -- "$game" && pwd) || die "cannot enter $game"
    drive_c=
    bottle_name=
    step "Game (Steam and Proton): $game"
else

# ---- 2. Bottles ----

if command -v flatpak >/dev/null 2>&1 && flatpak info "$FLATPAK_ID" >/dev/null 2>&1; then
    bottles_cli=(flatpak run --command=bottles-cli "$FLATPAK_ID")
    data_root=$FLATPAK_ROOT
elif command -v bottles-cli >/dev/null 2>&1; then
    bottles_cli=(bottles-cli)
    data_root=$NATIVE_ROOT
fi
if [ "${#bottles_cli[@]}" -eq 0 ] && [ -z "$drive_c" ]; then
    die "Bottles not found. Install it from Flathub (https://flathub.org/apps/$FLATPAK_ID), or pass -c with the bottle's drive_c folder."
fi

bottles() {
    "${bottles_cli[@]}" "$@"
}

# The Name: line of a bottle.yml, without quotes
yml_name() {
    sed -n 's/^Name:[[:space:]]*//p' "$1" | sed -e 's/^"\(.*\)"$/\1/' -e "s/^'\(.*\)'\$/\1/"
}

find_bottle_by_name() {
    local yml
    [ -n "$data_root" ] && [ -d "$data_root" ] || return 1
    for yml in "$data_root"/*/bottle.yml; do
        [ -f "$yml" ] || continue
        if [ "$(yml_name "$yml")" = "$1" ]; then
            printf '%s\n' "${yml%/bottle.yml}/drive_c"
            return 0
        fi
    done
    return 1
}

create_bottle() {
    local yml dxvk=false
    [ "${#bottles_cli[@]}" -gt 0 ] || die "cannot create a bottle without bottles-cli"
    [ "$renderer" = dxvk ] && dxvk=true
    if [ "$data_root" = "$FLATPAK_ROOT" ]; then
        # The Flatpak sandbox can read its own data folder, not /tmp
        yml=$HOME/.var/app/$FLATPAK_ID/data/sh3_linux_environment.yml
    else
        yml=$work/environment.yml
    fi
    printf 'Parameters:\n  dxvk: %s\n  vkd3d: false\n' "$dxvk" >"$yml"
    step "Creating the bottle \"$bottle_name\" (renderer: $renderer)"
    bottles new --bottle-name "$bottle_name" --environment custom --custom-environment "$yml" --arch win64 ||
        die "bottles-cli could not create the bottle"
    rm -f -- "$yml"
    drive_c=$(find_bottle_by_name "$bottle_name") || die "the new bottle did not show up under $data_root"
}

# ---- 3 and 4. The bottle ----

if [ -n "$drive_c" ]; then
    drive_c=$(expand_path "$drive_c")
    [ -d "$drive_c" ] || die "no such folder: $drive_c"
    [ -f "$drive_c/../bottle.yml" ] || die "$drive_c has no bottle.yml one level up; is it a Bottles drive_c?"
    found_name=$(yml_name "$drive_c/../bottle.yml")
    if [ -n "$found_name" ]; then
        [ "$name_given" -eq 1 ] && [ "$found_name" != "$bottle_name" ] &&
            warn "-b says \"$bottle_name\" but that drive_c belongs to \"$found_name\"; using \"$found_name\""
        bottle_name=$found_name
    fi
elif ! drive_c=$(find_bottle_by_name "$bottle_name"); then
    drive_c=
    if [ "$uninstall" -eq 1 ] || [ "$restore" -eq 1 ]; then
        die "no bottle named \"$bottle_name\" found; pass -b or -c"
    fi
    say "No bottle named \"$bottle_name\" found."
    answer=$(ask "Path to the bottle's drive_c (for example $FLATPAK_ROOT/Silent-Hill-3/drive_c/), or Enter to create a new bottle:" "")
    if [ -n "$answer" ]; then
        drive_c=$(expand_path "$answer")
        [ -f "$drive_c/../bottle.yml" ] || die "$drive_c has no bottle.yml one level up"
        found_name=$(yml_name "$drive_c/../bottle.yml")
        [ -n "$found_name" ] && bottle_name=$found_name
    else
        create_bottle
    fi
fi
drive_c=$(cd -- "$drive_c" && pwd) || die "cannot enter $drive_c"
step "Bottle: \"$bottle_name\" ($drive_c)"

# ---- 6. The game ----

default_game="$drive_c/Program Files/Silent Hill 3"
game=

# Copies the game into the bottle, once. Copying over a finished copy would put
# the original's old saves over the ones made since. The marker file tells a
# finished copy from one that was interrupted.
copy_game_in() {
    local from=$1 marker=$default_game/.sh3_linux_copying
    if [ -f "$default_game/sh3.exe" ] && [ ! -e "$marker" ]; then
        step "Using the copy already in $default_game (delete that folder first to copy $from in again)"
    else
        step "Copying the game into $default_game"
        mkdir -p -- "$default_game"
        : >"$marker"
        cp -R -- "$from/." "$default_game/" || die "copying the game failed"
        rm -f -- "$marker"
    fi
    game=$default_game
}

if [ -n "$game_src" ]; then
    game_src=$(expand_path "$game_src")
    [ -f "$game_src/sh3.exe" ] || die "$game_src has no sh3.exe"
    [ -d "$game_src/data" ] || die "$game_src has no data folder"
    game_src=$(cd -- "$game_src" && pwd) || die "cannot enter $game_src"
    case $game_src in
        "$drive_c"/*)
            # already in the bottle: use it where it is
            game=$game_src
            ;;
        *)
            if [ "$uninstall" -eq 1 ] || [ "$restore" -eq 1 ]; then
                die "$game_src is not in the bottle ($drive_c); give the game folder inside it"
            fi
            copy_game_in "$game_src"
            ;;
    esac
else
    candidates=()
    if [ -f "$default_game/sh3.exe" ] && [ -d "$default_game/data" ]; then
        candidates+=("$default_game")
    fi
    while IFS= read -r exe; do
        dir=${exe%/*}
        [ -d "$dir/data" ] || continue
        [ "$dir" = "$default_game" ] && continue
        candidates+=("$dir")
    done < <(find "$drive_c" -type f -name 'sh3.exe' 2>/dev/null)

    if [ "${#candidates[@]}" -eq 1 ]; then
        game=${candidates[0]}
    elif [ "$assume_yes" -eq 1 ] || [ ! -t 0 ]; then
        [ "${#candidates[@]}" -gt 0 ] || die "no sh3.exe beside a data folder under $drive_c; pass -g with your game folder"
        game=${candidates[0]}
    else
        [ "${#candidates[@]}" -gt 1 ] && say "More than one Silent Hill 3 found:" && printf '  %s\n' "${candidates[@]}"
        answer=$(ask "Path to the game folder (the one holding sh3.exe):" "${candidates[0]:-}")
        [ -n "$answer" ] || die "no game folder given; pass -g with your game folder"
        game=$(expand_path "$answer")
    fi
fi
[ -f "$game/sh3.exe" ] || die "$game has no sh3.exe"
game=$(cd -- "$game" && pwd) || die "cannot enter $game"
case $game in
    "$drive_c"/*) ;;
    *) die "the game must be inside the bottle's drive_c ($drive_c); pass -g to copy it in" ;;
esac
step "Game: $game"

fi  # Bottles

manifest=$game/$MANIFEST_NAME

# ---- Restore a save backup ----

if [ "$restore" -eq 1 ]; then
    saves=$game/savedata
    for d in "$game"/*/; do
        [ "$(basename -- "$d" | tr '[:upper:]' '[:lower:]')" = savedata ] && saves=${d%/}
    done
    backups=$saves/sh3_linux_backup
    [ -d "$backups" ] || die "no save backups in $backups yet; the patch makes them each time the game saves"
    list=()
    while IFS= read -r f; do
        list+=("$f")
    done < <(find "$backups" -maxdepth 1 -type f -name '*.*-*' | awk -F. '{ print $NF "\t" $0 }' | sort -r | cut -f2-)
    [ "${#list[@]}" -gt 0 ] || die "no save backups in $backups"
    if [ -n "$restore_name" ]; then
        case $restore_name in
            */* | .* | "") die "-S takes a backup's file name from $backups" ;;
        esac
        [ -f "$backups/$restore_name" ] || die "no backup $restore_name in $backups"
        answer=
        i=1
        for f in "${list[@]}"; do
            [ "${f##*/}" = "$restore_name" ] && answer=$i
            i=$((i + 1))
        done
        [ -n "$answer" ] || die "$restore_name is not a save backup"
    elif [ "$assume_yes" -eq 1 ] || [ ! -t 0 ]; then
        die "-s needs a terminal to pick from; run it without -y, or name the backup with -S"
    fi
    if [ -z "$restore_name" ]; then
        step "Save backups in $backups, newest first:"
        i=1
        for f in "${list[@]}"; do
            b=${f##*/}
            stamp=${b##*.}
            printf '  %3d  %-14s %s-%s-%s %s:%s:%s\n' "$i" "${b%.*}" "${stamp:0:4}" "${stamp:4:2}" "${stamp:6:2}" "${stamp:9:2}" "${stamp:11:2}" "${stamp:13:2}"
            i=$((i + 1))
        done
        answer=$(ask "Number to restore (Enter to cancel):" "")
        [ -n "$answer" ] || { say "Nothing restored."; exit 0; }
    fi
    case $answer in
        *[!0-9]*) die "not a number: $answer" ;;
    esac
    answer=$((10#$answer))  # 08 is eight, not a bad octal number
    if [ "$answer" -lt 1 ] || [ "$answer" -gt "${#list[@]}" ]; then
        die "no backup number $answer"
    fi
    chosen=${list[$((answer - 1))]}
    b=${chosen##*/}
    name=${b%.*}
    if [ -f "$saves/$name" ]; then
        # the save being replaced is kept too, so a restore can be undone with -s
        cp -- "$saves/$name" "$backups/$name.$(date +%Y%m%d-%H%M%S)"
    fi
    cp -- "$chosen" "$saves/$name"
    step "Restored $name from ${b##*.}. The save it replaced is in the backup list too, so -s can undo this."
    exit 0
fi

# ---- Registry helpers ----

# C:\Program Files\Silent Hill 3\ for the game folder
windows_game_path() {
    local rel=${game#"$drive_c"/}
    printf 'C:\\%s\\\n' "${rel//\//\\}"
}

reg_add() {
    [ "${#bottles_cli[@]}" -gt 0 ] || return 1
    bottles reg add -b "$bottle_name" -k "$1" -v "$2" -d "$3" -t REG_SZ >/dev/null 2>&1
}

reg_del() {
    [ "${#bottles_cli[@]}" -gt 0 ] || return 1
    bottles reg del -b "$bottle_name" -k "$1" -v "$2" >/dev/null 2>&1
}

# ---- Uninstall ----

if [ "$uninstall" -eq 1 ]; then
    [ -f "$manifest" ] || die "no $MANIFEST_NAME in $game, so nothing to undo"
    step "Removing sh3_linux from $game"
    while IFS= read -r line; do
        case $line in
            file=*)
                rel=${line#file=}
                rm -f -- "${game:?}/$rel"
                say "  removed $rel"
                ;;
            override=*)
                if reg_del 'HKEY_CURRENT_USER\Software\Wine\DllOverrides' "${line#override=}"; then
                    say "  dropped the ${line#override=} override"
                else
                    warn "could not drop the ${line#override=} override; remove it in Bottles under Settings > DLL Overrides"
                fi
                ;;
            regvalue=*)
                value=${line#regvalue=}
                reg_del "HKEY_LOCAL_MACHINE\\$INSTALL_KEY" "$value" || true
                reg_del "HKEY_LOCAL_MACHINE\\SOFTWARE\\Wow6432Node\\KONAMI\\SILENT HILL 3" "$value" || true
                ;;
        esac
    done <"$manifest"
    # Put back the oldest backup that has something to put back: the state before
    # sh3_linux first ran. An earlier -u leaves its backup empty,
    # so the first folder is not always the one.
    backup_root=$game/$BACKUP_NAME
    if [ -d "$backup_root" ]; then
        for b in "$backup_root"/*/; do
            b=${b%/}
            [ -d "$b" ] || continue
            restored=0
            while IFS= read -r item; do
                rel=${item#"$b"/}
                [ -e "$game/$rel" ] && continue
                mkdir -p -- "$(dirname -- "$game/$rel")"
                mv -- "$item" "$game/$rel"
                restored=1
                say "  restored $rel"
            done < <(find "$b" -type f)
            [ "$restored" -eq 1 ] && break
        done
        find "$backup_root" -depth -type d -exec rmdir {} \; 2>/dev/null || true
        [ -d "$backup_root" ] && say "  the backup folder $backup_root stays; delete it once the game works the way you want"
    fi
    rm -f -- "$manifest"
    if [ "$proton" -eq 1 ]; then
        say "sh3_linux is removed. Take WINEDLLOVERRIDES out of the game's Steam launch options."
    else
        say "sh3_linux is removed. The \"Silent Hill 3\" shortcut stays in Bottles; delete it there if you want."
    fi
    exit 0
fi

# ---- 7. Identify sh3.exe ----

hash=$("${sha_cmd[@]}" -- "$game/sh3.exe" | awk '{ print $1 }')
known=
for entry in "${KNOWN_HASHES[@]}"; do
    if [ "${entry%% *}" = "$hash" ]; then
        known=${entry#* }
    fi
done
if [ -n "$known" ]; then
    step "sh3.exe: $hash ($known)"
else
    warn "sh3.exe $hash is not a build this patch was checked against. Continuing: the patch finds code by pattern and logs what it could not find in sh3_linux.log."
fi

# ---- 8. Downloads ----

zip=$work/SH3_Linux_Modernization.zip
if [ -n "$local_zip" ]; then
    local_zip=$(expand_path "$local_zip")
    [ -f "$local_zip" ] || die "no such file: $local_zip"
    cp -- "$local_zip" "$zip"
    step "Patch: $local_zip"
else
    step "Downloading the patch: $PATCH_URL"
    curl -fL --retry 3 -o "$zip" "$PATCH_URL" || die "download failed: $PATCH_URL"
fi

if [ -n "$local_xidi" ]; then
    local_xidi=$(expand_path "$local_xidi")
    [ -f "$local_xidi" ] || die "no such file: $local_xidi"
    cp -- "$local_xidi" "$work/xidi.zip"
    xidi_tag=local
    xidi_url=$local_xidi
    step "Xidi: $local_xidi"
else
    step "Downloading Xidi: $XIDI_URL"
    curl -fL --retry 3 -o "$work/xidi.zip" "$XIDI_URL" || die "download failed: $XIDI_URL (rerun later, or pass -x with a Xidi.zip from https://github.com/ThirteenAG/Xidi/releases)"
    xidi_tag=latest
    xidi_url=$XIDI_URL
fi

# ---- 9. Extract ----

mkdir -p -- "$work/patch" "$work/xidi"
unzip -q -o "$zip" -d "$work/patch" || die "the patch zip is damaged"
unzip -q -o "$work/xidi.zip" -d "$work/xidi" || die "the Xidi zip is damaged"

xidi_dll=$(find "$work/xidi" -type f -name 'Xidi.32.dll' | awk 'NR == 1')
[ -n "$xidi_dll" ] || die "the Xidi zip has no Xidi.32.dll; its layout changed, see https://github.com/ThirteenAG/Xidi/releases"
xidi_license=$(find "$work/xidi" -type f -name 'LICENSE*' | awk 'NR == 1')
cp -- "$xidi_dll" "$work/patch/Xidi.32.dll"
[ -n "$xidi_license" ] && cp -- "$xidi_license" "$work/patch/Xidi_LICENSE.txt"

if [ ! -f "$work/patch/dinput8.dll" ] || [ ! -f "$work/patch/scripts/sh3_linux.asi" ]; then
    die "the patch zip is missing dinput8.dll or scripts/sh3_linux.asi"
fi

# ---- 10. Back up conflicts, put the files in ----

# Only now, with everything downloaded and checked: a failed download must not
# leave the game folder half changed

declare -A previous=()
previous_overrides=()
if [ -f "$manifest" ]; then
    while IFS= read -r line; do
        case $line in
            file=*) previous[${line#file=}]=1 ;;
            override=*) previous_overrides+=("${line#override=}") ;;
        esac
    done <"$manifest"
fi

stamp=$(date +%Y%m%d-%H%M%S)
backup=$game/$BACKUP_NAME/$stamp
backed_up=()

# Case-insensitive lookup of a path relative to the game folder; prints the
# real path if something matches
find_ci() {
    local rel=$1 dir=$game name entry
    if [[ $rel == */* ]]; then
        dir=$(find_ci "${rel%/*}") || return 1
        rel=${rel##*/}
    fi
    for entry in "$dir"/* "$dir"/.[!.]*; do
        [ -e "$entry" ] || continue
        name=${entry##*/}
        if [ "${name,,}" = "${rel,,}" ]; then
            printf '%s\n' "$entry"
            return 0
        fi
    done
    return 1
}

move_to_backup() {
    local path=$1 rel
    rel=${path#"$game"/}
    mkdir -p -- "$(dirname -- "$backup/$rel")"
    mv -- "$path" "$backup/$rel"
    backed_up+=("$rel")
}

for item in "${CONFLICTS[@]}"; do
    if path=$(find_ci "$item"); then
        move_to_backup "$path"
    fi
done
for item in "${OWNED[@]}"; do
    if path=$(find_ci "$item") && [ -z "${previous[$item]:-}" ]; then
        move_to_backup "$path"
    fi
done
if [ "${#backed_up[@]}" -gt 0 ]; then
    step "Moved aside into $BACKUP_NAME/$stamp:"
    printf '  %s\n' "${backed_up[@]}"
fi

placed=()
while IFS= read -r src; do
    rel=${src#"$work/patch/"}
    keep=0
    for k in "${KEEP[@]}"; do
        if [ "$rel" = "$k" ] && [ -e "$game/$rel" ]; then
            keep=1
        fi
    done
    if [ "$keep" -eq 1 ]; then
        cp -- "$src" "$game/$rel.new"
        say "  kept your $rel; the newest example is $rel.new (new settings show up there)"
        placed+=("$rel" "$rel.new")
        continue
    fi
    mkdir -p -- "$(dirname -- "$game/$rel")"
    cp -- "$src" "$game/$rel"
    placed+=("$rel")
done < <(find "$work/patch" -type f)
step "Installed ${#placed[@]} files into the game folder"

# ---- 11. DLL override and install paths ----

overrides=()
regvalues=()
if [ "$proton" -eq 1 ]; then
    : # Steam gets the override from the launch options printed at the end
elif [ "${#bottles_cli[@]}" -gt 0 ]; then
    if reg_add 'HKEY_CURRENT_USER\Software\Wine\DllOverrides' dinput8 native,builtin; then
        overrides+=(dinput8)
        step "DLL override: dinput8 = native, builtin"
    else
        warn "could not set the dinput8 override; set it in Bottles: Settings > DLL Overrides, dinput8, native then builtin"
    fi
    # The patch answers these itself; SH3Config.exe still reads them
    winpath=$(windows_game_path)
    for value in installdir data movie sound save; do
        data=$winpath
        [ "$value" = save ] && data="${winpath}savedata\\"
        if reg_add "HKEY_LOCAL_MACHINE\\$INSTALL_KEY" "$value" "$data" &&
            reg_add "HKEY_LOCAL_MACHINE\\SOFTWARE\\Wow6432Node\\KONAMI\\SILENT HILL 3" "$value" "$data"; then
            regvalues+=("$value")
        fi
    done
    [ "${#regvalues[@]}" -eq 5 ] && step "Install paths written to the registry ($winpath)"
else
    warn "bottles-cli not found: set dinput8 to native, then builtin in Bottles under Settings > DLL Overrides yourself"
fi

# ---- 12. Shortcuts ----

if [ "${#bottles_cli[@]}" -gt 0 ]; then
    programs=$(bottles programs -b "$bottle_name" 2>/dev/null || true)
    if [[ $programs != *"Silent Hill 3"* ]]; then
        bottles add -b "$bottle_name" -n "Silent Hill 3" -p "$game/sh3.exe" >/dev/null 2>&1 &&
            step "Added the \"Silent Hill 3\" shortcut"
    fi
    if [ -f "$game/SH3Config.exe" ] && [[ $programs != *"Silent Hill 3 Config"* ]]; then
        bottles add -b "$bottle_name" -n "Silent Hill 3 Config" -p "$game/SH3Config.exe" >/dev/null 2>&1 &&
            step "Added the \"Silent Hill 3 Config\" shortcut"
    fi
fi

# ---- 12.5. Restored audio ----

# The patch plays Lisa.mp3, TV.mp3 and SH3_20016.mp3 from sh3_linux_sounds if
# they are there. We never ship them; if Steam006's PC Fix was installed, its
# SH3FixData/Sounds has them, either still in the game folder or in one of our
# backups. Copy them over (the game folder first, then the backups), never
# overwriting a file already in sh3_linux_sounds.
sounds=$game/sh3_linux_sounds
copied=()
for clip in Lisa.mp3 TV.mp3 SH3_20016.mp3; do
    [ -f "$sounds/$clip" ] && continue
    for source in "$game"/SH3FixData/Sounds "$game/$BACKUP_NAME"/*/SH3FixData/Sounds; do
        if [ -f "$source/$clip" ]; then
            mkdir -p -- "$sounds"
            cp -- "$source/$clip" "$sounds/$clip"
            copied+=("$clip")
            break
        fi
    done
done
if [ "${#copied[@]}" -gt 0 ]; then
    step "Restored audio: copied ${copied[*]} into sh3_linux_sounds"
elif [ ! -d "$sounds" ]; then
    say "  restored audio: no Lisa.mp3, TV.mp3 or SH3_20016.mp3 found; see the README's Restored audio section to add your own"
fi

# ---- 13. Manifest ----

# The release the download came from, for SHLM-Manager and sh3_update.sh
version=local
if [ -z "$local_zip" ]; then
    version=$(curl -fsSL --max-time 20 "https://api.github.com/repos/NullAngst/Silent_Hill_Linux_Mods/releases/latest" 2>/dev/null |
        sed -n 's/^[[:space:]]*"tag_name":[[:space:]]*"\([^"]*\)".*/\1/p' | awk 'NR == 1') || version=
    version=${version:-latest}
fi

{
    printf '# Written by sh3_linux.sh. sh3_linux.sh -u reads it to undo the install.\n'
    printf 'date=%s\n' "$(date '+%Y-%m-%d %H:%M:%S')"
    printf 'patch=%s\n' "${local_zip:-$PATCH_URL}"
    printf 'version=%s\n' "$version"
    printf 'xidi=%s %s\n' "$xidi_tag" "$xidi_url"
    printf 'bottle=%s\n' "$bottle_name"
    printf 'drive_c=%s\n' "$drive_c"
    printf 'sh3_sha256=%s\n' "$hash"
    [ "${#backed_up[@]}" -gt 0 ] && printf 'backup=%s\n' "$BACKUP_NAME/$stamp"
    {
        # what an earlier run placed and is still there, so -u finds it too
        for rel in "${!previous[@]}"; do
            [ -e "$game/$rel" ] && printf '%s\n' "$rel"
        done
        printf '%s\n' "${placed[@]}"
    } | sort -u | sed 's/^/file=/'
    for o in "${overrides[@]}" "${previous_overrides[@]}"; do
        printf 'override=%s\n' "$o"
    done | sort -u
    for v in "${regvalues[@]}"; do
        printf 'regvalue=%s\n' "$v"
    done
} >"$manifest"

# ---- 14. Done ----

if [ "$proton" -eq 1 ]; then
    say "${bold}sh3_linux and Xidi $xidi_tag are in $game.${reset} In Steam:"
    say "  1. Games > Add a Non-Steam Game to My Library, Browse, pick $game/sh3.exe"
    say "  2. In its Properties > Compatibility, tick \"Force the use of a specific Steam Play compatibility tool\" and pick Proton Experimental (or GE-Proton)"
    say "  3. In Properties > General > Launch Options, paste:"
    say ""
    say "     WINEDLLOVERRIDES=\"dinput8=n,b\" %command%"
    say ""
    say "  Without that line Wine uses its own dinput8 and the patch never loads."
else
    say "${bold}Silent Hill 3 is set up in \"$bottle_name\" with sh3_linux and Xidi $xidi_tag: open Bottles, pick the bottle and run the \"Silent Hill 3\" shortcut.${reset}"
fi
