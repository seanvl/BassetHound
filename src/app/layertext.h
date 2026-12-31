// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "weather.h"

#include <QCoreApplication>
#include <QString>

// What the app says about each layer: its name, its units and where it comes from.
class LayerText
{
    Q_DECLARE_TR_FUNCTIONS(LayerText)

public:
    // How a layer is shown. NASA's units are metric, and some people use others.
    struct Shown
    {
        QString unit;
        double factor = 1;
        double offset = 0;
        int decimals = 0;
    };

    static Shown shownAs(basset::Layer layer);
    static QString name(basset::Layer layer);
    static QString hint(basset::Layer layer);
    // When its figures arrive, for weather.
    static QString delay(basset::Layer layer);
    // A figure with its unit, such as "8.5 h" or "41 \u00b0F".
    static QString figure(basset::Layer layer, double value);
    // Such as "59.9\u00b0 north, 10.8\u00b0 east".
    static QString where(basset::Place place);
};
