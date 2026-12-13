#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [ ! -f build/vendor/lvgl-8.3.1/lvgl.h ]; then
  mkdir -p build/vendor
  cache=$(mktemp -d ./build/lvgl.XXXXXX)
  trap 'rm -rf "$cache"' EXIT
  if [ -f vendor/lvgl-8.3.1.tgz ]; then
    (cd vendor && shasum -a 256 -c SHA256SUMS)
    tar -xzf vendor/lvgl-8.3.1.tgz -C "$cache"
  else
    curl -fL --retry 2 'https://codeload.github.com/lvgl/lvgl/tar.gz/refs/tags/v8.3.1' -o "$cache/source.tgz"
    echo "a02f9c82d10be4c2606f049b54ddb90feef827357ac981dd7300f562b4298151  $cache/source.tgz" | shasum -a 256 -c -
    tar -xzf "$cache/source.tgz" -C "$cache" lvgl-8.3.1/src lvgl-8.3.1/lvgl.h lvgl-8.3.1/LICENCE.txt
  fi
  mv "$cache/lvgl-8.3.1" build/vendor/
fi
make -s -j6 -f sim/Makefile
exec ./build/catmate "$@"
