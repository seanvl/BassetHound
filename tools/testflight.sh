#!/bin/bash
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

# Signs what "make ios-archive" made. "export" leaves the result in build/ios/signed, and
# "upload" sends it to App Store Connect. Apple makes and keeps the certificate.
set -euo pipefail

way=${1:?export or upload}
for name in APPLE_KEY APPLE_KEY_ID APPLE_ISSUER_ID APPLE_TEAM_ID; do
    [ -n "${!name:-}" ] || { echo "The secret $name is missing. See BUILDING.md."; exit 1; }
done

private=$(mktemp -d)
trap 'rm -rf "$private"' EXIT
(umask 077; printf '%s\n' "$APPLE_KEY" > "$private/key.p8")

cat > "$private/options.plist" <<END
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>method</key>
    <string>app-store-connect</string>
    <key>destination</key>
    <string>$way</string>
    <key>signingStyle</key>
    <string>automatic</string>
    <key>teamID</key>
    <string>$APPLE_TEAM_ID</string>
    <key>manageAppVersionAndBuildNumber</key>
    <false/>
</dict>
</plist>
END

xcodebuild -exportArchive -archivePath build/ios/bassethound.xcarchive -exportPath build/ios/signed \
    -exportOptionsPlist "$private/options.plist" -allowProvisioningUpdates \
    -authenticationKeyPath "$private/key.p8" -authenticationKeyID "$APPLE_KEY_ID" \
    -authenticationKeyIssuerID "$APPLE_ISSUER_ID"
