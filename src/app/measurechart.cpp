// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "measurechart.h"

#include <QKeyEvent>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace {
constexpr int TrendReach = 3; // three days either side makes a 7-day average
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

// The decimals needed to tell apart values that are `step` apart.
int decimalsFor(double step)
{
    return std::clamp(int(-std::floor(std::log10(step) + 1e-9)), 0, 8);
}
}

MeasureChart::MeasureChart(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    connect(this, &MeasureChart::styleChanged, this, [this] { update(); });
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
    m_all = set ? set->daily() : DailySeries();
    m_allTrend = m_all.movingAverage(TrendReach);
    m_gap = m_all.usualGap();
    m_isMood = !set || set->reading.kind == Kind::Mood;
    m_unit = set && !m_isMood ? set->reading.unit : QString();
    setRange();
}

void MeasureChart::setRange()
{
    const qsizetype count = m_days > 0 ? std::min<qsizetype>(m_days, m_all.values.size())
                                       : m_all.values.size();
    const qsizetype from = m_all.values.size() - count;
    m_series = {m_all.firstDay.addDays(from), m_all.values.mid(from)};
    m_trend = m_allTrend.mid(from);
    m_selected = -1;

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
    const double rough = (high - low) / 5;
    const double power = std::pow(10, std::floor(std::log10(rough)));
    const double part = rough / power;
    m_step = power * (part <= 1 ? 1 : part <= 2 ? 2 : part <= 5 ? 5 : 10);
    m_bottom = std::floor(low / m_step) * m_step;
    m_top = std::ceil(high / m_step) * m_step;

    emit readingChanged();
    update();
}

bool MeasureChart::isSmoothed() const
{
    return m_series.values.size() > ShortRange && m_gap <= 2;
}

QString MeasureChart::words(double value, bool exact) const
{
    if (m_isMood)
        return moodLevelName(moodLevel(value));
    const QLocale locale;
    const QString number = exact ? locale.toString(value, 'g', 10)
                                 : locale.toString(value, 'f', decimalsFor(m_step / 5));
    return m_unit.isEmpty() ? number : number + u' ' + m_unit;
}

QString MeasureChart::heading() const
{
    if (m_selected < 0) {
        const auto average = m_series.average();
        return average ? tr("Average: %1").arg(words(*average, false)) : tr("No records");
    }
    const auto value = m_series.values[m_selected];
    return value ? words(*value, true) : tr("Nothing recorded");
}

QString MeasureChart::detail() const
{
    if (m_series.values.isEmpty())
        return {};
    if (m_selected >= 0)
        return QLocale().toString(m_series.dayAt(m_selected), QStringLiteral("dddd, MMM d, yyyy"));
    const QDate last = m_series.dayAt(m_series.values.size() - 1);
    return tr("%1 to %2. Touch the chart to see a day.")
        .arg(shortDate(m_series.firstDay, m_series.firstDay.year() != last.year()), shortDate(last, true));
}

QString MeasureChart::key() const
{
    return isSmoothed() ? tr("Each dot is a day. The line is the 7-day average.")
                        : tr("Each dot is a day with a record.");
}

QRectF MeasureChart::plotArea() const
{
    double left = isNarrow() ? 92 : 136;
    if (!m_isMood) {
        const QFontMetricsF metrics(labelFont());
        left = 0;
        for (const double value : {m_bottom, m_top, m_top - m_step})
            left = std::max(left, metrics.horizontalAdvance(
                                      QLocale().toString(value, 'f', decimalsFor(m_step))));
        left += 14;
    }
    // Numbers sit on the lines at the very top and bottom, so they need room.
    const double top = m_isMood ? 0 : 10;
    return QRectF(left, top, std::max(0.0, width() - left - 4), std::max(0.0, height() - 28 - 1.4 * top));
}

double MeasureChart::xOf(qsizetype day) const
{
    const QRectF plot = plotArea();
    return plot.left() + (day + 0.5) * plot.width() / m_series.values.size();
}

double MeasureChart::yOf(double value) const
{
    const QRectF plot = plotArea();
    const double share = m_isMood ? (value + 3.5) / 7 : (value - m_bottom) / (m_top - m_bottom);
    return plot.top() + plot.height() * (1 - share);
}

double MeasureChart::dotValue(double value) const
{
    return m_isMood ? moodLevel(value) : value;
}

QColor MeasureChart::dotColor(double value) const
{
    if (!m_isMood)
        return m_unpleasant;
    const int level = moodLevel(value);
    return level > 0 ? m_pleasant : level < 0 ? m_unpleasant : m_muted;
}

void MeasureChart::paint(QPainter *painter)
{
    if (m_series.values.isEmpty())
        return;
    if (m_isMood)
        paintLevels(painter);
    else
        paintNumbers(painter);
    paintDates(painter);
    paintDays(painter);
    paintSelection(painter);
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
                          moodLevelName(level));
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
    const qsizetype count = m_series.values.size();
    painter->setPen(m_muted);
    painter->setFont(labelFont());
    const QFontMetricsF metrics(painter->font());
    // Days on a short range, months on a longer one, then years.
    const bool byDay = count <= 62;
    const bool byYear = count > 1100;
    const qsizetype step = std::max<qsizetype>(1, count / 5);
    double freeFrom = plot.left();
    for (qsizetype day = 0; day < count; ++day) {
        const QDate date = m_series.dayAt(day);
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
    const qsizetype count = m_series.values.size();
    const bool smoothed = isSmoothed();
    const double radius = count <= ShortRange ? 4 : isNarrow() ? 2.4 : 3;
    // The line bridges a missed day or two, and breaks at a longer gap.
    const qsizetype longest = std::max(3, 2 * m_gap);
    QPainterPath line;
    qsizetype previous = -1;

    painter->setPen(Qt::NoPen);
    painter->setOpacity(smoothed ? 0.5 : 1);
    for (qsizetype day = 0; day < count; ++day) {
        const auto value = m_series.values[day];
        if (!value)
            continue;
        painter->setBrush(dotColor(*value));
        painter->drawEllipse(QPointF(xOf(day), yOf(dotValue(*value))), radius, radius);

        double height = smoothed ? *m_trend[day] : dotValue(*value);
        if (smoothed && m_isMood)
            height = std::clamp(height * 3.5, -3.4, 3.4);
        const QPointF point(xOf(day), yOf(height));
        if (previous < 0 || day - previous > longest)
            line.moveTo(point);
        else
            line.lineTo(point);
        previous = day;
    }
    painter->setOpacity(1);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(m_ink, smoothed ? 2.5 : 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPath(line);
}

void MeasureChart::paintSelection(QPainter *painter) const
{
    if (m_selected < 0)
        return;
    const QRectF plot = plotArea();
    const double x = xOf(m_selected);
    painter->setPen(QPen(m_ink, 1.5));
    painter->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    if (const auto value = m_series.values[m_selected]) {
        painter->setBrush(dotColor(*value));
        painter->drawEllipse(QPointF(x, yOf(dotValue(*value))), 6, 6);
    }
}

void MeasureChart::select(qsizetype day)
{
    if (day == m_selected || m_series.values.isEmpty())
        return;
    m_selected = day;
    emit readingChanged();
    update();
}

void MeasureChart::selectAt(double x)
{
    const QRectF plot = plotArea();
    const qsizetype count = m_series.values.size();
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
    const qsizetype last = m_series.values.size() - 1;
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
