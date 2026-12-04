#!/usr/bin/env bash
# Builds SHLM-Manager-x86_64.AppImage: PyInstaller bundles Python, PyQt6 and
# the app into one folder, appimagetool packs that folder into the AppImage.
# The build workflow runs this on a release; it works the same on any Linux
# with Python 3 and pip.
#
# Usage: bash gui/build_appimage.sh [version] [output folder]
#   version        shown in the app and compared with the newest release
#                  (default: dev)
#   output folder  where the AppImage goes (default: dist)
#
# Needs: python3 with pip (PyQt6 and PyInstaller are installed with pip if
# missing), curl (to fetch appimagetool if it is not on the PATH).

set -euo pipefail

version=${1:-dev}
out=${2:-dist}

die() {
    printf 'error: %s\n' "$*" >&2
    exit 1
}

say() {
    printf '==> %s\n' "$*"
}

missing=()
for tool in python3 curl; do
    command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
done
[ "${#missing[@]}" -eq 0 ] || die "missing: ${missing[*]}"

repo=$(cd -- "$(dirname -- "$0")/.." && pwd) || die "cannot find the repository"
mkdir -p -- "$out"
out=$(cd -- "$out" && pwd) || die "cannot enter $out"
work=$(mktemp -d "${TMPDIR:-/tmp}/shlm_build.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# ---- Python packages ----

if ! python3 -c 'import PyQt6.QtWidgets, PyInstaller' >/dev/null 2>&1; then
    say "Installing PyQt6 and PyInstaller with pip"
    python3 -m pip install --upgrade PyQt6 pyinstaller ||
        python3 -m pip install --break-system-packages --upgrade PyQt6 pyinstaller ||
        die "pip could not install PyQt6 and PyInstaller"
fi

# ---- The app, with its version written in ----

mkdir -p -- "$work/src"
cp -R -- "$repo/gui/shlm_manager" "$work/src/"
printf '__version__ = "%s"\n' "$version" >"$work/src/shlm_manager/version.py"
printf 'import sys\nfrom shlm_manager.app import main\nsys.exit(main())\n' >"$work/launch.py"

# Every repository file the app reads (scripts, default inis, banners, font)
data_args=()
while IFS= read -r rel; do
    [ -f "$repo/$rel" ] || die "missing $rel"
    data_args+=(--add-data "$repo/$rel:repo/$(dirname -- "$rel")")
done < <(cd -- "$work/src" && python3 -c 'from shlm_manager.games import bundled; print("\n".join(bundled()))')

say "Bundling with PyInstaller"
python3 -m PyInstaller --noconfirm --clean --windowed --log-level WARN \
    --name shlm-manager \
    --paths "$work/src" \
    --distpath "$work/dist" --workpath "$work/build" --specpath "$work" \
    "${data_args[@]}" \
    "$work/launch.py"

# ---- The AppDir ----

appdir=$work/SHLM-Manager.AppDir
mkdir -p -- "$appdir/usr/bin"
cp -R -- "$work/dist/shlm-manager" "$appdir/usr/bin/"
cp -- "$repo/gui/shlm-manager.png" "$appdir/shlm-manager.png"
ln -s shlm-manager.png "$appdir/.DirIcon"
cat >"$appdir/shlm-manager.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=SHLM-Manager
Comment=Install, update and set up the Silent Hill Linux Mods
Exec=shlm-manager
Icon=shlm-manager
Categories=Game;Utility;
Terminal=false
EOF
cat >"$appdir/AppRun" <<'EOF'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
exec "$here/usr/bin/shlm-manager/shlm-manager" "$@"
EOF
chmod +x "$appdir/AppRun"

# ---- Pack it ----

tool=$(command -v appimagetool 2>/dev/null || true)
if [ -z "$tool" ]; then
    say "Fetching appimagetool (continuous build)"
    tool=$work/appimagetool
    curl -fL --retry 3 -o "$tool" \
        https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage ||
        die "could not download appimagetool"
    chmod +x "$tool"
fi
say "Packing the AppImage"
# Extract-and-run: build machines often have no FUSE
APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 "$tool" --no-appstream "$appdir" "$out/SHLM-Manager-x86_64.AppImage" >"$work/appimagetool.log" 2>&1 || {
    cat -- "$work/appimagetool.log" >&2
    die "appimagetool failed"
}
say "Built $out/SHLM-Manager-x86_64.AppImage ($version)"
