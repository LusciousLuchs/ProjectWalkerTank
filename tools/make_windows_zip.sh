#!/usr/bin/env bash
# Packs a Windows build into ProjectWalker-<version>.zip (one folder inside: the game's updater downloads this).
#   tools/make_windows_zip.sh <path to walker.exe> [output folder]
set -euo pipefail
exe="$1"; out="${2:-.}"
root="$(cd "$(dirname "$0")/.." && pwd)"
full=$("$root/tools/version.sh")
st="$(mktemp -d)"
trap 'rm -rf "$st"' EXIT
d="$st/ProjectWalker-$full"
mkdir -p "$d"
cp "$exe" "$d/walker.exe"
cp "$root/README.md" "$root/CHANGELOG.md" "$root/assets/logo/walker.ico" "$d/"
cp -r "$root/licenses" "$d/licenses"
mkdir -p "$out"
outabs="$(cd "$out" && pwd)/ProjectWalker-$full.zip"
rm -f "$outabs"
(cd "$st" && zip -qr "$outabs" "ProjectWalker-$full")
echo "$outabs"
