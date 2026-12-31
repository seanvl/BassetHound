// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "measurechart.h"

#include "convert.h"
#include "weather.h"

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
constexpr double StripHeight = 76; // for a layer, with the space above it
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
QString endText(Layer layer, double value, double range)
{
    const QString unit = AppModel::layerText(layer, 0).section(u' ', 1);
    return QLocale().toString(value, 'f', decimalsFor(roundStep(range / 4))) + u' ' + unit;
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
    m_all = set ? Series::from(daily(set->records, set->reading)) : Series();
    m_allTrend = m_all.movingAverage(TrendReach);
    m_gap = m_all.usualGap();
    m_isMood = !set || set->reading.kind == Kind::Mood;
    m_unit = set && !m_isMood ? toQt(set->reading.unit) : QString();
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
        for (const Layer layer : m_source->shownLayers())
            m_strips.push_back(stripFor(layer));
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

    emit readingChanged();
    update();
}

MeasureChart::Strip MeasureChart::stripFor(Layer layer) const
{
    const auto count = m_series.values.size();
    Series series{m_series.firstDay, std::vector<std::optional<double>>(count)};
    const Day last = m_series.dayAt(count - 1);
    const DailyValues found = m_source->layerValues(layer, series.firstDay, last);
    for (const auto &[day, value] : found)
        series.values[size_t(day.number() - series.firstDay.number())] = value;

    Strip strip;
    strip.layer = layer;
    strip.values = series.values;
    // Weather jumps from day to day, so it is smoothed whenever the measure is.
    strip.line = isWeather(layer) && isSmoothed() ? series.movingAverage(TrendReach).values : series.values;

    if (layer == Layer::Cloud) {
        strip.top = 100;
    } else if (!found.empty()) {
        // Rain is drawn day by day, and a line only has to fit itself.
        const auto &drawn = layer == Layer::Rain ? strip.values : strip.line;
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
        if (layer == Layer::Rain || layer == Layer::Snow)
            low = 0;
        const double step = high > low ? roundStep((high - low) / 4) : 1;
        strip.bottom = std::floor(low / step) * step;
        strip.top = std::max(strip.bottom + step, std::ceil(high / step) * step);
    }

    if (isWeather(layer) && !found.empty()) {
        const Day today = AppModel::today();
        qsizetype from = qsizetype(count);
        while (from > 0 && !strip.values[size_t(from - 1)] && mayStillCome(m_series.dayAt(size_t(from - 1)), today))
            --from;
        if (from < qsizetype(count))
            strip.waitingFrom = from;
    }
    return strip;
}

QDate MeasureChart::dateAt(qsizetype day) const
{
    return toQt(m_series.dayAt(size_t(day)));
}

bool MeasureChart::isSmoothed() const
{
    return count() > ShortRange && m_gap <= 2;
}

QString MeasureChart::words(double value, bool exact) const
{
    if (m_isMood)
        return toQt(moodLevelName(moodLevel(value)));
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
    return tr("%1 to %2. Touch the chart to see a day.")
        .arg(shortDate(dateAt(0), dateAt(0).year() != last.year()), shortDate(last, true));
}

QString MeasureChart::key() const
{
    const auto has = [this](auto test) { return std::any_of(m_strips.begin(), m_strips.end(), test); };
    const bool lines = has([](const Strip &strip) { return isWeather(strip.layer) && strip.layer != Layer::Rain; });
    QString key = !isSmoothed() ? tr("Each dot is a day with a record.")
        : lines ? tr("Each dot is a day. The lines are 7-day averages.")
                : tr("Each dot is a day. The line is the 7-day average.");
    if (has([](const Strip &strip) { return strip.waitingFrom >= 0; }))
        key += u' ' + tr("Shaded days have no weather yet. NASA's figures arrive a few days late.");
    return key;
}

QString MeasureChart::stripText(const Strip &strip, qsizetype day) const
{
    if (const auto value = strip.values[size_t(day)])
        return AppModel::layerText(strip.layer, *value);
    return strip.waitingFrom >= 0 && day >= strip.waitingFrom ? tr("Not in yet") : tr("No figure");
}

QString MeasureChart::spoken() const
{
    QString text = heading() + QStringLiteral(". ") + detail();
    if (m_selected >= 0) {
        for (const Strip &strip : m_strips)
            text += QStringLiteral(". %1: %2").arg(AppModel::layerName(strip.layer), stripText(strip, m_selected));
    }
    return text;
}

