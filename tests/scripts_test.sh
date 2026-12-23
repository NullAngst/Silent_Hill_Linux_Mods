#!/usr/bin/env bash
# Runs the install and update scripts on made-up game folders, with the zips
# from tools/package.sh. No game, no Wine, no Bottles and no internet needed:
# a stand-in for curl hands over the local zips.
#
# Usage: bash tests/scripts_test.sh <folder package.sh wrote to>

set -euo pipefail
export LC_ALL=C

die() {
    printf 'scripts_test: %s\n' "$1" >&2
    exit 1
}

[ "$#" -eq 1 ] || die "usage: bash tests/scripts_test.sh <folder package.sh wrote to>"
missing=()
for cmd in mktemp zip unzip find sort grep cat mkdir cp rm chmod sleep timeout; do
    command -v "$cmd" >/dev/null 2>&1 || missing+=("$cmd")
done
[ "${#missing[@]}" -eq 0 ] || die "missing commands: ${missing[*]}"

repo=$(cd -- "$(dirname -- "$0")/.." && pwd) || die "cannot find the repository"
dist=$(cd -- "$1" && pwd) || die "no such folder: $1"
sh2_zip=$dist/SH2EE_OTS_Camera.zip
sh3_zip=$dist/SH3_Linux_Modernization.zip
sh4_zip=$dist/SH4_Linux_Modernization.zip
for z in "$sh2_zip" "$sh3_zip" "$sh4_zip"; do
    [ -f "$z" ] || die "missing $z; run tools/package.sh first"
done

work=$(mktemp -d "${TMPDIR:-/tmp}/scripts_test.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
export HOME=$work/home
mkdir -p -- "$HOME" "$work/bin" "$work/xidi/Win32"

printf 'dll' >"$work/xidi/Win32/Xidi.32.dll"
printf 'license' >"$work/xidi/LICENSE"
(cd -- "$work/xidi" && zip -qr ../xidi.zip .) || die "zip failed"

# GitHub's API refuses (its hourly limit), downloads work
cat >"$work/bin/curl" <<CURL
#!/usr/bin/env bash
out= previous=
for a in "\$@"; do
    [ "\$previous" = -o ] && out=\$a
    previous=\$a
done
case "\$*" in
    *api.github.com*) exit 22 ;;
    *Xidi*) cp -- "$work/xidi.zip" "\$out" ;;
    *SH2EE_OTS*) cp -- "$sh2_zip" "\$out" ;;
    *SH3_Linux*) cp -- "$sh3_zip" "\$out" ;;
    *SH4_Linux*) cp -- "$sh4_zip" "\$out" ;;
    *) exit 22 ;;
esac
CURL
chmod +x "$work/bin/curl"
PATH=$work/bin:$PATH

failures=0
check() {
    # check <what> <expected> <got>
    if [ "$2" = "$3" ]; then
        printf 'ok    %s\n' "$1"
    else
        printf 'FAIL  %s\n      expected: %s\n      got:      %s\n' "$1" "$2" "$3"
        failures=$((failures + 1))
    fi
}

log=$work/last.log
run() {
    # The script's exit code; its output goes to the log. The time limit is for a script that waits on something
    local code=0
    timeout 60 bash "$@" >"$log" 2>&1 </dev/null || code=$?
    printf '%s' "$code"
}

listing() { (cd -- "$1" && find . -type f | sort); }
content() { cat -- "$1" 2>/dev/null || printf '(missing)'; }

make_sh2() {
    mkdir -p -- "$1/data"
    printf 'MZ' >"$1/sh2pc.exe"
    printf 'MZ' >"$1/SH2EEsetup.exe"
    printf '[x]\r\nLoadPlugins = 0\r\nLoadFromScriptsOnly = 1\r\n' >"$1/d3d8.ini"
}
make_sh3() {
    mkdir -p -- "$1/data" "$1/savedata"
    printf 'MZ' >"$1/sh3.exe"
    printf 'old save' >"$1/savedata/SAVE1"
    printf 'FusionFix loader' >"$1/dinput8.dll"
}
make_sh4() {
    mkdir -p -- "$1/data" "$1/save"
    printf 'MZ' >"$1/SILENT HILL 4.exe"
    printf 'GOG wrapper' >"$1/dinput8.dll"
}

sh2=$repo/Silent_Hill_2_EE/sh2_linux.sh
sh3=$repo/Silent_Hill_3/sh3_linux.sh
sh4=$repo/Silent_Hill_4/sh4_linux.sh

# ---- Install and uninstall, more than once: the folder ends as it began ----

g="$work/sh4 cycle"
make_sh4 "$g"
before=$(listing "$g")
for n in 1 2 3; do
    check "SH4: install $n" 0 "$(run "$sh4" -y -p -g "$g" -z "$sh4_zip" -x "$work/xidi.zip")"
    check "SH4: our loader is in place" no "$(grep -q '^GOG wrapper$' "$g/dinput8.dll" && printf yes || printf no)"
    check "SH4: uninstall $n" 0 "$(run "$sh4" -y -u -p -g "$g")"
    check "SH4: GOG's dinput8.dll is back" "GOG wrapper" "$(content "$g/dinput8.dll")"
    check "SH4: nothing of ours is left" "$before" "$(listing "$g")"
    sleep 1     # backup folders are named to the second
done

g="$work/sh3 cycle"
make_sh3 "$g"
for n in 1 2; do
    check "SH3: install $n" 0 "$(run "$sh3" -y -p -g "$g" -z "$sh3_zip" -x "$work/xidi.zip")"
    check "SH3: uninstall $n" 0 "$(run "$sh3" -y -u -p -g "$g")"
    check "SH3: the loader that was there is back" "FusionFix loader" "$(content "$g/dinput8.dll")"
    sleep 1
