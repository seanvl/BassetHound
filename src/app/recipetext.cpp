// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipetext.h"

#include "convert.h"
#include "recipe.h"

#include <QCoreApplication>

#include <map>

using namespace basset;

static QString tr(const char *text)
{
    return QCoreApplication::translate("RecipeText", text);
}

QString settingName(const std::string &setting)
{
    static const std::map<std::string, const char *> Names{
        {"name", QT_TRANSLATE_NOOP("RecipeText", "name")},
        {"pickedAtFirst", QT_TRANSLATE_NOOP("RecipeText", "picked at first")},
        {"bringIn.kinds", QT_TRANSLATE_NOOP("RecipeText", "entries that count")},
        {"bringIn.statuses", QT_TRANSLATE_NOOP("RecipeText", "doses that count")},
        {"bringIn.whenChanged", QT_TRANSLATE_NOOP("RecipeText", "when the source has another figure")},
        {"bringIn.sameEntryWithin", QT_TRANSLATE_NOOP("RecipeText", "may be the same entry within")},
        {"workOut.severalInOneDay", QT_TRANSLATE_NOOP("RecipeText", "several in one day")},
        {"workOut.leaveOut", QT_TRANSLATE_NOOP("RecipeText", "left out")},
        {"workOut.dayStartsAt", QT_TRANSLATE_NOOP("RecipeText", "a day starts at")},
        {"workOut.countsFor", QT_TRANSLATE_NOOP("RecipeText", "counts for")},
        {"workOut.overlaps", QT_TRANSLATE_NOOP("RecipeText", "overlaps")},
        {"workOut.unit", QT_TRANSLATE_NOOP("RecipeText", "unit")},
        {"workOut.decimals", QT_TRANSLATE_NOOP("RecipeText", "decimals")},
        {"workOut.today", QT_TRANSLATE_NOOP("RecipeText", "today")},
        {"workOut.joinStrengths", QT_TRANSLATE_NOOP("RecipeText", "one item for all strengths")},
        {"workOut.strengthUnits", QT_TRANSLATE_NOOP("RecipeText", "units of a strength")},
        {"workOut.liquids.usedUpAtOnce", QT_TRANSLATE_NOOP("RecipeText", "words for what is used up at once")},
        {"workOut.liquids.poured", QT_TRANSLATE_NOOP("RecipeText", "words for what is poured")},
        {"workOut.timeBetweenDoses", QT_TRANSLATE_NOOP("RecipeText", "days between doses")},
        {"workOut.mayBeLateBy", QT_TRANSLATE_NOOP("RecipeText", "days a dose may be late")},
        {"workOut.weeklyLastsThroughOneMissed", QT_TRANSLATE_NOOP("RecipeText", "a weekly dose counts through one missed dose")},
        {"workOut.longBreakAfter.timesBetweenDoses", QT_TRANSLATE_NOOP("RecipeText", "missed doses that make a long break")},
        {"workOut.longBreakAfter.atLeastDays", QT_TRANSLATE_NOOP("RecipeText", "days that make a long break")},
        {"workOut.daysWithoutRecord", QT_TRANSLATE_NOOP("RecipeText", "days without a record")},
        {"show.as", QT_TRANSLATE_NOOP("RecipeText", "shown as")},
        {"show.shade", QT_TRANSLATE_NOOP("RecipeText", "the chart shows")},
        {"show.yes.name", QT_TRANSLATE_NOOP("RecipeText", "name for yes")},
        {"show.no.name", QT_TRANSLATE_NOOP("RecipeText", "name for no")},
        {"show.yes.when", QT_TRANSLATE_NOOP("RecipeText", "yes is")},
        {"show.yes.level", QT_TRANSLATE_NOOP("RecipeText", "yes is above")},
        {"show.yes.value", QT_TRANSLATE_NOOP("RecipeText", "yes starts at")},
        {"show.groupsToStartWith", QT_TRANSLATE_NOOP("RecipeText", "groups")},
        {"chart.openOn", QT_TRANSLATE_NOOP("RecipeText", "the chart opens on")},
    };
    const auto it = Names.find(setting);
    return it == Names.end() ? toQt(setting) : tr(it->second);
}

QString changeText(const RecipeChange &change)
{
    const QString item = toQt(change.item);
    if (change.setting.empty()) {
        return change.after.empty() ? tr("%1 is not in this recipe. The built-in rules count for it.").arg(item)
                                    : tr("This recipe has rules for %1.").arg(item);
    }
    const QString setting = settingName(change.setting);
    const QString what = item.isEmpty() ? setting : tr("%1, %2").arg(item, setting);
    const auto orNothing = [](const std::string &value) { return value.empty() ? tr("nothing") : toQt(value); };
    return tr("%1: %2 instead of %3").arg(what, orNothing(change.after), orNothing(change.before));
}

QStringList daysThatChange(const Project &before, const Project &after, const std::string &source)
{
    const auto days = [](const DataSet &set) {
        std::map<Day, std::string> days;
        for (const Record &record : set.shown()) {
            // 7 is the same as 7.0.
            const auto number = set.reading.kind == Kind::Number ? set.reading.number(record.text) : std::nullopt;
            days[record.when.day] += (number ? Json(*number).write() : record.text) + "\n";
        }
        return days;
    };
    QStringList lines;
    for (const DataSet &set : after.dataSets) {
        const DataSet *old = before.find(set.id);
        if (set.source != source || !old)
            continue;
        const auto now = days(*old);
        const auto then = days(set);
        int changed = 0;
        for (const auto &[day, text] : now) {
            const auto it = then.find(day);
            changed += it == then.end() || it->second != text;
        }
        int added = 0;
        for (const auto &[day, text] : then)
            added += !now.count(day);
        if (changed + added > 0)
            lines.append(tr("%1: %2 of %3 days change")
                             .arg(toQt(set.reading.name), QString::number(changed + added),
                                  QString::number(now.size() + size_t(added))));
    }
    return lines;
}

QStringList mistakesIn(const QByteArray &text)
{
    std::vector<RecipeMistake> mistakes;
    Recipe::read({text.constData(), size_t(text.size())}, mistakes);
    QStringList lines;
    for (const RecipeMistake &mistake : mistakes) {
        const QString what = toQt(mistake.title) + u' ' + toQt(mistake.fix);
        lines.append(mistake.line > 0 ? tr("Line %1: %2").arg(QString::number(mistake.line), what) : what);
    }
    return lines;
}
