// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "memory.h"
#include "project.h"

#include <QCoreApplication>
#include <QVariant>

// What the screen says when the user counts something from memory in one comparison. It
// always says that the answer relies on memory. The figures are from the engine.
class MemoryText
{
    Q_DECLARE_TR_FUNCTIONS(MemoryText)

public:
    static QString quoted(const basset::Memory &memory);
    // The same names as in AnswerText::of().
    static QVariantMap of(const basset::DataSet &measure, const basset::Reading &reading, const basset::Memory &memory,
                          const basset::MemoryMatch &match, const QString &about);
    static QString leftOut(int days, const QString &about); // empty for 0 days
};
