#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
target=mac-clone
case ${1:-} in
    mac|macos) target=macos; shift ;;
    mac-clone) shift ;;
esac

exe="$root/build/$target/mightyno9"
if [[ ! -x $exe ]]; then
    printf 'run.sh: build the game first with ./build.sh dev %s\n' "$target" >&2
    exit 1
fi
exec "$exe" "$@"
