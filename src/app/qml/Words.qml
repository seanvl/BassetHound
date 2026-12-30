// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Text that wraps to the width it is given.
Text {
    property bool quiet: false

    width: parent ? parent.width : implicitWidth
    color: quiet ? Theme.muted : Theme.ink
    font.pixelSize: 16
    lineHeight: 1.2
    wrapMode: Text.Wrap
    textFormat: Text.PlainText
}
