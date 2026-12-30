// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "moodchart.h"

#include "samplemood.h"

#include <QKeyEvent>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace {
constexpr int SampleDays = 182;
constexpr int TrendReach = 3; // three days either side makes a 7-day average

QFont labelFont(bool strong = false)
{
    QFont font;
    font.setPixelSize(13);
    if (strong)
        font.setWeight(QFont::DemiBold);
    return font;
}

QString shortDate(QDate date)
{
    return QLocale().toString(date, QStringLiteral("MMM d"));
}
}

MoodChart::MoodChart(QQuickItem *parent)
    : QQuickPaintedItem(parent)
    , m_series(sampleMood(QDate::currentDate(), SampleDays))
    , m_trend(m_series.movingAverage(TrendReach))
{
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    connect(this, &MoodChart::styleChanged, this, [this] { update(); });
}

QString MoodChart::heading() const
{
    if (m_selected < 0) {
        const auto average = m_series.average();
        return average ? tr("Average: %1").arg(moodLevelName(moodLevel(*average))) : tr("No records");
    }
    const auto value = m_series.values[m_selected];
    return value ? moodLevelName(moodLevel(*value)) : tr("Nothing logged");
}

QString MoodChart::detail() const
{
    if (m_selected >= 0)
        return QLocale().toString(m_series.dayAt(m_selected), QStringLiteral("dddd, MMM d, yyyy"));
    return tr("%1 to %2. Touch the chart to see a day.")
        .arg(shortDate(m_series.firstDay), shortDate(m_series.dayAt(m_series.values.size() - 1)));
}

QRectF MoodChart::plotArea() const
{
    const double left = isNarrow() ? 92 : 136;
    return QRectF(left, 0, std::max(0.0, width() - left - 4), std::max(0.0, height() - 28));
}

double MoodChart::xOf(qsizetype day) const
{
    const QRectF plot = plotArea();
    return plot.left() + (day + 0.5) * plot.width() / m_series.values.size();
}

double MoodChart::yOf(double level) const
{
    const QRectF plot = plotArea();
    return plot.top() + plot.height() * (1 - (level + 3.5) / 7);
}

void MoodChart::paint(QPainter *painter)
{
    paintLevels(painter);
    paintMonths(painter);
    paintDays(painter);
    paintSelection(painter);
}

void MoodChart::paintLevels(QPainter *painter) const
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

void MoodChart::paintMonths(QPainter *painter) const
{
    const QRectF plot = plotArea();
    painter->setPen(m_muted);
    painter->setFont(labelFont());
    const QFontMetricsF metrics(painter->font());
    double freeFrom = plot.left();
    for (qsizetype day = 0; day < m_series.values.size(); ++day) {
        const QDate date = m_series.dayAt(day);
        if (date.day() != 1)
            continue;
        const QString name = QLocale().toString(date, QStringLiteral("MMM"));
        const double half = metrics.horizontalAdvance(name) / 2;
        const double x = xOf(day);
        if (x - half < freeFrom || x + half > width())
            continue;
        painter->drawText(QPointF(x - half, height() - 8), name);
        freeFrom = x + half + 6;
    }
}

void MoodChart::paintDays(QPainter *painter) const
{
    const double radius = isNarrow() ? 2.4 : 3;
    QPainterPath line;
    qsizetype previous = -1;

    painter->setPen(Qt::NoPen);
    painter->setOpacity(0.5);
    for (qsizetype day = 0; day < m_series.values.size(); ++day) {
        const auto value = m_series.values[day];
        if (!value)
            continue;
        const int level = moodLevel(*value);
        painter->setBrush(level > 0 ? m_pleasant : level < 0 ? m_unpleasant : m_muted);
        painter->drawEllipse(QPointF(xOf(day), yOf(level)), radius, radius);

        const QPointF point(xOf(day), yOf(std::clamp(*m_trend[day] * 3.5, -3.4, 3.4)));
        // The line bridges a missed day or two, and breaks at a longer gap.
        if (previous < 0 || day - previous > 3)
            line.moveTo(point);
        else
            line.lineTo(point);
        previous = day;
    }
    painter->setOpacity(1);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(m_ink, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPath(line);
}

void MoodChart::paintSelection(QPainter *painter) const
{
    if (m_selected < 0)
        return;
    const QRectF plot = plotArea();
    const double x = xOf(m_selected);
    painter->setPen(QPen(m_ink, 1.5));
    painter->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    if (const auto value = m_series.values[m_selected]) {
        const int level = moodLevel(*value);
        painter->setBrush(level > 0 ? m_pleasant : level < 0 ? m_unpleasant : m_muted);
        painter->drawEllipse(QPointF(x, yOf(level)), 6, 6);
    }
}

void MoodChart::select(qsizetype day)
{
    if (day == m_selected)
        return;
    m_selected = day;
    emit readingChanged();
    update();
}

void MoodChart::selectAt(double x)
{
    const QRectF plot = plotArea();
    if (plot.width() <= 0)
        return;
    const qsizetype count = m_series.values.size();
    const auto day = qsizetype(std::floor((x - plot.left()) / plot.width() * count));
    select(std::clamp<qsizetype>(day, 0, count - 1));
}

void MoodChart::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    selectAt(event->position().x());
}

void MoodChart::mouseMoveEvent(QMouseEvent *event)
{
    selectAt(event->position().x());
}

void MoodChart::hoverMoveEvent(QHoverEvent *event)
{
    selectAt(event->position().x());
}

void MoodChart::hoverLeaveEvent(QHoverEvent *)
{
    select(-1);
}

void MoodChart::keyPressEvent(QKeyEvent *event)
{
    const qsizetype last = m_series.values.size() - 1;
    if (event->key() == Qt::Key_Left)
        select(m_selected < 0 ? last : std::max<qsizetype>(0, m_selected - 1));
    else if (event->key() == Qt::Key_Right)
        select(m_selected < 0 ? 0 : std::min(last, m_selected + 1));
    else if (event->key() == Qt::Key_Escape)
        select(-1);
    else
        event->ignore();
}
