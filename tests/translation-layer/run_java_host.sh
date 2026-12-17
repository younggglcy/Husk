#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for name in jni_oom readdir maps bitmap_array scene; do
    clang -O1 -g -Wl,-dead_strip -ffunction-sections -fdata-sections \
        -Isrc/translation-layer-next -Isrc/translation-layer -Isrc \
        "tests/translation-layer/${name}_test.c" src/translation-layer/husk-tl-zip.c -lz -o "$out/$name"
    "$out/$name" "$@"
    echo "$name passed"
done
if [ "$(uname -m)" = arm64 ]; then
    clang -O1 -g -Isrc/translation-layer-next -Isrc/translation-layer -Isrc \
        tests/translation-layer/guest_exec_test.c src/translation-layer-next/husk-tl-xmem.c \
        src/translation-layer-next/husk-tl-codewrite.c -o "$out/guest_exec"
    "$out/guest_exec"
    echo "guest_exec passed"
fi
if [ "$#" -gt 0 ]; then
    clang -O1 -g -fsanitize=address,undefined -Isrc/translation-layer \
        tests/translation-layer/zip_read_test.c src/translation-layer/husk-tl-zip.c \
        -lz -o "$out/zip_read"
    for archive in "$@"; do "$out/zip_read" "$archive"; done
fi
