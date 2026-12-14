#!/bin/sh
# Linker driver for aarch64-apple-ios on a Linux host.
#
# rustc calls this like `cc`: it passes `-target arm64-apple-ios<min>` and
# exports SDKROOT, but not -isysroot. Host clang + ld64.lld handle the actual
# Mach-O link against the SDK that xtool extracted from Xcode.xip.
set -eu

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SDKROOT=$("$here/sdk-path.sh")
export SDKROOT

# Clang's iOS builtins ship in Xcode's toolchain, which xtool keeps. Link them if
# present; a static archive only pulls in members that are actually referenced
# (e.g. ___isPlatformVersionAtLeast).
dev_dir=${SDKROOT%/Platforms/*}
rt=$(ls "$dev_dir"/Toolchains/XcodeDefault.xctoolchain/usr/lib/clang/*/lib/darwin/libclang_rt.ios.a 2>/dev/null | tail -n 1 || true)

if [ -n "$rt" ]; then
    exec "${IOS_CLANG:-clang}" -fuse-ld=lld -isysroot "$SDKROOT" "$@" "$rt"
else
    exec "${IOS_CLANG:-clang}" -fuse-ld=lld -isysroot "$SDKROOT" "$@"
fi
