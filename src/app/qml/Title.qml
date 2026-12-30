// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick

Words {
    font { pixelSize: 36; weight: Font.ExtraBold }
    lineHeight: 1
    Accessible.role: Accessible.Heading
    Accessible.name: text
}
