#!/usr/bin/env bash
# sh2_linux.sh: puts Silent Hill 2 with the Enhanced Edition (SH2EE) and this
# repo's over-the-shoulder camera into a Bottles bottle, or into a game folder
# Steam runs through Proton. It never downloads the game itself.
#
# SH2EE comes from its own setup tool (SH2EEsetup.exe, from the SH2EE site),
# which this script runs inside the bottle or through Proton; you pick the
# SH2EE parts in its window as usual. Then the script turns on SH2EE's plugin
# loading, sets the DLL overrides SH2EE needs, and installs the camera:
#   sh2_ots.asi, sh2_ots.ini    beside sh2pc.exe (the ini is kept on updates)
#
# Rerunning it updates the camera, and skips the setup tool once SH2EE is in
# (-e runs it again, to update SH2EE). -u removes the camera. -s puts back a
# save backup the camera's plugin made.
#
# Usage: ./sh2_linux.sh [-b "Bottle Name"] [-c /path/to/drive_c] [-g /path/to/game]
#                       [-p] [-r wined3d|dxvk] [-z camera.zip] [-e SH2EEsetup.exe]
#                       [-u] [-s] [-S NAME] [-y] [-h]

set -euo pipefail
export LC_ALL=C

REPO_URL=https://github.com/NullAngst/Silent_Hill_Linux_Mods
CAMERA_URL=$REPO_URL/releases/latest/download/SH2EE_OTS_Camera.zip
# The same address SH2EE's site and Lutris use; always the newest setup tool
SETUP_URL=https://enhanced.townofsilenthill.com/files/SH2EE/SH2EEsetup.exe
FLATPAK_ID=com.usebottles.bottles
FLATPAK_ROOT=$HOME/.var/app/$FLATPAK_ID/data/bottles/bottles
NATIVE_ROOT=$HOME/.local/share/bottles/bottles
MANIFEST_NAME=_sh2_linux_manifest.txt
# SH2EE's DLLs that Wine must load instead of its own
OVERRIDES=(d3d8 dinput dinput8 dsound xinput1_3)
CAMERA_FILES=(sh2_ots.asi sh2_ots.ini)

bottle_name="Silent Hill 2 Enhanced Edition"
name_given=0
drive_c=
game_src=
renderer=wined3d
local_zip=
local_setup=
proton=0
uninstall=0
restore=0
restore_name=
assume_yes=0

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
Usage: ./sh2_linux.sh [options]

Sets up Silent Hill 2 with SH2EE and the over-the-shoulder camera in a Bottles
bottle, or with -p in a game folder you run through Steam and Proton.

  -b NAME   bottle name (default: "Silent Hill 2 Enhanced Edition"); created
            if missing
  -c PATH   the bottle's drive_c folder, when the script cannot find the bottle
  -g PATH   folder holding sh2pc.exe and data/ to copy in; a folder already
            inside the bottle is used where it is; omit to find it there.
            With -p, the folder Steam runs it from
  -p        Steam and Proton instead of Bottles: installs into the -g folder
            itself, then prints the Steam launch options to set
  -r NAME   renderer for a new bottle: wined3d (default, what SH2EE on Linux
            is tested with) or dxvk
  -z PATH   install the camera from a local SH2EE_OTS_Camera.zip instead of
            the latest release
  -e PATH   run this SH2EEsetup.exe (also forces the setup tool to run, to
            update SH2EE); without -e it is downloaded when SH2EE is missing
  -u        uninstall the camera (SH2EE stays; remove it with its own tools)
  -s        restore a save: lists the backups the plugin made of your saves
            (data/save/sh2_ots_backup) and puts back the one you pick
  -S NAME   restore the backup with this file name (from that list) without
            asking
  -y        no prompts, take the defaults
  -h        this help
EOF
}

while getopts ':b:c:g:r:z:e:S:pusyh' opt; do
    case $opt in
        b) bottle_name=$OPTARG; name_given=1 ;;
        c) drive_c=$OPTARG ;;
        g) game_src=$OPTARG ;;
        r) renderer=$OPTARG ;;
        z) local_zip=$OPTARG ;;
        e) local_setup=$OPTARG ;;
        p) proton=1 ;;
        u) uninstall=1 ;;
        s) restore=1 ;;
        S) restore=1 restore_name=$OPTARG ;;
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
    *) die "-r takes wined3d or dxvk, not $renderer" ;;
