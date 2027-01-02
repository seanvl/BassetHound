// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "measurechart.h"

#include "convert.h"
#include "groups.h"
#include "weather.h"
#include "yesno.h"
#include "yesnotext.h"

#include <QKeyEvent>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace {
using namespace basset;

constexpr int TrendReach = 3; // three days either side makes a 7-day average
constexpr double DatesHeight = 28;
constexpr double StripHeight = 70; // for a layer, with the space above it
constexpr int Levels = 7;
constexpr double SqueezedHeight = 18; // still room for the name of the level
constexpr int ShortRange = 45; // up to this many days, the line joins the dots

QFont labelFont(bool strong = false)
{
    QFont font;
    font.setPixelSize(13);
    if (strong)
        font.setWeight(QFont::DemiBold);
    return font;
}

QString shortDate(QDate date, bool withYear)
{
    return QLocale().toString(date, withYear ? QStringLiteral("MMM d, yyyy") : QStringLiteral("MMM d"));
}

// The next round number: 1, 2 or 5, times a power of ten.
double roundStep(double rough)
{
    const double power = std::pow(10, std::floor(std::log10(rough)));
    const double part = rough / power;
    return power * (part <= 1 ? 1 : part <= 2 ? 2 : part <= 5 ? 5 : 10);
}

// The decimals needed to tell apart values that are `step` apart.
int decimalsFor(double step)
{
    return std::clamp(int(-std::floor(std::log10(step) + 1e-9)), 0, 8);
}

// The end of a strip's scale, with just enough decimals and the layer's unit.
QString endText(const ChartLayer &layer, double value, double range)
{
    if (layer.form == ChartLayer::Form::Words || layer.form == ChartLayer::Form::Doses)
        return {};
    if (layer.form == ChartLayer::Form::YesNo || layer.isMood)
        return layer.figure(value);
    const QString number = QLocale().toString(value, 'f', decimalsFor(roundStep(range / 4)));
    return layer.unit.isEmpty() ? number : number + u' ' + layer.unit;
}
}

MeasureChart::MeasureChart(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    connect(this, &MeasureChart::styleChanged, this, [this] { update(); });
    // Where the first day is depends on the width.
    connect(this, &QQuickItem::widthChanged, this, &MeasureChart::readingChanged);
}

void MeasureChart::setSource(AppModel *source)
{
    if (source == m_source)
        return;
    if (m_source)
        m_source->disconnect(this);
    m_source = source;
    if (m_source)
        connect(m_source, &AppModel::measureChanged, this, &MeasureChart::readSource);
    emit sourceChanged();
    readSource();
}

void MeasureChart::setDays(int days)
{
    if (days == m_days)
        return;
    m_days = days;
    setRange();
}

void MeasureChart::readSource()
{
    const DataSet *set = m_source ? m_source->mainMeasure() : nullptr;
    const Reading reading = m_source ? m_source->measureReading() : Reading();
    m_all = set ? Series::from(m_source->measureDays()) : Series();
    m_isYesNo = set && reading.kind == Kind::YesNo;
    m_groups.clear();
    m_ungrouped = 0;
    if (set && m_source->asGroups()) {
        m_groups = reading.groups;
        for (auto &value : m_all.values) {
            if (!value)
                continue;
            value = double(m_groups.size() - 1 - groupOf(m_groups, *value));
        }
    }
    // Days that were only logged as yes or no have no place on a scale, and are not guessed.
    if (set && set->reading.canBeCharted() && reading.canBeCharted())
        m_ungrouped = int(yesDays(set->shown(), reading).size()) - int(daily(set->shown(), reading).size());
    if (m_isYesNo) {
        for (auto &value : m_all.values) {
            if (value)
                value = *value * 100;
        }
        m_answers.yes = YesNoText::yesAnswer(reading);
        m_answers.no = YesNoText::noAnswer(reading);
        m_answers.form = ChartLayer::Form::YesNo;
    }
    m_allTrend = m_all.movingAverage(TrendReach);
    m_gap = m_all.usualGap();
    m_isMood = !set || (reading.kind == Kind::Mood && m_groups.empty());
    m_unit = m_isYesNo ? QStringLiteral("%") : set && !m_isMood && m_groups.empty() ? toQt(reading.unit) : QString();
    setRange();
}

