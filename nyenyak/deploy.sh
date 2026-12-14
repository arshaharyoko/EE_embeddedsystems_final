#!/usr/bin/env bash
# Builds the web app and puts it, gzipped, into the rack node's filesystem folder.
set -euo pipefail

cd "$(dirname "$0")"
DATA=../rack_node/data
LIMIT=$((8 * 1024 * 1024))

if [ ! -f ../rack_node/platformio.ini ]; then
  echo "error: ../rack_node not found next to this folder" >&2
  exit 1
fi

# dx keeps old hashed files next to new ones; start clean so only this build is shipped
rm -rf target/dx/web/release/web
OUTPUT=$(dx bundle --web --release -p web 2>&1 | tee /dev/stderr)
PUBLIC=$(printf '%s\n' "$OUTPUT" | sed 's/\x1b\[[0-9;]*m//g' | grep -E '/public/?$' | tail -n 1)
if [ ! -f "$PUBLIC/index.html" ]; then
  echo "error: could not find the bundle's public/ folder in the dx output" >&2
  exit 1
fi

rm -rf "$DATA"
mkdir -p "$DATA"
cp -r "$PUBLIC"/. "$DATA"/
find "$DATA" -type f -exec gzip -9 -n {} +

echo
(cd "$DATA" && find . -type f -printf '%10s  %P\n' | sort -k2)
TOTAL=$(find "$DATA" -type f -printf '%s\n' | awk '{ sum += $1 } END { print sum }')
echo "total: $TOTAL bytes gzipped in $(realpath "$DATA")"
if [ "$TOTAL" -gt "$LIMIT" ]; then
  echo "error: more than 8 MB, it will not fit the rack's filesystem" >&2
  exit 1
fi

echo
echo "next: cd ../rack_node && pio run -t uploadfs"
