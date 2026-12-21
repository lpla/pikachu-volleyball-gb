#!/bin/sh
# Use a clean, pinned snapshot. No fetch, checkout or changes to the caller's repository.
set -eu
source_tree=${1:-"$HOME/SameBoy"}
revision=ea667ad79aa28409f034b1fd6da7304e1844750d
dest=build/emulator
if [ -e "$dest" ]; then
    echo "$dest already exists. Reuse it as SAMEBOY=build/emulator or run make clean before rebuilding." >&2
    exit 1
fi
mkdir -p build
git -C "$source_tree" archive -o "$PWD/build/emulator.tar" "$revision"
mkdir -p "$dest"
tar -xf build/emulator.tar -C "$dest"
rm build/emulator.tar
if [ "$(uname -s)" = Darwin ]; then
    PATH="/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin:/opt/homebrew/bin:$PATH"
    export PATH
fi
make -C "$dest" -j4 CONF=release lib bootroms