void MeasureChart::setRange()
{
    const size_t wanted = m_days > 0 ? size_t(m_days) : m_all.values.size();
    m_series = m_all.last(wanted);
    m_trend = m_allTrend.last(wanted);
    m_selected = -1;

    m_strips.clear();
    if (m_source && !m_series.values.empty()) {
        const Day last = m_series.dayAt(m_series.values.size() - 1);
        for (const ChartItem &item : m_source->shownLayers()) {
            if (auto layer = m_source->layer(item, m_series.firstDay, last))
                m_strips.push_back(stripFor(std::move(*layer)));
        }
    }

    m_lowest = m_highest = 0;
    bool anyLevel = false;
    for (const auto &value : m_series.values) {
        if (m_isMood && value) {
            m_lowest = std::min(m_lowest, moodLevel(*value));
            m_highest = std::max(m_highest, moodLevel(*value));
            anyLevel = true;
        }
    }
    if (!anyLevel) {
        m_lowest = -3;
        m_highest = 3;
    }

    // A scale of round numbers that fits every value.
    double low = 0;
    double high = 0;
    bool any = false;
    for (const auto &value : m_series.values) {
        if (!value)
            continue;
        low = any ? std::min(low, *value) : *value;
        high = any ? std::max(high, *value) : *value;
        any = true;
    }
    if (high <= low) {
        const double room = low == 0 ? 1 : std::abs(low) * 0.1;
        low -= room;
        high += room;
    }
    m_step = roundStep((high - low) / 5);
    m_bottom = std::floor(low / m_step) * m_step;
    m_top = std::ceil(high / m_step) * m_step;
    if (m_isYesNo) {
        m_bottom = 0;
        m_top = 100;
        m_step = 25;
    } else if (!m_groups.empty()) {
        m_bottom = -0.5;
        m_top = double(m_groups.size()) - 0.5;
        m_step = 1;
    }

    emit readingChanged();
    update();
}

MeasureChart::Strip MeasureChart::stripFor(ChartLayer layer) const
{
    const auto count = m_series.values.size();
    Series series{m_series.firstDay, std::vector<std::optional<double>>(count)};
    const bool empty = layer.values.empty();
    for (const auto &[day, value] : layer.values)
        series.values[size_t(day.number() - series.firstDay.number())] = value;

    Strip strip;
    strip.values = series.values;
    strip.smoothed = layer.smoothed && isSmoothed();
    strip.line = strip.smoothed ? series.movingAverage(TrendReach).values : series.values;

    if (layer.bottom && layer.top) {
        strip.bottom = *layer.bottom;
        strip.top = *layer.top;
    } else if (!empty) {
        // Bars are drawn day by day, and a line only has to fit itself.
        const auto &drawn = strip.line;
        double low = 0;
        double high = 0;
        bool any = false;
        for (const auto &value : drawn) {
            if (!value)
                continue;
            low = any ? std::min(low, *value) : *value;
            high = any ? std::max(high, *value) : *value;
            any = true;
        }
        low = layer.bottom.value_or(low);
        const double step = high > low ? roundStep((high - low) / 4) : 1;
        strip.bottom = std::floor(low / step) * step;
        strip.top = std::max(strip.bottom + step, std::ceil(high / step) * step);
    }

    if (layer.isWeather() && !empty) {
        const Layer kind = std::get<Layer>(layer.item);
        const Day today = AppModel::today();
        qsizetype from = qsizetype(count);
        while (from > 0 && !strip.values[size_t(from - 1)] && mayStillCome(kind, m_series.dayAt(size_t(from - 1)), today))
            --from;
        if (from < qsizetype(count))
            strip.waitingFrom = from;
    }
    strip.layer = std::move(layer);
    return strip;
}

QDate MeasureChart::dateAt(qsizetype day) const
{
    return toQt(m_series.dayAt(size_t(day)));
}

bool MeasureChart::isSmoothed() const
{
    return (count() > ShortRange || m_isYesNo) && m_gap <= 2;
}

QString MeasureChart::words(double value, bool exact) const
{
    if (m_isMood)
        return toQt(moodLevelName(moodLevel(value)));
    if (!m_groups.empty())
        return toQt(m_groups[groupAt(value)].name);
    if (m_isYesNo)
        return exact ? m_answers.figure(value / 100) : tr("%1 on %2% of days").arg(m_answers.yes).arg(std::lround(value));
    const QLocale locale;
    const QString number = exact ? locale.toString(value, 'g', 10)
                                 : locale.toString(value, 'f', decimalsFor(m_step / 5));
    return m_unit.isEmpty() ? number : number + u' ' + m_unit;
}

QString MeasureChart::heading() const
{
    if (m_selected < 0) {
        if (!m_groups.empty()) {
            const auto isBest = [this](const auto &value) { return value && groupAt(*value) == 0; };
            const auto best = std::count_if(m_series.values.begin(), m_series.values.end(), isBest);
            const auto all = std::count_if(m_series.values.begin(), m_series.values.end(), [](const auto &value) { return value.has_value(); });
            return all == 0 ? tr("No records") : tr("%1: %2%").arg(toQt(m_groups.front().name)).arg(std::lround(100.0 * double(best) / double(all)));
        }
        const auto average = m_series.average();
        return average ? m_isYesNo ? words(*average, false) : tr("Average: %1").arg(words(*average, false)) : tr("No records");
    }
    const auto value = valueAt(m_selected);
    return value ? words(*value, true) : tr("Nothing recorded");
}

QString MeasureChart::detail() const
{
    if (m_series.values.empty())
        return {};
    if (m_selected >= 0) {
        return QLocale().toString(dateAt(m_selected), QStringLiteral("dddd, MMM d, yyyy"));
    }
    const QDate last = dateAt(count() - 1);
    const QString dates = tr("%1 to %2").arg(shortDate(dateAt(0), dateAt(0).year() != last.year()), shortDate(last, true));
    return isSmoothed() ? dates + QStringLiteral(" \u00b7 ") + tr("7-day averages") : dates;
}

