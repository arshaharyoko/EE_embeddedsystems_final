#!/usr/bin/env bash
# Build packages/mobile for a physical iPhone from Linux and package it as an .ipa.
#
#   scripts/ios/build.sh            # debug build
#   scripts/ios/build.sh --release  # release build
#   scripts/ios/build.sh --install  # build, then `xtool install` to the USB iPhone
#
# Env overrides: IPHONEOS_DEPLOYMENT_TARGET (default 16.0), IOS_PACKAGE (default mobile).
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
here="$root/scripts/ios"
package=${IOS_PACKAGE:-mobile}
profile=debug
install=0
dx_args=()

for arg in "$@"; do
    case "$arg" in
        --release) profile=release; dx_args+=(--release) ;;
        --install) install=1 ;;
        *) echo "unknown argument: $arg" >&2; exit 2 ;;
    esac
done

# 1. Toolchain environment for aarch64-apple-ios.
SDKROOT=$("$here/sdk-path.sh")
export SDKROOT
export IPHONEOS_DEPLOYMENT_TARGET=${IPHONEOS_DEPLOYMENT_TARGET:-16.0}
# Same as .cargo/config.toml, but absolute, so dx's config reader can't misresolve it.
export CARGO_TARGET_AARCH64_APPLE_IOS_LINKER="$here/linker.sh"
# The cc crate (objc2-exception-helper compiles an Objective-C file) needs a
# target C compiler and archiver; SDKROOT stops it from calling xcrun.
export CC_aarch64_apple_ios=clang
export AR_aarch64_apple_ios=llvm-ar
export CFLAGS_aarch64_apple_ios="-isysroot $SDKROOT"
# dx shells out to `codesign`; give it the Linux stand-in.
export PATH="$here/shims:$PATH"

echo "SDKROOT=$SDKROOT"
echo "IPHONEOS_DEPLOYMENT_TARGET=$IPHONEOS_DEPLOYMENT_TARGET"

# 2. Build the .app with dx. --target selects the device triple; do NOT pass
#    --device (that turns on dx's own macOS-only codesigning).
cd "$root"
dx build --package "$package" --ios --target aarch64-apple-ios "${dx_args[@]}"

app_dir="$root/target/dx/$package/$profile/ios"
app=$(ls -d "$app_dir"/*.app | head -n 1)
echo "app: $app"

# 3. Package as .ipa: Payload/<Name>.app, zipped. -y keeps symlinks as symlinks.
out="$root/target/ios"
mkdir -p "$out"
name=$(basename "$app" .app)
ipa="$out/$name.ipa"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir "$stage/Payload"
cp -a "$app" "$stage/Payload/"
rm -f "$ipa"
(cd "$stage" && zip -qry "$ipa" Payload)
echo "ipa: $ipa"

# 4. Sign + provision + install with xtool.
if [ "$install" = 1 ]; then
    xtool install "$ipa"
fi
