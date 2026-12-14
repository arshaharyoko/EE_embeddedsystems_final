#!/bin/sh
# Print the path of the iPhoneOS SDK that `xtool setup` / `xtool sdk install`
# extracted from Xcode.xip. Honors $SDKROOT if it is already set.
#
# xtool installs its Darwin SDK at:
#   $XDG_CONFIG_HOME/swiftpm/swift-sdks/darwin.artifactbundle   (if XDG_CONFIG_HOME is set)
#   ~/.swiftpm/swift-sdks/darwin.artifactbundle                 (otherwise)
set -eu

if [ -n "${SDKROOT:-}" ] && [ -d "$SDKROOT" ]; then
    printf '%s\n' "$SDKROOT"
    exit 0
fi

if [ -n "${XDG_CONFIG_HOME:-}" ]; then
    bundle="$XDG_CONFIG_HOME/swiftpm/swift-sdks/darwin.artifactbundle"
else
    bundle="$HOME/.swiftpm/swift-sdks/darwin.artifactbundle"
fi

sdks="$bundle/Developer/Platforms/iPhoneOS.platform/Developer/SDKs"
# Same pattern xtool uses: the versioned iPhoneOS<major>.<minor>.sdk directory.
sdk=$(ls -d "$sdks"/iPhoneOS[0-9]*.[0-9]*.sdk 2>/dev/null | sort -V | tail -n 1 || true)

if [ -z "$sdk" ]; then
    echo "error: no iPhoneOS SDK found under $sdks" >&2
    echo "       run 'xtool setup' (or 'xtool sdk install <Xcode.xip>') first" >&2
    exit 1
fi

printf '%s\n' "$sdk"
