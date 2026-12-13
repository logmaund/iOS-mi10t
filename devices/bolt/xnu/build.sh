#!/bin/bash
# Local, unprivileged build for macOS with the standalone 26.5 Command Line Tools.
# No USB access. Keep intermediates outside the synced checkout.
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
lab=${1:-"$HOME/.local/share/bolt-xnu"}
mkdir -p "$lab/bin"
cd "$lab"
lab=$PWD
pin=f6255b626910bede2f147b91f763af359119fd9f
export PATH="/opt/homebrew/bin:/Library/Frameworks/Python.framework/Versions/3.14/bin:/usr/bin:/bin:/usr/sbin:/sbin"
command -v gawk >/dev/null
python3 -c 'import sys; assert sys.version_info >= (3,12)'
if [[ ! -d hakios ]]; then
    git init -q hakios
    git -C hakios fetch --depth 1 https://github.com/oosexgang/hakios-xnu-kernel.git "$pin"
    git -C hakios checkout --detach FETCH_HEAD
fi
[[ $(git -C hakios rev-parse HEAD) == "$pin" ]]
export DARWIN_SDK=$(/usr/bin/xcrun --sdk macosx --show-sdk-path)
[[ -d "$DARWIN_SDK/System/Library/Frameworks/Kernel.framework/Headers/DriverKit" ]]
[[ $(/usr/bin/xcrun --sdk macosx --show-sdk-version) == 26.5 ]]
mkdir -p xnu-12377-hakios-deps
ln -sfn "$DARWIN_SDK" xnu-12377-hakios-deps/MacOSX26.5.sdk
for f in /opt/homebrew/opt/{llvm@22,lld@22}/bin/*; do ln -sfn "$f" bin/; done
export HAKIOS_DEVICES="$src/boards" KCONFIG_FRAGMENTS=qemu JOBS=9 TOOLCHAIN=apple
export XNU_CLANG_DIR=/Library/Developer/CommandLineTools/usr/bin
cd hakios
# The Mac stage uses installed host tools, so omit the Linux autotools check.
sed -e 's|--sdk iphoneos|--sdk macosx|g' \
    -e 's|path=$(/usr/bin/xcrun --sdk macosx --find "$tool")|path=$(PATH=/Library/Developer/CommandLineTools/usr/libexec:$PATH /usr/bin/xcrun --sdk macosx --find "$tool")|g' \
    -e 's| perl autoreconf automake| perl|' kernel/deps/stage1.sh >kernel/deps/stage1-clt.sh
SDKROOT="$DARWIN_SDK" PATH="$XNU_CLANG_DIR:$PATH" bash kernel/deps/stage1-clt.sh "$lab/darwin-renoir/xnu-deps"
sed 's|xcrun --sdk iphoneos|xcrun --sdk macosx|g' kernel/build.sh >kernel/build-clt.sh
bash kernel/build-clt.sh
cp -L "$lab/xnu-12377-hakios/BUILD/obj/mach.development.bcm2837" "$lab/bolt.macho"
export PATH="$lab/bin:$PATH" XNU_CLANG_DIR="$lab/bin"
tools/qemu-root.sh "$lab/root.img"
arch/arm64/boot/build.sh
python3 "$src/package.py" "$lab"
python3 "$src/test_media.py" "$lab"
