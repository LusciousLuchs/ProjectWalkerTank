#!/usr/bin/env bash
# Builds the Windows installer (installer/walker.nsi, NSIS) from a Windows build of the game.
#   tools/make_installer.sh <path to walker.exe> [output folder]
# Needs makensis (apt install nsis). Writes ProjectWalker-Setup.exe (no version in the name: one link always gets the
# newest; the version it installs is in Windows' Apps list).
set -euo pipefail
exe="$1"; out="${2:-.}"
root="$(cd "$(dirname "$0")/.." && pwd)"
full=$("$root/tools/version.sh")
v=${full%%-*}
st="$(mktemp -d)"
trap 'rm -rf "$st"' EXIT
cp "$exe" "$st/walker.exe"
cp "$root/README.md" "$root/CHANGELOG.md" "$root/assets/logo/walker.ico" "$st/"
cp -r "$root/licenses" "$st/licenses"
mkdir -p "$out"
outabs="$(cd "$out" && pwd)/ProjectWalker-Setup.exe"
makensis -V2 -DVERSION="$full" -DVERNUM="$v.0" -DSTAGE="$st" -DOUT="$outabs" "$root/installer/walker.nsi"
echo "$outabs"
