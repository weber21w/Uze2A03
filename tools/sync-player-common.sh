#!/bin/sh
set -eu
source_dir=$(CDPATH= cd -- "$(dirname -- "$0")/../player_common" && pwd)
mode=${1:---check}
case "$mode" in --check|--write) shift ;; *) echo "Usage: $0 --check|--write PLAYER_DIR..." >&2; exit 2 ;; esac
if [ "$#" -eq 0 ]; then echo "Specify at least one player repository." >&2; exit 2; fi
for player_dir do
    test -f "$player_dir/default/Makefile"
    if [ "$mode" = --write ]; then mkdir -p "$player_dir/player_common"; fi
    for part in player_common third_party/uzenet; do
        source_root="$source_dir/../$part"
        if [ "$mode" = --write ]; then
            mkdir -p "$player_dir/$part"
            cp -R "$source_root/." "$player_dir/$part/"
        else
            diff -qr "$source_root" "$player_dir/$part"
        fi
    done
done
