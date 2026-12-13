#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p out/bridge
swiftc -O bridge/Link.swift -o out/bridge/RazerLink -Xlinker -sectcreate -Xlinker __TEXT -Xlinker __info_plist -Xlinker bridge/Info.plist
codesign --force --sign - --identifier local.apollo.RazerLink out/bridge/RazerLink
clang++ -std=c++17 bridge/check.cpp -o out/bridge/check
out/bridge/RazerLink selftest | out/bridge/check
