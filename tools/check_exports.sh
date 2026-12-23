#!/usr/bin/env bash
# Checks the built plugins and the SH3 and SH4 loader (dinput8.dll) before anything ships:
#   - each .asi is a 32-bit PE
#   - each exports what its loader calls (SH2EE calls InitializeASI; a file
#     without it loads and then silently never starts)
#   - each imports only DLLs that Wine handles well: kernel32, user32 and the
#     MinGW C runtime (msvcrt). Anything else fails the job.
#
# Usage: bash tools/check_exports.sh <build folder>

set -euo pipefail
export LC_ALL=C

die() {
    printf 'check_exports: %s\n' "$1" >&2
    exit 1
}

[ "$#" -eq 1 ] || die "usage: bash tools/check_exports.sh <build folder>"
build=$1
[ -d "$build" ] || die "no such folder: $build"

objdump=
for candidate in i686-w64-mingw32-objdump objdump; do
    if command -v "$candidate" >/dev/null 2>&1; then
        objdump=$candidate
        break
    fi
done
missing=
command -v find >/dev/null 2>&1 || missing="$missing find"
command -v grep >/dev/null 2>&1 || missing="$missing grep"
command -v sed >/dev/null 2>&1 || missing="$missing sed"
command -v tr >/dev/null 2>&1 || missing="$missing tr"
[ -n "$objdump" ] || missing="$missing i686-w64-mingw32-objdump"
[ -z "$missing" ] || die "missing commands:$missing"

# Plugin file name, then the exports it must have, space separated
required_exports() {
    case "$1" in
        sh2_ots.asi) printf '%s\n' "InitializeASI" ;;
        sh3_linux.asi) printf '%s\n' "InitializeASI" ;;
        sh4_linux.asi) printf '%s\n' "InitializeASI" ;;
        dinput8.dll) printf '%s\n' "DirectInput8Create DllCanUnloadNow DllGetClassObject" ;;
        *) printf '%s\n' "" ;;
    esac
}

allowed_import() {
    case "$1" in
        kernel32.dll | user32.dll | msvcrt.dll) return 0 ;;
        *) return 1 ;;
    esac
}

found=0
failed=0
while IFS= read -r asi; do
    found=$((found + 1))
    name=${asi##*/}
    dump=$("$objdump" -p -- "$asi")

    # Here-strings, not pipes: grep -q exits early and pipefail would count
    # the writer's SIGPIPE as a failure
    if [[ $dump != *pei-i386* ]]; then
        printf 'FAIL %s: not a 32-bit PE\n' "$name" >&2
        failed=1
    fi

    exports=$(printf '%s\n' "$dump" | sed -n '/\[Ordinal\/Name Pointer\] Table/,/^$/p')
    for export in $(required_exports "$name"); do
        # word splitting above is intended: the list is space separated
        if grep -qw -- "$export" <<<"$exports"; then
            printf 'ok   %s exports %s\n' "$name" "$export"
        else
            printf 'FAIL %s does not export %s\n' "$name" "$export" >&2
            failed=1
        fi
    done

    while IFS= read -r dll; do
        lower=$(printf '%s' "$dll" | tr '[:upper:]' '[:lower:]')
        if allowed_import "$lower"; then
            printf 'ok   %s imports %s\n' "$name" "$dll"
        else
            printf 'FAIL %s imports %s, which is not on the allowed list\n' "$name" "$dll" >&2
            failed=1
        fi
    done < <(printf '%s\n' "$dump" | sed -n 's/^[[:space:]]*DLL Name: //p')
done < <(find "$build" -type f \( -name '*.asi' -o -name 'dinput8.dll' \))

[ "$found" -gt 0 ] || die "no .asi files under $build"
[ "$failed" -eq 0 ] || die "one or more checks failed"
printf 'All %d plugin(s) passed.\n' "$found"
