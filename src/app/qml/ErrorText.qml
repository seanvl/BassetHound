// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Words {
    visible: text !== ""
    color: Theme.error
    font { pixelSize: 15; weight: Font.DemiBold }
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text
}