double MeasureChart::layersHeight() const
{
    return StripHeight * double(m_strips.size());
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
    // Room for the names of the layers and the ends of their scales.
    const QFontMetricsF plain(labelFont());
    const QFontMetricsF strong(labelFont(true));
    for (const Strip &strip : m_strips) {
        left = std::max(left, strong.horizontalAdvance(AppModel::layerName(strip.layer)) + 12);
        for (const double end : {strip.bottom, strip.top})
            left = std::max(left, plain.horizontalAdvance(endText(strip.layer, end, strip.top - strip.bottom)) + 12);
    }
    // Numbers sit on the lines at the very top and bottom, so they need room.
    const double top = m_isMood ? 0 : 10;
    return QRectF(left, top, std::max(0.0, width() - left - 4),
                  std::max(0.0, height() - DatesHeight - layersHeight() - 1.4 * top));
}

QRectF MeasureChart::stripArea(size_t strip) const
{
    const QRectF plot = plotArea();
    const double top = height() - DatesHeight - StripHeight * double(m_strips.size() - strip);
    return QRectF(plot.left(), top + 24, plot.width(), StripHeight - 32);
}

double MeasureChart::xOf(qsizetype day) const
{
    const QRectF plot = plotArea();
    return plot.left() + (day + 0.5) * plot.width() / count();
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
    if (m_series.values.empty())
        return;
    if (m_isMood)
        paintLevels(painter);
    else
        paintNumbers(painter);
    paintDates(painter);
    paintDays(painter);
    for (size_t i = 0; i < m_strips.size(); ++i)
        paintStrip(painter, i);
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
                          toQt(moodLevelName(level)));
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

    painter->setPen(Qt::NoPen);
    painter->setOpacity(smoothed ? 0.5 : 1);
    for (qsizetype day = 0; day < count; ++day) {
        const auto value = valueAt(day);
        if (!value)
            continue;
        painter->setBrush(dotColor(*value));
        painter->drawEllipse(QPointF(xOf(day), yOf(dotValue(*value))), radius, radius);

        double height = smoothed ? *m_trend.values[size_t(day)] : dotValue(*value);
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

void MeasureChart::paintStrip(QPainter *painter, size_t index) const
{
    const Strip &strip = m_strips[index];
    const QRectF area = stripArea(index);
    painter->setFont(labelFont(true));
    painter->setPen(m_ink);
    painter->drawText(QRectF(0, area.center().y() - 10, area.left() - 10, 20),
                      Qt::AlignRight | Qt::AlignVCenter, AppModel::layerName(strip.layer));
    painter->setFont(labelFont());
    if (std::none_of(strip.values.begin(), strip.values.end(), [](const auto &value) { return value.has_value(); })) {
        painter->setPen(QPen(m_gridLine, 1));
        painter->drawLine(area.bottomLeft(), area.bottomRight());
        painter->setPen(m_muted);
        painter->drawText(area, Qt::AlignCenter, tr("No weather here yet"));
        return;
    }

    if (strip.waitingFrom >= 0) {
        const double left = area.left() + double(strip.waitingFrom) * area.width() / double(count());
        painter->fillRect(QRectF(left, area.top(), area.right() - left, area.height()), m_gridLine);
    }
    for (const double end : {strip.top, strip.bottom}) {
        const double y = end == strip.top ? area.top() : area.bottom();
        painter->setPen(QPen(m_gridLine, 1));
        painter->drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        painter->setPen(m_muted);
        painter->drawText(QRectF(0, y - 10, area.left() - 10, 20), Qt::AlignRight | Qt::AlignVCenter,
                          endText(strip.layer, end, strip.top - strip.bottom));
    }

    const auto heightOf = [&](double value) {
        return area.bottom() - (value - strip.bottom) / (strip.top - strip.bottom) * area.height();
    };
    if (strip.layer == Layer::Rain) { // a total for each day, so bars
        const double wide = std::clamp(area.width() / double(count()) * 0.7, 1.0, 14.0);
        for (qsizetype day = 0; day < count(); ++day) {
            if (const auto value = strip.values[size_t(day)]; value && *value > 0) {
                const double y = heightOf(*value);
                painter->fillRect(QRectF(xOf(day) - wide / 2, y, wide, area.bottom() - y), m_layerColor);
            }
        }
        return;
    }
    QPainterPath line;
    bool joined = false;
    for (qsizetype day = 0; day < count(); ++day) {
        const auto value = strip.line[size_t(day)];
        if (!value) {
            joined = false;
            continue;
        }
        const QPointF point(xOf(day), heightOf(*value));
        if (joined)
            line.lineTo(point);
        else
            line.moveTo(point);
        joined = true;
    }
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(m_layerColor, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPath(line);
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