done

# ---- A download that fails leaves the folder alone ----

g="$work/sh4 failed"
make_sh4 "$g"
before=$(listing "$g")
check "SH4: a missing patch zip is an error" 1 "$(run "$sh4" -y -p -g "$g" -z /no/such.zip -x "$work/xidi.zip")"
check "SH4: and changes nothing" "$before" "$(listing "$g")"
g="$work/sh3 failed"
make_sh3 "$g"
before=$(listing "$g")
check "SH3: a missing patch zip is an error" 1 "$(run "$sh3" -y -p -g "$g" -z /no/such.zip -x "$work/xidi.zip")"
check "SH3: and changes nothing" "$before" "$(listing "$g")"
g="$work/sh2 failed"
make_sh2 "$g"
printf 'cammod' >"$g/sh2cammod.asi"
check "SH2: a missing camera zip is an error" 1 "$(run "$sh2" -y -p -g "$g" -z /no/such.zip)"
check "SH2: and leaves sh2cammod where it was" "cammod" "$(content "$g/sh2cammod.asi")"

# ---- SH2: sh2cammod aside, SH2EE's setup tool named with -e, uninstall ----

check "SH2: install" 0 "$(run "$sh2" -y -p -g "$g" -z "$sh2_zip")"
check "SH2: sh2cammod is moved aside" "(missing)" "$(content "$g/sh2cammod.asi")"
check "SH2: into the backup folder" 1 "$(find "$g/_sh2_linux_backup" -type f -name sh2cammod.asi | grep -c .)"
printf '; mine\n' >>"$g/sh2_ots.ini"
check "SH2: install again" 0 "$(run "$sh2" -y -p -g "$g" -z "$sh2_zip")"
check "SH2: the settings file is kept" 1 "$(grep -c '^; mine$' "$g/sh2_ots.ini")"
check "SH2: with the newest example beside it" yes "$([ -f "$g/sh2_ots.ini.new" ] && printf yes || printf no)"
check "SH2: uninstall" 0 "$(run "$sh2" -y -u -p -g "$g")"
check "SH2: the plugin and the example are gone" "" "$(find "$g" -maxdepth 1 -name 'sh2_ots*' ! -name sh2_ots.ini | sort)"

proton="$HOME/.local/share/Steam/steamapps/common/Proton 9.0"
mkdir -p -- "$proton" "$HOME/.local/share/Steam/compatibilitytools.d"
printf '#!/bin/sh\nexit 0\n' >"$proton/proton"
chmod +x "$proton/proton"
g="$work/sh2 setup"
make_sh2 "$g"
check "SH2: -e with the setup tool already in the game folder" 0 "$(run "$sh2" -y -p -g "$g" -z "$sh2_zip" -e "$g/SH2EEsetup.exe")"
printf 'MZ' >"$work/SH2EEsetup.exe"
check "SH2: -e does not wait for itself" 0 "$(run "$sh2" -y -p -g "$g" -z "$sh2_zip" -e "$work/SH2EEsetup.exe")"

# ---- Running the installer again on the original folder keeps the saves made since ----

mkdir -p -- "$work/bottle/drive_c"
printf 'Name: Silent Hill 3\n' >"$work/bottle/bottle.yml"
make_sh3 "$work/sh3 original"
save="$work/bottle/drive_c/Program Files/Silent Hill 3/savedata/SAVE1"
for n in 1 2; do
    run "$sh3" -y -c "$work/bottle/drive_c" -g "$work/sh3 original" -z "$sh3_zip" -x "$work/xidi.zip" >/dev/null
    [ "$n" -eq 1 ] && {
        check "SH3: the game is copied into the bottle" "old save" "$(content "$save")"
        printf 'twenty hours later' >"$save"
    }
done
check "SH3: a second run keeps the newer save" "twenty hours later" "$(content "$save")"

# ---- Updates ----

g="$work/sh4 update"
make_sh4 "$g"
run "$sh4" -y -p -g "$g" -z "$sh4_zip" -x "$work/xidi.zip" >/dev/null
check "SH4: update while GitHub's API refuses" 0 "$(run "$repo/Silent_Hill_4/sh4_update.sh" "$g")"
check "SH4: the update is in the manifest" 1 "$(grep -c '^updated=' "$g/_sh4_linux_manifest.txt")"
run "$sh4" -y -p -g "$g" -z "$sh4_zip" -x "$work/xidi.zip" >/dev/null
run "$sh4" -y -u -p -g "$g" >/dev/null
check "SH4: update, install, uninstall: nothing of ours is left" "" "$(find "$g" -name '*.new' -o -name 'sh4_linux*' -type f)"
g="$work/sh3 update"
make_sh3 "$g"
run "$sh3" -y -p -g "$g" -z "$sh3_zip" -x "$work/xidi.zip" >/dev/null
check "SH3: update while GitHub's API refuses" 0 "$(run "$repo/Silent_Hill_3/sh3_update.sh" "$g")"
g="$work/sh2 update"
make_sh2 "$g"
run "$sh2" -y -p -g "$g" -z "$sh2_zip" >/dev/null
check "SH2: update while GitHub's API refuses" 0 "$(run "$repo/Silent_Hill_2_EE/sh2_update.sh" "$g")"

if [ "$failures" -gt 0 ]; then
    printf '%d FAILED\n' "$failures"
    exit 1
fi
printf 'all passed\n'
