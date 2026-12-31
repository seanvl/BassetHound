// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "chartlayer.h"
#include "project.h"
#include "series.h"

#include <QCoreApplication>
#include <QVariant>

#include <vector>

// Whether a measure goes with a layer, in words and figures for the screen. The
// calculations are in the engine's link.h.
class AnswerText
{
    Q_DECLARE_TR_FUNCTIONS(AnswerText)

public:
    // `series` holds the days of the measure to compare, and the layer has figures on
    // them.
    static QVariantMap of(const basset::Project &project, const basset::DataSet &set,
                          const ChartLayer &layer, const basset::Series &series,
                           bool asGroups = false);

private:
    // What was compared on the least and the most of a layer.
    static std::vector<QString> groupNames(basset::Layer layer);
    static std::vector<QString> groupNames(const basset::Reading &reading);
    static QString groupsTitle(basset::Layer layer);
};
