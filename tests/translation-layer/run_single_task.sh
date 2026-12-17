#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
src=src/java-framework
find "$src/stubs" "$src/src" "$src/gen-src" -name '*.java' > "$out/sources"
javac --release 8 -encoding UTF-8 -d "$out/framework" @"$out/sources"
javac --release 8 -cp "$out/framework" -d "$out/test" tests/translation-layer/SingleTaskTest.java tests/translation-layer/AssetPathTest.java tests/translation-layer/fixtures/single-task/Native.java
java -ea -cp "$out/test:$out/framework" android.content.res.AssetPathTest
for state in stopped paused; do
    java -ea -cp "$out/test:$out/framework" husk.SingleTaskTest "$state"
done
