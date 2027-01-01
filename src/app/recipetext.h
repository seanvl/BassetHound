// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"
#include "recipefile.h"

#include <QStringList>

// What the app says about recipes.

// One rule that is not the same, such as "Sleep, a day starts at: 20:00 instead of 18:00".
QString changeText(const basset::RecipeChange &change);
// A setting in words, such as "a day starts at".
QString settingName(const std::string &setting);
// What the other days of a project would be, such as "Sleep: 12 of 90 days change". One line
// for each data set from that source where anything changes.
QStringList daysThatChange(const basset::Project &before, const basset::Project &after, const std::string &source);
// Each mistake in the file, with its line and how to fix it. Empty if it can be used.
QStringList mistakesIn(const QByteArray &text);