QString MeasureChart::key() const
{
    const auto has = [this](auto test) { return std::any_of(m_strips.begin(), m_strips.end(), test); };
    const bool lines = has([](const Strip &strip) { return strip.smoothed; });
    const bool dots = m_source && m_source->showDots();
    QString key;
    if (dots)
        key = isSmoothed() ? tr("Each dot is a day.") : tr("Each dot is a day with a record.");
    else if (!isSmoothed())
        key = tr("The line joins the days with a record.");
    if (isSmoothed()) {
        if (dots)
            key += u' ';
        key += lines ? tr("The lines are 7-day averages.") : tr("The line is the 7-day average.");
    }
    return key;
}

QString MeasureChart::marks() const
{
    const auto has = [this](auto test) { return std::any_of(m_strips.begin(), m_strips.end(), test); };
    QString key;
    if (m_compact && canSqueeze())
        key = tr("Striped levels have no days here, so they are squeezed.");
    if (has([this](const Strip &strip) {
            const auto &days = strip.layer.course.days;
            return std::any_of(days.begin(), days.end(), [&](const auto &day) { return day.second.skipped > 0 && !(day.first < m_series.firstDay); });
        }))
        key += u' ' + tr("\u00d7 is a skipped dose.");
    if (has([this](const Strip &strip) {
            const auto &days = strip.layer.course.unmarked;
            return !days.empty() && !(days.back() < m_series.firstDay);
        }))
        key += u' ' + tr("\u25cb is a day without a record.");
    if (m_ungrouped > 0)
        key += u' ' + (m_groups.empty() ? tr("Not drawn because they were only logged as yes or no: %1.") : tr("In no group because they were only logged as yes or no: %1."))
                            .arg(m_ungrouped == 1 ? tr("1 day") : tr("%1 days").arg(m_ungrouped));
    if (has([](const Strip &strip) { return strip.waitingFrom >= 0; }))
        key += u' ' + tr("Shaded days have no weather yet.");
    return key.trimmed();
}

// What happened with a medication on one day. A day between two doses says how long it was.
static QString doseText(const Course &course, Day day)
{
    if (const auto it = course.days.find(day); it != course.days.end()) {
        const DoseDay &dose = it->second;
        const QString taken = dose.amounts.empty() ? MeasureChart::tr("Taken") : toQt(inWords(dose.amounts));
        return dose.taken == 0 ? MeasureChart::tr("Skipped")
            : dose.skipped == 0 ? taken : MeasureChart::tr("%1, and %2 skipped").arg(taken).arg(dose.skipped);
    }
    if (!course.doseOn(day))
        return MeasureChart::tr("No dose");
    const auto since = course.sinceTaken(day);
    if (course.isDaily() || !since)
        return MeasureChart::tr("No record");
    return *since == 1 ? MeasureChart::tr("1 day after a dose") : MeasureChart::tr("%1 days after a dose").arg(*since);
}

QString MeasureChart::stripText(const Strip &strip, qsizetype day) const
{
    if (strip.layer.form == ChartLayer::Form::Doses)
        return doseText(strip.layer.course, m_series.dayAt(size_t(day)));
    if (const auto value = strip.values[size_t(day)])
        return strip.layer.figure(*value);
    if (!std::holds_alternative<Layer>(strip.layer.item))
        return tr("Nothing recorded");
    return strip.waitingFrom >= 0 && day >= strip.waitingFrom ? tr("Not in yet") : tr("No figure");
}

QString MeasureChart::spoken() const
{
    QString text = heading() + QStringLiteral(". ") + detail();
    if (m_selected >= 0) {
        for (const Strip &strip : m_strips)
            text += QStringLiteral(". %1: %2").arg(strip.layer.name, stripText(strip, m_selected));
        if (const QString remembered = m_source->memory()->on(m_series.dayAt(size_t(m_selected))); !remembered.isEmpty())
            text += QStringLiteral(". ") + remembered;
    }
    return text;
}

void MeasureChart::setCompact(bool compact)
{
    if (compact == m_compact)
        return;
    m_compact = compact;
    emit readingChanged();
    update();
}

void MeasureChart::setLevelHeight(double height)
{
    if (height == m_levelHeight)
        return;
    m_levelHeight = height;
    emit readingChanged();
    update();
}

bool MeasureChart::canSqueeze() const
{
    return m_isMood && m_highest - m_lowest + 1 < Levels;
}

// Never a level between two others, which the line can pass through.
bool MeasureChart::isSqueezed(int level) const
{
    return m_compact && m_isMood && (level < m_lowest || level > m_highest);
}

double MeasureChart::neededHeight() const
{
    double plot = 0;
    for (int level = -3; level <= 3; ++level)
        plot += isSqueezed(level) ? SqueezedHeight : m_levelHeight;
    return plot + DatesHeight + layersHeight();
}

