#!/usr/bin/env bash
# Prints the game's version as the release names it (0.1.0-alpha), read from CMakeLists.txt.
root="$(cd "$(dirname "$0")/.." && pwd)"
v=$(sed -n 's/^project(ProjectWalker VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
stage=$(sed -n 's/^set(WALKER_STAGE "\([a-z]*\)".*/\1/p' "$root/CMakeLists.txt")
echo "$v${stage:+-$stage}"