esac

# ---- Commands ----

missing=()
for cmd in curl unzip find mktemp sed awk mv cp mkdir rm date tr sort cut dirname basename cat ps sleep; do
    command -v "$cmd" >/dev/null 2>&1 || missing+=("$cmd")
done
[ "${#missing[@]}" -eq 0 ] || die "missing commands: ${missing[*]}"

work=$(mktemp -d "${TMPDIR:-/tmp}/sh2_linux.XXXXXX")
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

# Case-insensitive lookup of a file in the game folder; prints the real path
find_ci() {
    local name entry
    name=$(printf '%s' "$1" | tr '[:upper:]' '[:lower:]')
    for entry in "$game"/*; do
        [ -e "$entry" ] || continue
        if [ "$(basename -- "$entry" | tr '[:upper:]' '[:lower:]')" = "$name" ]; then
            printf '%s\n' "$entry"
            return 0
        fi
    done
    return 1
}

bottles_cli=()
data_root=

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
        yml=$HOME/.var/app/$FLATPAK_ID/data/sh2_linux_environment.yml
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

# ---- Where the game is ----

if [ "$proton" -eq 1 ]; then
    [ -n "$game_src" ] || die "-p needs -g with the folder Steam runs sh2pc.exe from"
    game=$(expand_path "$game_src")
    [ -f "$game/sh2pc.exe" ] || die "$game has no sh2pc.exe"
    game=$(cd -- "$game" && pwd) || die "cannot enter $game"
    step "Game (Steam and Proton): $game"
else
    if command -v flatpak >/dev/null 2>&1 && flatpak info "$FLATPAK_ID" >/dev/null 2>&1; then
        bottles_cli=(flatpak run --command=bottles-cli "$FLATPAK_ID")
        data_root=$FLATPAK_ROOT
    elif command -v bottles-cli >/dev/null 2>&1; then
        bottles_cli=(bottles-cli)
        data_root=$NATIVE_ROOT
    fi
    if [ "${#bottles_cli[@]}" -eq 0 ] && [ -z "$drive_c" ]; then
        die "Bottles not found. Install it from Flathub (https://flathub.org/apps/$FLATPAK_ID), pass -c with the bottle's drive_c folder, or use -p for Steam and Proton."
    fi

    if [ -n "$drive_c" ]; then
        drive_c=$(expand_path "$drive_c")
        [ -f "$drive_c/../bottle.yml" ] || die "$drive_c has no bottle.yml one level up; is it a Bottles drive_c?"
        found_name=$(yml_name "$drive_c/../bottle.yml")
        if [ -n "$found_name" ]; then
            [ "$name_given" -eq 1 ] && [ "$found_name" != "$bottle_name" ] &&
                warn "-b says \"$bottle_name\" but that drive_c belongs to \"$found_name\"; using \"$found_name\""
            bottle_name=$found_name
        fi
    elif ! drive_c=$(find_bottle_by_name "$bottle_name"); then
        drive_c=
        { [ "$uninstall" -eq 1 ] || [ "$restore" -eq 1 ]; } && die "no bottle named \"$bottle_name\" found; pass -b or -c"
        say "No bottle named \"$bottle_name\" found."
        answer=$(ask "Path to the bottle's drive_c, or Enter to create a new bottle:" "")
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

    default_game="$drive_c/Program Files/Silent Hill 2"
    game=

    # Copies the game into the bottle, once. Copying over a finished copy would
    # put the original's old saves over the ones made since. The marker file
    # tells a finished copy from one that was interrupted.
    copy_game_in() {
        local from=$1 marker=$default_game/.sh2_linux_copying
        if [ -f "$default_game/sh2pc.exe" ] && [ ! -e "$marker" ]; then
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
        [ -f "$game_src/sh2pc.exe" ] || die "$game_src has no sh2pc.exe"
        game_src=$(cd -- "$game_src" && pwd) || die "cannot enter $game_src"
        case $game_src in
            "$drive_c"/*)
                # already in the bottle: use it where it is
                game=$game_src
                ;;
            *)
                { [ "$uninstall" -eq 1 ] || [ "$restore" -eq 1 ]; } && die "$game_src is not in the bottle ($drive_c); give the game folder inside it"
                copy_game_in "$game_src"
                ;;
        esac
    else
        candidates=()
        while IFS= read -r exe; do
            candidates+=("${exe%/*}")
        done < <(find "$drive_c" -type f -iname 'sh2pc.exe' 2>/dev/null)
        if [ "${#candidates[@]}" -eq 1 ] || { [ "${#candidates[@]}" -gt 1 ] && { [ "$assume_yes" -eq 1 ] || [ ! -t 0 ]; }; }; then
            game=${candidates[0]}
        else
            [ "${#candidates[@]}" -gt 1 ] && say "More than one Silent Hill 2 found:" && printf '  %s\n' "${candidates[@]}"
            answer=$(ask "Path to the game folder (the one holding sh2pc.exe):" "${candidates[0]:-}")
            [ -n "$answer" ] || die "no game folder given; pass -g with your game folder"
            game=$(expand_path "$answer")
        fi
    fi
    [ -f "$game/sh2pc.exe" ] || die "$game has no sh2pc.exe"
    game=$(cd -- "$game" && pwd) || die "cannot enter $game"
    case $game in
        "$drive_c"/*) ;;
        *) die "the game must be inside the bottle's drive_c ($drive_c); pass -g to copy it in" ;;
    esac
    step "Game: $game"
fi

manifest=$game/$MANIFEST_NAME

reg_add() {
    [ "${#bottles_cli[@]}" -gt 0 ] || return 1
    bottles reg add -b "$bottle_name" -k "$1" -v "$2" -d "$3" -t REG_SZ >/dev/null 2>&1
}

# ---- Restore a save backup ----

if [ "$restore" -eq 1 ]; then
    # data/save, whatever the case of either folder
    saves=$game/data/save
    for d in "$game"/*/; do
        [ "$(basename -- "$d" | tr '[:upper:]' '[:lower:]')" = data ] || continue
        saves=${d%/}/save
        for e in "$d"*/; do
            [ "$(basename -- "$e" | tr '[:upper:]' '[:lower:]')" = save ] && saves=${e%/}
        done
    done
    backups=$saves/sh2_ots_backup
    [ -d "$backups" ] || die "no save backups in $backups yet; the plugin makes them each time the game saves"
    list=()
    while IFS= read -r f; do
        list+=("$f")
    done < <(find "$backups" -maxdepth 1 -type f -name '*.*-*' | awk -F. '{ print $NF "\t" $0 }' | sort -r | cut -f2-)
    [ "${#list[@]}" -gt 0 ] || die "no save backups in $backups"
    answer=
    if [ -n "$restore_name" ]; then
        case $restore_name in
            */* | .* | "") die "-S takes a backup's file name from $backups" ;;
        esac
        [ -f "$backups/$restore_name" ] || die "no backup $restore_name in $backups"
        i=1
        for f in "${list[@]}"; do
            [ "${f##*/}" = "$restore_name" ] && answer=$i
            i=$((i + 1))
        done
        [ -n "$answer" ] || die "$restore_name is not a save backup"
    elif [ "$assume_yes" -eq 1 ] || [ ! -t 0 ]; then
        die "-s needs a terminal to pick from; run it without -y, or name the backup with -S"
    else
        step "Save backups in $backups, newest first:"
        i=1
        for f in "${list[@]}"; do
            b=${f##*/}
            stamp=${b##*.}
            shown=${b%.*}
            printf '  %3d  %-28s %s-%s-%s %s:%s:%s\n' "$i" "${shown//+//}" "${stamp:0:4}" "${stamp:4:2}" "${stamp:6:2}" "${stamp:9:2}" "${stamp:11:2}" "${stamp:13:2}"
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
    # the plugin turns each folder separator under data/save into a +
    target=$saves/${name//+//}
    mkdir -p -- "$(dirname -- "$target")"
    if [ -f "$target" ]; then
        # the save being replaced is kept too, so a restore can be undone with -s
        cp -- "$target" "$backups/$name.$(date +%Y%m%d-%H%M%S)"
    fi
    cp -- "$chosen" "$target"
    step "Restored ${name//+//} from ${b##*.}. The save it replaced is in the backup list too, so -s can undo this."
    exit 0
fi

# ---- Uninstall (the camera only) ----

if [ "$uninstall" -eq 1 ]; then
    [ -f "$manifest" ] || die "no $MANIFEST_NAME in $game, so nothing to undo"
    while IFS= read -r line; do
        case $line in
            file=*)
                rm -f -- "${game:?}/${line#file=}"
                say "  removed ${line#file=}"
                ;;
        esac
    done <"$manifest"
    rm -f -- "$manifest"
    say "The camera is removed. SH2EE stays; its setup tool can remove or repair it."
    exit 0
fi

# ---- SH2EE ----

run_setup_tool() {
    local exe=$1
    if [ "$proton" -eq 1 ]; then
        local steam proton_bin prefix
        for steam in "$HOME/.steam/steam" "$HOME/.local/share/Steam" "$HOME/.var/app/com.valvesoftware.Steam/data/Steam"; do
            [ -d "$steam/steamapps" ] || continue
            # the newest Proton by name; sort -V is in GNU and BSD sort
            proton_bin=$(find "$steam/compatibilitytools.d" "$steam/steamapps/common" -maxdepth 2 -name proton -type f 2>/dev/null |
                sort -V | awk 'END { print }')
            [ -n "$proton_bin" ] && break
        done
        if [ -z "${proton_bin:-}" ]; then
            warn "no Proton found under your Steam folder. Run $exe once yourself (add it to Steam as a non-Steam game with Proton, or use protontricks-launch), then run this script again."
            return 1
        fi
        # A prefix of its own: the setup tool only writes into the game folder
        prefix=$HOME/.local/share/sh2_linux/setup_prefix
        mkdir -p -- "$prefix"
        step "Running SH2EE's setup tool with $(basename -- "$(dirname -- "$proton_bin")"). Pick the parts you want in its window and let it finish."
        (cd -- "$game" && STEAM_COMPAT_CLIENT_INSTALL_PATH=$steam STEAM_COMPAT_DATA_PATH=$prefix "$proton_bin" run "$exe") ||
            warn "the setup tool exited with an error"
    else
        step "Running SH2EE's setup tool in \"$bottle_name\". Pick the parts you want in its window and let it finish."
        bottles run -b "$bottle_name" -e "$exe" || warn "the setup tool exited with an error"
    fi
    # Some runners return before the window closes; wait for the user then,
    # or with no terminal (-y, SHLM-Manager) for the tool's process to end
    if [ "$assume_yes" -eq 0 ] && [ -t 0 ]; then
        ask "Press Enter once the SH2EE setup tool has finished and its window is closed." "" >/dev/null
    else
        step "Waiting for SH2EE's setup tool to close (its window may be behind this one)"
        sleep 5
        local waited=0
        while [ "$waited" -lt 1800 ] &&
            # not this script itself, whose -e names the same file
            ps -eo args= 2>/dev/null | awk 'tolower($0) ~ /sh2eesetup\.exe/ && !/awk/ && !/sh2_linux\.sh/ { found = 1 } END { exit !found }'; do
            sleep 2
            waited=$((waited + 2))
        done
    fi
}

if [ -n "$local_setup" ] || ! find_ci d3d8.ini >/dev/null; then
    if [ -n "$local_setup" ]; then
        local_setup=$(expand_path "$local_setup")
        [ -f "$local_setup" ] || die "no such file: $local_setup"
        # a second -e often names the copy the first run left in the game folder
        [ "$local_setup" -ef "$game/SH2EEsetup.exe" ] || cp -- "$local_setup" "$game/SH2EEsetup.exe"
    else
        step "Downloading SH2EE's setup tool: $SETUP_URL"
        curl -fL --retry 3 -o "$game/SH2EEsetup.exe" "$SETUP_URL" ||
            die "could not download it. Get SH2EEsetup.exe from https://enhanced.townofsilenthill.com/SH2/ and pass it with -e"
    fi
    run_setup_tool "$game/SH2EEsetup.exe" || true
fi
ini=$(find_ci d3d8.ini) || die "SH2EE is not in $game yet (no d3d8.ini). Run the script again and let the setup tool finish, or pass -e with SH2EEsetup.exe."
step "SH2EE: found $(basename -- "$ini")"

# Plugin loading on, from the game folder. awk instead of sed -i, which is
# GNU-only; the line keeps its own ending (SH2EE writes CRLF)
set_ini() {
    local key=$1 value=$2 tmp
    tmp=$work/d3d8.ini
    if awk -v key="$key" -v value="$value" '
        BEGIN { k = tolower(key); found = 0 }
        {
            line = $0
            cr = (substr(line, length(line), 1) == "\r") ? "\r" : ""
            body = cr == "" ? line : substr(line, 1, length(line) - 1)
            split(body, parts, "=")
            name = tolower(parts[1]); gsub(/[ \t]/, "", name)
            if (name == k && index(body, "=") > 0) {
                prefix = substr(body, 1, index(body, "="))
                print prefix " " value cr
                found = 1
                next
            }
            print line
        }
        END { exit found ? 0 : 1 }' "$ini" >"$tmp"; then
        cat -- "$tmp" >"$ini"
        rm -f -- "$tmp"
        return 0
    fi
    rm -f -- "$tmp"
    return 1
}
if set_ini LoadPlugins 1 && set_ini LoadFromScriptsOnly 0; then
    step "d3d8.ini: plugin loading on (LoadPlugins = 1, LoadFromScriptsOnly = 0)"
else
    warn "d3d8.ini has no LoadPlugins or LoadFromScriptsOnly line; turn on \"Enable loading ASI plugins\" in SH2EEconfig.exe"
fi

# ---- The camera ----

zip=$work/camera.zip
if [ -n "$local_zip" ]; then
    local_zip=$(expand_path "$local_zip")
    [ -f "$local_zip" ] || die "no such file: $local_zip"
    cp -- "$local_zip" "$zip"
    step "Camera: $local_zip"
else
    step "Downloading the camera: $CAMERA_URL"
    curl -fL --retry 3 -o "$zip" "$CAMERA_URL" || die "download failed: $CAMERA_URL"
fi
mkdir -p -- "$work/camera"
unzip -q -o "$zip" -d "$work/camera" || die "the camera zip is damaged"
[ -f "$work/camera/sh2_ots.asi" ] || die "the camera zip has no sh2_ots.asi"

# Two camera mods fight; sh2cammod is moved aside, never deleted, and only once
# ours is here to take its place
backup=$game/_sh2_linux_backup/$(date +%Y%m%d-%H%M%S)
for f in "$game"/*; do
    [ -e "$f" ] || continue
    case $(basename -- "$f" | tr '[:upper:]' '[:lower:]') in
        *cammod*)
            mkdir -p -- "$backup"
            mv -- "$f" "$backup/"
            step "Moved $(basename -- "$f") (sh2cammod) aside into ${backup#"$game"/}"
            ;;
    esac
done

placed=()
for f in "${CAMERA_FILES[@]}"; do
    if [ "$f" = sh2_ots.ini ] && [ -f "$game/$f" ]; then
        cp -- "$work/camera/$f" "$game/$f.new"
        placed+=("$f.new")
        say "  kept your $f; the newest example is $f.new (new settings show up there)"
    else
        cp -- "$work/camera/$f" "$game/$f"
    fi
    placed+=("$f")
done
for f in LICENSE LICENSE_MinHook.txt; do
    if [ -f "$work/camera/$f" ]; then
        cp -- "$work/camera/$f" "$game/sh2_ots_$f"
        placed+=("sh2_ots_$f")
    fi
done
step "Camera installed beside sh2pc.exe"

# ---- DLL overrides and shortcuts ----

if [ "$proton" -eq 0 ]; then
    if [ "${#bottles_cli[@]}" -gt 0 ]; then
        set_ok=0
        for dll in "${OVERRIDES[@]}"; do
            reg_add 'HKEY_CURRENT_USER\Software\Wine\DllOverrides' "$dll" native,builtin && set_ok=$((set_ok + 1))
        done
        if [ "$set_ok" -eq "${#OVERRIDES[@]}" ]; then
            step "DLL overrides: ${OVERRIDES[*]} = native, builtin"
        else
            warn "not every DLL override went in; in Bottles, Settings > DLL Overrides, set ${OVERRIDES[*]} to native then builtin"
        fi
        programs=$(bottles programs -b "$bottle_name" 2>/dev/null || true)
        if [[ $programs != *"Silent Hill 2"* ]]; then
            bottles add -b "$bottle_name" -n "Silent Hill 2" -p "$game/sh2pc.exe" >/dev/null 2>&1 && step "Added the \"Silent Hill 2\" shortcut"
        fi
        if cfg=$(find_ci SH2EEconfig.exe) && [[ $programs != *"SH2EE Config"* ]]; then
            bottles add -b "$bottle_name" -n "SH2EE Config" -p "$cfg" >/dev/null 2>&1 && step "Added the \"SH2EE Config\" shortcut"
        fi
    else
        warn "bottles-cli not found: in Bottles, Settings > DLL Overrides, set ${OVERRIDES[*]} to native then builtin"
    fi
fi

# The release the download came from, for SHLM-Manager and sh2_update.sh
version=local
if [ -z "$local_zip" ]; then
    version=$(curl -fsSL --max-time 20 "https://api.github.com/repos/NullAngst/Silent_Hill_Linux_Mods/releases/latest" 2>/dev/null |
        sed -n 's/^[[:space:]]*"tag_name":[[:space:]]*"\([^"]*\)".*/\1/p' | awk 'NR == 1') || version=
    version=${version:-latest}
fi

# What an earlier run placed and is still there, so -u finds it too
earlier=()
if [ -f "$manifest" ]; then
    while IFS= read -r rel; do
        [ -e "$game/$rel" ] && earlier+=("$rel")
    done < <(sed -n 's/^file=//p' "$manifest")
fi

{
    printf '# Written by sh2_linux.sh. sh2_linux.sh -u reads it to remove the camera.\n'
    printf 'date=%s\n' "$(date '+%Y-%m-%d %H:%M:%S')"
    printf 'camera=%s\n' "${local_zip:-$CAMERA_URL}"
    printf 'version=%s\n' "$version"
    printf 'mode=%s\n' "$([ "$proton" -eq 1 ] && printf 'proton' || printf 'bottles %s' "$bottle_name")"
    printf 'file=%s\n' "${placed[@]}" "${earlier[@]}" | sort -u
} >"$manifest"

# ---- Done ----

if [ "$proton" -eq 1 ]; then
    say "${bold}SH2EE and the camera are in $game.${reset} In Steam:"
    say "  1. Games > Add a Non-Steam Game to My Library, Browse, pick $game/sh2pc.exe"
    say "     (or SH2EEconfig.exe, to get SH2EE's settings window first)"
    say "  2. In its Properties > Compatibility, tick \"Force the use of a specific Steam Play compatibility tool\" and pick Proton Experimental (or GE-Proton)"
    say "  3. In Properties > General > Launch Options, paste:"
    say ""
    say "     WINEDLLOVERRIDES=\"d3d8,dinput,dinput8,dsound,xinput1_3=n,b\" %command%"
    say ""
    say "  Without that line nothing from SH2EE loads, the camera included."
else
    say "${bold}Silent Hill 2 is set up in \"$bottle_name\" with SH2EE and the camera: open Bottles, pick the bottle and run \"SH2EE Config\" once to set your resolution, then \"Silent Hill 2\".${reset}"
fi
say "With DXVK, if fades or the pause screen look wrong, set \"Front buffer data capture method\" to \"Use DirectX\" in SH2EEconfig.exe."
