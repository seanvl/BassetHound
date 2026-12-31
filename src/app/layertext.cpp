// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "layertext.h"

#include <QLocale>

#include <cmath>

using namespace basset;

LayerText::Shown LayerText::shownAs(Layer layer)
{
    const bool american = QLocale().measurementSystem() == QLocale::ImperialUSSystem;
    switch (layer) {
    case Layer::Daylight:
        break;
    case Layer::Temperature:
        return american ? Shown{QStringLiteral("\u00b0F"), 1.8, 32, 0} : Shown{QStringLiteral("\u00b0C"), 1, 0, 1};
    case Layer::Rain:
        return american ? Shown{tr("in"), 1 / 25.4, 0, 2} : Shown{tr("mm"), 1, 0, 1};
    case Layer::Snow:
        return american ? Shown{tr("in"), 1 / 2.54, 0, 1} : Shown{tr("cm"), 1, 0, 0};
    case Layer::Cloud:
        return {QStringLiteral("%"), 1, 0, 0};
    case Layer::Pressure:
        return american ? Shown{tr("inHg"), 0.2953, 0, 2} : Shown{tr("hPa"), 10, 0, 0};
    }
    return {tr("h"), 1, 0, 1};
}

QString LayerText::name(Layer layer)
{
    switch (layer) {
    case Layer::Daylight:
        break;
    case Layer::Temperature:
        return tr("Temperature");
    case Layer::Rain:
        return tr("Rain");
    case Layer::Snow:
        return tr("Snow");
    case Layer::Cloud:
        return tr("Cloud cover");
    case Layer::Pressure:
        return tr("Air pressure");
    }
    return tr("Daylight");
}

QString LayerText::figure(Layer layer, double value)
{
    const Shown shown = shownAs(layer);
    return QLocale().toString(value, 'f', shown.decimals) + u' ' + shown.unit;
}

QString LayerText::delay(Layer layer)
{
    if (!isWeather(layer))
        return {};
    return layer == Layer::Cloud
        ? tr("NASA's cloud figures start in 1984 and arrive about three months late. The app adds new ones by itself.")
        : tr("NASA's figures start in 1981 and arrive a few days late. The app adds new ones by itself.");
}

QString LayerText::hint(Layer layer)
{
    switch (layer) {
    case Layer::Daylight:
        break;
    case Layer::Temperature:
        return tr("The day's average, from NASA");
    case Layer::Rain:
        return tr("The day's total with melted snow, from NASA");
    case Layer::Snow:
        return tr("How deep it lies on the ground, from NASA");
    case Layer::Cloud:
        return tr("How much of the sky, from NASA, about three months late");
    case Layer::Pressure:
        return tr("The day's average, from NASA");
    }
    return tr("Hours from sunrise to sunset, worked out on this device");
}

QString LayerText::where(Place place)
{
    const QLocale locale;
    return (place.latitude < 0 ? tr("%1\u00b0 south") : tr("%1\u00b0 north"))
               .arg(locale.toString(std::abs(place.latitude), 'f', 1))
        + QStringLiteral(", ")
        + (place.longitude < 0 ? tr("%1\u00b0 west") : tr("%1\u00b0 east"))
              .arg(locale.toString(std::abs(place.longitude), 'f', 1));
}
