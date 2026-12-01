#!/usr/bin/env bash
# Builds the Mac App Store package (sandboxed Standalone app with the AUv3 inside), signs it,
# and optionally validates or uploads it to App Store Connect.
#
#   packaging/appstore/make_appstore.sh <build number> <output dir> [build|validate|upload]
#
# Required environment:
#   SP_MAS_APP_IDENTITY        "Apple Distribution: Name (TEAMID)"
#   SP_MAS_INSTALLER_IDENTITY  "3rd Party Mac Developer Installer: Name (TEAMID)"
#   SP_MAS_PROFILE_APP         .provisionprofile for com.toranux.superpattern
#   SP_MAS_PROFILE_AUV3        .provisionprofile for com.toranux.superpattern.superpatternAUv3
#   SP_TEAM_ID                 e.g. 5XL8C69MUH
# Optional:
#   SP_KEYCHAIN                keychain holding the identities
#   JUCE_PATH                  local JUCE checkout (otherwise CMake downloads it)
#   SP_ASC_KEY, SP_ASC_KEY_ID, SP_ASC_ISSUER   App Store Connect API key (.p8 path, Key ID, Issuer ID),
#                                              needed for validate / upload
set -euo pipefail

if [[ $# -lt 2 ]]; then
    sed -n '2,7p' "$0"
    exit 1
fi

BUILD_NUMBER=$1
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
ACTION=${3:-build}
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
BUILD_DIR="$ROOT/build-appstore"

: "${SP_MAS_APP_IDENTITY:?}" "${SP_MAS_INSTALLER_IDENTITY:?}" "${SP_MAS_PROFILE_APP:?}" "${SP_MAS_PROFILE_AUV3:?}" "${SP_TEAM_ID:?}"

APP_ID=com.toranux.superpattern
AUV3_ID=com.toranux.superpattern.superpatternAUv3

KC_ARGS=()
[[ -n "${SP_KEYCHAIN:-}" ]] && KC_ARGS=(--keychain "$SP_KEYCHAIN")
JUCE_ARGS=()
[[ -n "${JUCE_PATH:-}" ]] && JUCE_ARGS=(-DJUCE_PATH="$JUCE_PATH")

# ---- Build (unsigned; signed below with the App Store identities) ---------------------
cmake -G Xcode -B "$BUILD_DIR" -DSP_APP_STORE=ON -DSP_BUILD_NUMBER="$BUILD_NUMBER" -DSP_COPY_PLUGINS=OFF \
      -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 \
      ${JUCE_ARGS[@]+"${JUCE_ARGS[@]}"} >/dev/null
cmake --build "$BUILD_DIR" --config Release --target SuperPattern_Standalone -- -quiet CODE_SIGNING_ALLOWED=NO

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
APP="$WORK/SuperPattern.app"
ditto "$BUILD_DIR/SuperPattern_artefacts/Release/Standalone/SuperPattern.app" "$APP"
APPEX="$APP/Contents/PlugIns/SuperPattern.appex"
[[ -d "$APPEX" ]] || { echo "error: AUv3 extension missing from the app" >&2; exit 1; }

check_id()
{
    local id
    id=$(/usr/libexec/PlistBuddy -c "Print :CFBundleIdentifier" "$1/Contents/Info.plist")
    [[ "$id" == "$2" ]] || { echo "error: $1 has bundle ID $id, expected $2" >&2; exit 1; }
}
check_id "$APP" "$APP_ID"
check_id "$APPEX" "$AUV3_ID"

# ---- Sign: extension first, then the app ----------------------------------------------
sign()
{
    local bundle=$1 id=$2 profile=$3 ent="$WORK/$2.entitlements"
    sed -e "s/@TEAM@/$SP_TEAM_ID/g" -e "s/@BUNDLE_ID@/$id/g" "$HERE/entitlements.plist" > "$ent"
    cp "$profile" "$bundle/Contents/embedded.provisionprofile"
    codesign --force --timestamp --options runtime --entitlements "$ent" \
             ${KC_ARGS[@]+"${KC_ARGS[@]}"} --sign "$SP_MAS_APP_IDENTITY" "$bundle"
}
sign "$APPEX" "$AUV3_ID" "$SP_MAS_PROFILE_AUV3"
sign "$APP"   "$APP_ID"  "$SP_MAS_PROFILE_APP"
codesign --verify --deep --strict "$APP"
codesign -d --entitlements - "$APP" 2>/dev/null | grep -q app-sandbox || { echo "error: app is not sandboxed" >&2; exit 1; }

# ---- Installer package ----------------------------------------------------------------
VERSION=$(/usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$APP/Contents/Info.plist")
PKG="$OUT/SuperPattern-$VERSION-$BUILD_NUMBER-AppStore.pkg"
productbuild --component "$APP" /Applications --sign "$SP_MAS_INSTALLER_IDENTITY" \
             ${KC_ARGS[@]+"${KC_ARGS[@]}"} "$PKG"
echo "Created $PKG (version $VERSION, build $BUILD_NUMBER)"

# ---- Validate / upload ----------------------------------------------------------------
if [[ "$ACTION" == "validate" || "$ACTION" == "upload" ]]; then
    : "${SP_ASC_KEY:?}" "${SP_ASC_KEY_ID:?}" "${SP_ASC_ISSUER:?}"
    export API_PRIVATE_KEYS_DIR="$WORK/keys"
    mkdir -p "$API_PRIVATE_KEYS_DIR"
    cp "$SP_ASC_KEY" "$API_PRIVATE_KEYS_DIR/AuthKey_$SP_ASC_KEY_ID.p8"
    [[ "$ACTION" == "validate" ]] && FLAG=--validate-app || FLAG=--upload-app
    xcrun altool "$FLAG" -f "$PKG" -t macos --apiKey "$SP_ASC_KEY_ID" --apiIssuer "$SP_ASC_ISSUER" --output-format normal
fi
