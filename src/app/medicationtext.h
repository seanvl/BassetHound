// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "chartlayer.h"
#include "series.h"

#include <QCoreApplication>
#include <QVariant>

// How a measure was when a medication was taken or not, at each dose, around skipped doses, and in the days after
// a dose, in words and figures for the screen. It never says that a medication helps, or what
// to do.
class MedicationText
{
    Q_DECLARE_TR_FUNCTIONS(MedicationText)

public:
    // The same as AnswerText::of(), with `medication` for what only a medication has:
    // several, byDose, taken, skipped, unmarked, unmarkedAs and sections.
    static QVariantMap of(const basset::Project &project, const basset::DataSet &set,
                          const ChartLayer &layer, const basset::Series &series);
};
