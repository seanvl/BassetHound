// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// A small arrow: to the right for what is closed or opens another screen, and down for what is open.
Text {
    property bool turned: false

    width: 12
    bottomPadding: turned ? 0 : 4
    text: "\u203a"
    color: Theme.muted
    font { pixelSize: 22; weight: Font.DemiBold }
    horizontalAlignment: Text.AlignHCenter
    rotation: turned ? 90 : 0
    Accessible.ignored: true
}
