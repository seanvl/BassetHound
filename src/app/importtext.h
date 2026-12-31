// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "overlap.h"

#include <QCoreApplication>
#include <QVariant>

// What the app says about a file that is being imported.
class ImportText
{
    Q_DECLARE_TR_FUNCTIONS(ImportText)

public:
    // Why nothing was imported: the first problem in full, and the others in short.
    // There has to be at least one.
    static QVariantMap rejected(const QString &fileName, const basset::ImportDraft &draft,
                                const std::vector<basset::Problem> &problems);
    // How a column of the file compares with the data set called `name`, and what
    // the user can do about it.
    static QVariantMap match(const QString &name, const basset::Overlap &overlap, bool isElsewhere);
};