double MeasureChart::layersHeight() const
{
    return StripHeight * double(m_strips.size());
}

QRectF MeasureChart::plotArea() const
{
    double left = isNarrow() ? 92 : 136;
    for (int level = -3; level <= 3; ++level) {
        if (isSqueezed(level)) // its name gets one line
            left = std::max(left, QFontMetricsF(labelFont()).horizontalAdvance(toQt(moodLevelName(level))) + 12);
    }
    if (!m_isMood && m_groups.empty()) {
        const QFontMetricsF metrics(labelFont());
        left = 0;
        for (const double value : {m_bottom, m_top, m_top - m_step})
            left = std::max(left, metrics.horizontalAdvance(
                                      QLocale().toString(value, 'f', decimalsFor(m_step))));
        left += 14;
    }
    // Room for the names of the layers and the ends of their scales.
    const QFontMetricsF plain(labelFont());
    const QFontMetricsF strong(labelFont(true));
    // A long name gets two lines instead of all of the chart's width.
    const double widest = isNarrow() ? 104 : 160;
    for (const Strip &strip : m_strips) {
        left = std::max(left, std::min(widest, strong.horizontalAdvance(strip.layer.name) + 12));
        for (const double end : {strip.bottom, strip.top})
            left = std::max(left, std::min(widest, plain.horizontalAdvance(endText(strip.layer, end, strip.top - strip.bottom)) + 12));
    }
    // Numbers sit on the lines at the very top and bottom, so they need room.
    const double top = m_isMood || !m_groups.empty() ? 0 : 10;
    return QRectF(left, top, std::max(0.0, width() - left - 4),
                  std::max(0.0, height() - DatesHeight - layersHeight() - 1.4 * top));
}

QRectF MeasureChart::stripArea(size_t strip) const
{
    const QRectF plot = plotArea();
    const double top = height() - DatesHeight - StripHeight * double(m_strips.size() - strip);
    return QRectF(plot.left(), top + 23, plot.width(), StripHeight - 30);
}

double MeasureChart::xOf(qsizetype day) const
{
    const QRectF plot = plotArea();
    return plot.left() + (day + 0.5) * plot.width() / count();
}

std::optional<std::pair<double, double>> MeasureChart::placeOf(const DoseSpan &span) const
{
    const int from = std::max(0, span.first.number() - m_series.firstDay.number());
    const int to = std::min(int(count()), span.last.number() - m_series.firstDay.number() + 1);
    if (from >= to)
        return std::nullopt;
    const QRectF plot = plotArea();
    return std::pair(plot.left() + from * plot.width() / double(count()), plot.left() + to * plot.width() / double(count()));
}

double MeasureChart::yOf(double value) const
{
    const QRectF plot = plotArea();
    if (!m_isMood)
        return plot.top() + plot.height() * (1 - (value - m_bottom) / (m_top - m_bottom));
    int squeezed = 0;
    for (int level = -3; level <= 3; ++level)
        squeezed += isSqueezed(level);
    const double open = (plot.height() - squeezed * SqueezedHeight) / (Levels - squeezed);
    double y = plot.bottom();
    for (int level = -3; level <= 3; ++level) {
        const double part = std::clamp(value - (level - 0.5), 0.0, 1.0);
        y -= part * (isSqueezed(level) ? SqueezedHeight : open);
    }
    return y;
}

size_t MeasureChart::groupAt(double value) const
{
    return m_groups.size() - 1 - size_t(std::clamp(std::lround(value), 0L, long(m_groups.size()) - 1));
}

double MeasureChart::dotValue(double value) const
{
    return m_isMood ? moodLevel(value) : value;
}

QColor MeasureChart::dotColor(double value) const
{
    if (!m_groups.empty()) {
        const int side = sideOf(m_groups, groupAt(value));
        return side > 0 ? m_pleasant : side < 0 ? m_unpleasant : m_muted;
    }
    if (!m_isMood)
        return m_isYesNo && value >= 50 ? m_pleasant : m_unpleasant;
    const int level = moodLevel(value);
    return level > 0 ? m_pleasant : level < 0 ? m_unpleasant : m_muted;
}

void MeasureChart::paint(QPainter *painter)
{
    if (m_series.values.empty())
        return;
    paintDosesBehind(painter);
    if (m_isMood) {
        paintSqueezed(painter);
        paintLevels(painter);
    }
    else if (!m_groups.empty())
        paintGroups(painter);
    else
        paintNumbers(painter);
    paintDates(painter);
    paintDays(painter);
    for (size_t i = 0; i < m_strips.size(); ++i)
        paintStrip(painter, i);
    paintSelection(painter);
}

