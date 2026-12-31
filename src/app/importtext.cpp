// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "importtext.h"

#include "convert.h"
#include "text.h"

#include <QLocale>
#include <QStringList>
#include <QTime>

using namespace basset;

QVariantMap ImportText::rejected(const QString &fileName, const ImportDraft &draft,
                                 const std::vector<Problem> &problems)
{
    constexpr int MostShown = 50;
    QVariantList others;
    bool values = true;
    const auto shorten = [](const std::string &text) { return toQt(shortened(text, 160)); };
    for (const Problem &problem : problems) {
        values = values && problem.aboutValue;
        if (&problem != &problems.front() && others.size() < MostShown)
            others.append(QVariantMap{{QStringLiteral("title"), toQt(problem.title)},
                                      {QStringLiteral("original"), shorten(problem.original)}});
    }
    const Problem &first = problems.front();
    const QLocale locale;
    const qsizetype more = qsizetype(problems.size()) - 1;
    return {
        {QStringLiteral("title"), tr("%1 was not imported").arg(fileName)},
        {QStringLiteral("count"),
         more == 0 ? tr("One of its %1 records has a problem. Nothing from the file was saved.")
                         .arg(locale.toString(qulonglong(draft.rowCount())))
                   : tr("The app found %1 problems in its %2 records. Nothing from the file was saved.")
                         .arg(locale.toString(qulonglong(problems.size())), locale.toString(qulonglong(draft.rowCount())))},
        {QStringLiteral("first"), toQt(first.title)},
        {QStringLiteral("original"), shorten(first.original)},
        {QStringLiteral("text"), toQt(first.fix) + u' ' + tr("Then import the file again.")},
        {QStringLiteral("others"), others},
        {QStringLiteral("othersTitle"),
         more > MostShown ? tr("See the next %1 of %2 other problems").arg(MostShown).arg(more)
                          : more == 1 ? tr("See the other problem") : tr("See the other %1 problems").arg(more)},
        {QStringLiteral("canAdjust"), values},
    };
}

QVariantMap ImportText::match(const QString &name, const Overlap &overlap, bool isElsewhere)
{
    const QLocale locale;
    const auto number = [&locale](int count) { return locale.toString(count); };
    const auto option = [](Join join, const QString &text) {
        return QVariantMap{{QStringLiteral("join"), int(join)}, {QStringLiteral("text"), text}};
    };
    QString title;
    QStringList text;
    QVariantList options;
    if (overlap.nothingNew()) {
        title = isElsewhere ? tr("Already in My data") : tr("Already in this project");
        text.append(overlap.same == 0 ? tr("This column is blank, and so is %1.").arg(name)
                    : overlap.same == 1 ? tr("Its one record is in %1.").arg(name)
                                        : tr("All %1 records are in %2.").arg(number(overlap.same), name));
        options = {option(Join::KeepOld, isElsewhere ? tr("Use it in this project") : tr("Don't add it again")),
                   option(Join::Separate, tr("Add a second copy"))};
    } else if (!overlap.fits) {
        title = tr("Not added to %1").arg(name);
        text.append(tr("Some of these values don't fit how %1 is read, so this becomes a data set of "
                       "its own.").arg(name));
    } else {
        title = overlap.changed ? tr("Some values differ from %1").arg(name)
                                : tr("Is this more of %1?").arg(name);
        if (overlap.changed) {
            QString when = locale.toString(toQt(overlap.when.day), QStringLiteral("MMM d, yyyy"));
            if (!overlap.when.isWholeDay())
                when = tr("%1 at %2").arg(when, locale.toString(QTime::fromMSecsSinceStartOfDay(overlap.when.milliseconds),
                                                                QLocale::ShortFormat));
            const auto value = [](const std::string &from) { return toQt(shortened(simplified(from), 60)); };
            text.append(tr("On %1, %2 is there and this import has %3.")
                            .arg(when, value(overlap.oldText), value(overlap.newText)));
            text.append(overlap.changed == 1 ? tr("That is the only difference.")
                                             : tr("%1 records differ like this.").arg(number(overlap.changed)));
        }
        if (overlap.added) {
            text.append(overlap.added == 1 ? tr("There is 1 new record.")
                                           : tr("There are %1 new records.").arg(number(overlap.added)));
        }
        if (overlap.same && !overlap.changed)
            text.append(tr("The rest is already there."));
        if (overlap.changed) {
            options = {option(Join::KeepOld, tr("Keep the values that are there")),
                       option(Join::UseNew, tr("Use the new values"))};
            if (overlap.added)
                text.append(tr("They are added too, unless you keep it separate."));
        } else {
            options = {option(Join::KeepOld, tr("Add what is new to %1").arg(name))};
        }
        options.append(option(Join::Separate, tr("Keep it separate")));
    }
    // Every project that uses it gets what is new.
    if (isElsewhere && overlap.fits)
        text.append(tr("%1 is in My data, and this project will use it too.").arg(name));
    return {{QStringLiteral("name"), name},
            {QStringLiteral("title"), title},
            {QStringLiteral("text"), text.join(u' ')},
            {QStringLiteral("options"), options},
            {QStringLiteral("nothingNew"), overlap.nothingNew() && !isElsewhere}};
}
