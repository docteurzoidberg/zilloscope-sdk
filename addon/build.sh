#!/usr/bin/env bash
# Builds the relay and the cast service as static binaries (musl, x86_64) into zilloscope_cast/bin/, the files the
# add-on's image copies. Tests and clippy first, unless --quick. --bump raises the patch version in config.yaml
# first, so that Home Assistant offers the update (it only reinstalls an add-on whose version changed).
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)  # the Cargo workspace (relay, cast)
addon="$here/zilloscope_cast"
target=x86_64-unknown-linux-musl
quick=
bump=
for arg in "$@"; do
    case $arg in
        --quick) quick=--quick ;;
        --bump) bump=yes ;;
        *) echo "usage: build.sh [--quick] [--bump]" >&2; exit 2 ;;
    esac
done

cd "$here"
if [ "$quick" != --quick ]; then
    for crate in zilloscope-relay zilloscope-cast; do
        if ! out=$(cargo test --quiet -p "$crate" 2>&1); then
            echo "$out" | tail -40 >&2
            echo "$crate: tests fail" >&2
            exit 1
        fi
        echo "$crate: $(echo "$out" | grep -E '^test result' | head -1)"
    done
    cargo clippy --quiet --all-targets -- -D warnings || { echo "clippy warnings" >&2; exit 1; }
fi
cargo build --quiet --release --locked --target "$target"

if [ -n "$bump" ]; then
    old=$(sed -n 's/^version: "\(.*\)"/\1/p' "$addon/config.yaml")
    new=$(echo "$old" | awk -F. -v OFS=. '{ $NF = $NF + 1; print }')
    sed -i "s/^version: \"$old\"/version: \"$new\"/" "$addon/config.yaml"
    echo "version $old -> $new"
fi

mkdir -p "$addon/bin"
cp "$here/target/$target/release/zilloscope-relay" "$here/target/$target/release/zilloscope-cast" "$addon/bin/"
version=$(sed -n 's/^version: "\(.*\)"/\1/p' "$addon/config.yaml")
echo "add-on $version:"
ls -l "$addon/bin" | awk 'NR > 1 { printf "  %s  %s bytes\n", $9, $5 }'