// Stripes and a broken edge, so that nobody reads these levels as if they had their height.
void MeasureChart::paintSqueezed(QPainter *painter) const
{
    const QRectF plot = plotArea();
    const auto paintPart = [&](int from, int to) { // from the lower level to the higher one
        if (from > to || !isSqueezed(from))
            return;
        const double top = yOf(to + 0.5);
        const double bottom = yOf(from - 0.5);
        painter->save();
        painter->setClipRect(QRectF(plot.left(), top, plot.width(), bottom - top));
        QColor stripe = m_muted;
        stripe.setAlphaF(0.28);
        painter->setPen(QPen(stripe, 1));
        for (double x = plot.left() - (bottom - top); x < plot.right(); x += 9)
            painter->drawLine(QPointF(x, bottom), QPointF(x + bottom - top, top));
        painter->restore();
        painter->setPen(QPen(m_muted, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        QPolygonF edge;
        for (int i = 0; top + i * 4.5 <= bottom + 0.1; ++i)
            edge.append(QPointF(plot.left() + (i % 2 ? 6 : 0), top + i * 4.5));
        painter->drawPolyline(edge);
    };
    paintPart(-3, m_lowest - 1);
    paintPart(m_highest + 1, 3);
}

void MeasureChart::paintLevels(QPainter *painter) const
{
    const QRectF plot = plotArea();
    for (int level = -3; level <= 3; ++level) {
        const bool neutral = level == 0;
        const double y = yOf(level);
        painter->setPen(QPen(neutral ? m_muted : m_gridLine, 1));
        painter->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        painter->setPen(neutral ? m_ink : m_muted);
        painter->setFont(labelFont(neutral));
        const QRectF label(0, y - 20, plot.left() - 10, 40);
        painter->drawText(label, Qt::AlignRight | Qt::AlignVCenter | Qt::TextWordWrap,
                          toQt(moodLevelName(level)));
    }
}

void MeasureChart::paintGroups(QPainter *painter) const
{
    const QRectF plot = plotArea();
    const double high = plot.height() / double(m_groups.size());
    for (size_t group = 0; group < m_groups.size(); ++group) {
        const QRectF label(0, plot.top() + double(group) * high, plot.left() - 10, high);
        painter->setPen(QPen(m_gridLine, 1));
        painter->drawLine(QPointF(plot.left(), label.center().y()), QPointF(plot.right(), label.center().y()));
        painter->setPen(m_ink);
        painter->setFont(labelFont(true));
        painter->drawText(label, Qt::AlignRight | Qt::AlignVCenter | Qt::TextWordWrap,
                          toQt(m_groups[group].name));
    }
}

void MeasureChart::paintNumbers(QPainter *painter) const
{
    const QRectF plot = plotArea();
    painter->setFont(labelFont());
    const int lines = int(std::lround((m_top - m_bottom) / m_step));
    for (int i = 0; i <= lines; ++i) {
        const double value = m_bottom + i * m_step;
        const double y = yOf(value);
        painter->setPen(QPen(m_gridLine, 1));
        painter->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter->setPen(m_muted);
        painter->drawText(QRectF(0, y - 10, plot.left() - 10, 20), Qt::AlignRight | Qt::AlignVCenter,
                          QLocale().toString(value, 'f', decimalsFor(m_step)));
    }
}

void MeasureChart::paintDates(QPainter *painter) const
{
    const QRectF plot = plotArea();
    const qsizetype count = this->count();
    painter->setPen(m_muted);
    painter->setFont(labelFont());
    const QFontMetricsF metrics(painter->font());
    // Days on a short range, months on a longer one, then years.
    const bool byDay = count <= 62;
    const bool byYear = count > 1100;
    const qsizetype step = std::max<qsizetype>(1, count / 5);
    double freeFrom = plot.left();
    for (qsizetype day = 0; day < count; ++day) {
        const QDate date = dateAt(day);
        if (byDay ? day % step != 0 : date.day() != 1 || (byYear && date.month() != 1))
            continue;
        const QString name = byDay ? shortDate(date, false)
            : date.month() == 1    ? QString::number(date.year())
                                   : QLocale().toString(date, QStringLiteral("MMM"));
        const double half = metrics.horizontalAdvance(name) / 2;
        const double x = byDay ? std::max(xOf(day), plot.left() + half) : xOf(day);
        if (x - half < freeFrom || x + half > width())
            continue;
        painter->drawText(QPointF(x - half, height() - 8), name);
        freeFrom = x + half + 6;
    }
}

void MeasureChart::paintDays(QPainter *painter) const
{
    const qsizetype count = this->count();
    const bool smoothed = isSmoothed();
    const double radius = count <= ShortRange ? 4 : isNarrow() ? 2.4 : 3;
    // The line bridges a missed day or two, and breaks at a longer gap.
    const qsizetype longest = std::max(3, 2 * m_gap);
    QPainterPath line;
    qsizetype previous = -1;

    const auto paintDot = [&](qsizetype day) {
        const double value = *valueAt(day);
        painter->setBrush(dotColor(value));
        painter->drawEllipse(QPointF(xOf(day), yOf(dotValue(value))), radius, radius);
    };
    const bool dots = m_source && m_source->showDots();
    bool joined = true; // whether the line reaches the previous day

    painter->setPen(Qt::NoPen);
    painter->setOpacity(smoothed && dots ? 0.5 : 1);
    for (qsizetype day = 0; day < count; ++day) {
        const auto value = valueAt(day);
        if (!value)
            continue;
        if (dots)
            paintDot(day);

        double height = smoothed ? *m_trend.values[size_t(day)] : dotValue(*value);
        if (smoothed && m_isMood)
            height = std::clamp(height * 3.5, -3.4, 3.4);
        const QPointF point(xOf(day), yOf(height));
        if (previous < 0 || day - previous > longest) {
            // A day that is too far from the others for a line always has its dot.
            if (!joined && !dots)
                paintDot(previous);
            line.moveTo(point);
            joined = false;
        } else {
            line.lineTo(point);
            joined = true;
        }
        previous = day;
    }
    if (!joined && !dots)
        paintDot(previous);
    painter->setOpacity(1);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(m_ink, smoothed ? 2.5 : 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPath(line);
}

void MeasureChart::paintStripName(QPainter *painter, const Strip &strip, const QRectF &area) const
{
    painter->setFont(labelFont(true));
    painter->setPen(m_ink);
    const QFontMetricsF metrics(painter->font());
    const double wide = area.left() - 10;
    const QString &name = strip.layer.name;
    if (metrics.horizontalAdvance(name) <= wide) {
        painter->drawText(QRectF(0, area.center().y() - 10, wide, 20), Qt::AlignRight | Qt::AlignVCenter, name);
        return;
    }
    // Two lines, broken at the last space that fits. What is still too long is cut.
    qsizetype space = -1;
    for (qsizetype i = name.indexOf(u' '); i >= 0 && metrics.horizontalAdvance(name.left(i)) <= wide; i = name.indexOf(u' ', i + 1))
        space = i;
    const QString first = space > 0 ? name.left(space) : metrics.elidedText(name, Qt::ElideRight, wide);
    const QString second = space > 0 ? metrics.elidedText(name.mid(space + 1), Qt::ElideRight, wide) : QString();
    const double top = area.center().y() - (second.isEmpty() ? 10 : 17);
    painter->drawText(QRectF(0, top, wide, 20), Qt::AlignRight | Qt::AlignVCenter, first);
    painter->drawText(QRectF(0, top + 15, wide, 20), Qt::AlignRight | Qt::AlignVCenter, second);
}

void MeasureChart::paintStrip(QPainter *painter, size_t index) const
{
    const Strip &strip = m_strips[index];
    const QRectF area = stripArea(index);
    paintStripName(painter, strip, area);
    painter->setFont(labelFont());
    if (strip.layer.form == ChartLayer::Form::Doses
        && std::any_of(strip.layer.course.spans.begin(), strip.layer.course.spans.end(),
                       [this](const DoseSpan &span) { return placeOf(span).has_value(); })) {
        paintDoses(painter, strip, area);
        return;
    }
    if (std::none_of(strip.values.begin(), strip.values.end(), [](const auto &value) { return value.has_value(); })) {
        painter->setPen(QPen(m_gridLine, 1));
        painter->drawLine(area.bottomLeft(), area.bottomRight());
        painter->setPen(m_muted);
        painter->drawText(area, Qt::AlignCenter, strip.layer.isWeather() ? tr("No weather here yet") : tr("Nothing on these dates"));
        return;
    }
    if (strip.layer.form == ChartLayer::Form::Words) {
        paintWords(painter, strip, area);
        return;
    }

    if (strip.waitingFrom >= 0) {
        const double left = area.left() + double(strip.waitingFrom) * area.width() / double(count());
        painter->fillRect(QRectF(left, area.top(), area.right() - left, area.height()), m_gridLine);
    }
    // The ends make room for a name on two lines.
    const double aside = QFontMetricsF(labelFont(true)).horizontalAdvance(strip.layer.name) > area.left() - 10 ? 7 : 0;
    for (const bool atTop : {true, false}) {
        const double y = atTop ? area.top() : area.bottom();
        painter->setPen(QPen(m_gridLine, 1));
        painter->drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        painter->setPen(m_muted);
        painter->drawText(QRectF(0, y - 10 + (atTop ? -aside : aside), area.left() - 10, 20), Qt::AlignRight | Qt::AlignVCenter,
                          painter->fontMetrics().elidedText(endText(strip.layer, atTop ? strip.top : strip.bottom, strip.top - strip.bottom),
                                                            Qt::ElideRight, int(area.left() - 10)));
    }

    if (strip.layer.form == ChartLayer::Form::YesNo) {
        paintYesNo(painter, strip, area);
    } else if (strip.layer.form == ChartLayer::Form::Bars) {
        const double wide = std::clamp(area.width() / double(count()) * 0.7, 1.0, 14.0);
        for (qsizetype day = 0; day < count(); ++day) {
            if (const auto value = strip.values[size_t(day)]; value && *value > 0) {
                const double high = (*value - strip.bottom) / (strip.top - strip.bottom) * area.height();
                painter->fillRect(QRectF(xOf(day) - wide / 2, area.bottom() - high, wide, high), m_layerColor);
            }
        }
    } else {
        paintLine(painter, strip, area);
    }
}

void MeasureChart::paintLine(QPainter *painter, const Strip &strip, const QRectF &area) const
{
    QPainterPath line;
    std::vector<QPointF> alone; // too far from the others for a line
    qsizetype previous = -1;
    QPointF last;
    bool joined = true;
    for (qsizetype day = 0; day < count(); ++day) {
        const auto value = strip.line[size_t(day)];
        if (!value)
            continue;
        const QPointF point(xOf(day), area.bottom() - (*value - strip.bottom) / (strip.top - strip.bottom) * area.height());
        if (previous >= 0 && day - previous <= strip.layer.longestGap) {
            line.lineTo(point);
            joined = true;
        } else {
            if (!joined)
                alone.push_back(last);
            line.moveTo(point);
            joined = false;
        }
        previous = day;
        last = point;
    }
    if (!joined)
        alone.push_back(last);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(m_layerColor, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPath(line);
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_layerColor);
    for (const QPointF &point : alone)
        painter->drawEllipse(point, 3, 3);
}

// A tall bar for yes and a short one for no, so that a day without a record looks
// different from both.
void MeasureChart::paintYesNo(QPainter *painter, const Strip &strip, const QRectF &area) const
{
    const double wide = std::clamp(area.width() / double(count()) * 0.6, 1.0, 14.0);
    for (qsizetype day = 0; day < count(); ++day) {
        if (const auto value = strip.values[size_t(day)]) {
            const double high = *value >= 0.5 ? area.height() : 4;
            painter->fillRect(QRectF(xOf(day) - wide / 2, area.bottom() - high, wide, high), m_layerColor);
        }
    }
}

// How strong the color of a dose is, so that a larger one is darker.
static double shadeOf(const ChartLayer &layer, const DoseSpan &span)
{
    const auto &doses = layer.course.doses;
    const auto place = std::find(doses.begin(), doses.end(), span.amounts) - doses.begin();
    return layer.isTogether() ? 0.3 : 0.2 + 0.4 * double(place) / double(doses.size() - 1);
}

void MeasureChart::paintDosesBehind(QPainter *painter) const
{
    const QRectF plot = plotArea();
    const auto isDoses = [](const Strip &strip) { return strip.layer.form == ChartLayer::Form::Doses; };
    // Only one medication, because two would mix their colors.
    if (const auto strip = std::find_if(m_strips.begin(), m_strips.end(), isDoses);
        strip != m_strips.end()) {
        for (const DoseSpan &span : strip->layer.bands()) {
            if (const auto place = placeOf(span)) {
                QColor color = m_layerColor;
                color.setAlphaF(shadeOf(strip->layer, span) * 0.35);
                painter->fillRect(QRectF(place->first, plot.top(), place->second - place->first, plot.height()), color);
            }
        }
    }
    if (count() > ShortRange)
        return;
    painter->setPen(QPen(m_muted, 1, Qt::DashLine));
    for (const Strip &strip : m_strips) {
        for (const auto &[day, dose] : strip.layer.course.days) {
            const qsizetype place = day.number() - m_series.firstDay.number();
            if (dose.skipped > 0 && place >= 0 && place < count())
                painter->drawLine(QPointF(xOf(place), plot.top()), QPointF(xOf(place), plot.bottom()));
        }
    }
}

// A band for as long as each dose was taken. Below it, a dot for a dose, a cross for a
// skipped one, and a ring for a day without a record.
void MeasureChart::paintDoses(QPainter *painter, const Strip &strip, const QRectF &area) const
{
    const ChartLayer &layer = strip.layer;
    const Course &course = layer.course;
    const double high = 22;
    const double top = area.top() - 2;
    const auto writeIn = [&](const QString &text, double left, double wide) {
        if (painter->fontMetrics().horizontalAdvance(text) + 12 <= wide) {
            painter->setPen(m_ink);
            painter->drawText(QRectF(left + 6, top, wide - 8, high), Qt::AlignLeft | Qt::AlignVCenter, text);
        }
    };
    for (const DoseSpan &span : layer.bands()) {
        const auto place = placeOf(span);
        if (!place)
            continue;
        const double wide = place->second - place->first;
        QColor color = m_layerColor;
        color.setAlphaF(shadeOf(layer, span));
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawRoundedRect(QRectF(place->first, top, std::max(1.0, wide - (wide > 6 ? 2 : 0)), high), 4, 4);
        if (!layer.isTogether() || !layer.hasSeveralDoses())
            writeIn(toQt(inWords(span.amounts)), place->first, wide);
    }

    const double y = area.bottom() - 4;
    const double radius = std::clamp(area.width() / double(count()) * 0.4, 2.5, 4.5);
    const auto xOn = [&](Day day) -> std::optional<double> {
        const qsizetype place = day.number() - m_series.firstDay.number();
        return place >= 0 && place < count() ? std::optional(xOf(place)) : std::nullopt;
    };
    // For a daily one the band says it already, and hundreds of dots would hide the rest.
    if (!course.isDaily() || count() <= ShortRange) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(m_layerColor);
        for (const auto &[day, dose] : course.days) {
            if (const auto x = xOn(day); x && dose.taken > 0 && dose.skipped == 0)
                painter->drawEllipse(QPointF(*x, y), radius, radius);
        }
    }
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(m_muted, 1.4));
    for (const Day day : course.unmarked) {
        if (const auto x = xOn(day))
            painter->drawEllipse(QPointF(*x, y), radius, radius);
    }
    painter->setPen(QPen(m_ink, 2, Qt::SolidLine, Qt::RoundCap));
    const double arm = std::max(3.0, radius);
    for (const auto &[day, dose] : course.days) {
        const auto x = xOn(day);
        if (!x || dose.skipped == 0)
            continue;
        painter->drawLine(QPointF(*x - arm, y - arm), QPointF(*x + arm, y + arm));
        painter->drawLine(QPointF(*x - arm, y + arm), QPointF(*x + arm, y - arm));
    }
}

// A block for as long as the word stays the same.
void MeasureChart::paintWords(QPainter *painter, const Strip &strip, const QRectF &area) const
{
    constexpr double Shades[] = {0.16, 0.30, 0.44};
    const double dayWidth = area.width() / double(count());
    const QRectF band = area.adjusted(0, 8, 0, -8);
    const auto paintBlock = [&](qsizetype first, qsizetype last, int word) {
        const double left = area.left() + double(first) * dayWidth;
        const double wide = double(last - first + 1) * dayWidth;
        QColor color = m_layerColor;
        color.setAlphaF(Shades[word % 3]);
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawRoundedRect(QRectF(left, band.top(), std::max(1.0, wide - (wide > 6 ? 2 : 0)), band.height()), 4, 4);
        const QString text = strip.layer.words.value(word);
        if (painter->fontMetrics().horizontalAdvance(text) + 12 <= wide) {
            painter->setPen(m_ink);
            painter->drawText(QRectF(left + 6, band.top(), wide - 8, band.height()), Qt::AlignLeft | Qt::AlignVCenter, text);
        }
    };
    qsizetype first = -1;
    qsizetype last = -1;
    int word = -1;
    for (qsizetype day = 0; day < count(); ++day) {
        const auto value = strip.values[size_t(day)];
        if (!value)
            continue;
        if (first >= 0 && (int(*value) != word || day - last > strip.layer.longestGap)) {
            paintBlock(first, last, word);
            first = -1;
        }
        if (first < 0)
            first = day;
        word = int(*value);
        last = day;
    }
    if (first >= 0)
        paintBlock(first, last, word);
}

void MeasureChart::paintSelection(QPainter *painter) const
{
    if (m_selected < 0)
        return;
    const QRectF plot = plotArea();
    const double x = xOf(m_selected);
    painter->setPen(QPen(m_ink, 1.5));
    painter->drawLine(QPointF(x, plot.top()), QPointF(x, m_strips.empty() ? plot.bottom() : stripArea(m_strips.size() - 1).bottom()));
    if (const auto value = valueAt(m_selected)) {
        painter->setBrush(dotColor(*value));
        painter->drawEllipse(QPointF(x, yOf(dotValue(*value))), 6, 6);
    }
    // What each layer was on that day, in the space above its strip.
    painter->setFont(labelFont(true));
    const QFontMetricsF metrics(painter->font());
    for (size_t i = 0; i < m_strips.size(); ++i) {
        const QString text = stripText(m_strips[i], m_selected);
        const double wide = metrics.horizontalAdvance(text) + 12;
        const double left = x + 6 + wide > plot.right() ? x - 6 - wide : x + 6;
        painter->drawText(QRectF(left, stripArea(i).top() - 20, wide, 18), Qt::AlignCenter, text);
    }
}

void MeasureChart::select(qsizetype day)
{
    if (day == m_selected || m_series.values.empty())
        return;
    m_selected = day;
    emit readingChanged();
    update();
}

void MeasureChart::selectAt(double x)
{
    const QRectF plot = plotArea();
    const qsizetype count = this->count();
    if (plot.width() <= 0 || count == 0)
        return;
    const auto day = qsizetype(std::floor((x - plot.left()) / plot.width() * count));
    select(std::clamp<qsizetype>(day, 0, count - 1));
}

void MeasureChart::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    selectAt(event->position().x());
}

void MeasureChart::mouseMoveEvent(QMouseEvent *event)
{
    selectAt(event->position().x());
}

void MeasureChart::hoverMoveEvent(QHoverEvent *event)
{
    selectAt(event->position().x());
}

void MeasureChart::hoverLeaveEvent(QHoverEvent *)
{
    select(-1);
}

void MeasureChart::keyPressEvent(QKeyEvent *event)
{
    const qsizetype last = count() - 1;
    if (last < 0)
        event->ignore();
    else if (event->key() == Qt::Key_Left)
        select(m_selected < 0 ? last : std::max<qsizetype>(0, m_selected - 1));
    else if (event->key() == Qt::Key_Right)
        select(m_selected < 0 ? 0 : std::min(last, m_selected + 1));
    else if (event->key() == Qt::Key_Escape)
        select(-1);
    else
        event->ignore();
}
