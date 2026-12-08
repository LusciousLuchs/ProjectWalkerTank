#!/usr/bin/env bash
# Packs the native Linux build into ProjectWalker-Linux.tar.gz (the file installer/install-linux.sh downloads).
#   tools/make_linux_package.sh <path to the Linux walker> [output folder]
# Build it with: cmake -S . -B build-linux -DWALKER_NATIVE_APP=ON -DCMAKE_BUILD_TYPE=Release
set -euo pipefail
exe="$1"; out="${2:-.}"
root="$(cd "$(dirname "$0")/.." && pwd)"
st="$(mktemp -d)"
trap 'rm -rf "$st"' EXIT
d="$st/ProjectWalker"
mkdir -p "$d"
cp "$exe" "$d/walker"
strip "$d/walker" 2>/dev/null || true
chmod +x "$d/walker"
cp "$root/README.md" "$root/CHANGELOG.md" "$root/assets/logo/walker.png" "$d/"
cp "$root/installer/install-linux.sh" "$d/install-linux.sh"
chmod +x "$d/install-linux.sh"
cp -r "$root/licenses" "$d/licenses"
"$root/tools/version.sh" > "$d/VERSION"
mkdir -p "$out"
tar -czf "$out/ProjectWalker-Linux.tar.gz" -C "$st" ProjectWalker
echo "$(cd "$out" && pwd)/ProjectWalker-Linux.tar.gz"
