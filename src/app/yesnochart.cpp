// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "yesnochart.h"

#include "convert.h"

#include <QKeyEvent>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

using namespace basset;

YesNoChart::YesNoChart(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    connect(this, &YesNoChart::styleChanged, this, [this] { update(); });
}

void YesNoChart::setSource(YesNoModel *source)
{
    if (source == m_source)
        return;
    if (m_source)
        m_source->disconnect(this);
    m_source = source;
    if (m_source) {
        connect(m_source, &YesNoModel::changed, this, [this] { update(); });
        connect(m_source, &YesNoModel::picked, this, [this] { update(); });
    }
    emit sourceChanged();
    update();
}

double YesNoChart::bottom() const
{
    return firstRow() + double(m_source->rows().size()) * (rowHeight() + rowGap()) - rowGap();
}

YesNoChart::Layout YesNoChart::layout() const
{
    Layout layout;
    if (!m_source || m_source->rows().empty() || m_source->rows()[0].days.empty())
        return layout;
    size_t count = 0;
    if (m_source->isGrouped()) {
        const auto &mixes = m_source->mixes().mixes;
        for (size_t i = 0; i < mixes.size(); ++i) {
            Block block{0, int(i), mixes[i].yes};
            block.days.insert(block.days.end(), mixes[i].no.begin(), mixes[i].no.end());
            count += block.days.size();
            layout.blocks.push_back(std::move(block));
        }
    } else {
        Block block;
        for (int day = m_source->from().number(); day <= m_source->to().number(); ++day)
            block.days.emplace_back(day);
        count = block.days.size();
        layout.blocks.push_back(std::move(block));
    }
    if (count == 0)
        return layout;
    const double gap = layout.blocks.size() > 8 ? 4 : width() < 400 ? 6 : 12;
    layout.dayWidth = std::max(0.0, width() - gap * double(layout.blocks.size() - 1)) / double(count);
    double left = 0;
    for (Block &block : layout.blocks) {
        block.left = left;
        left += double(block.days.size()) * layout.dayWidth + gap;
    }
    return layout;
}

void YesNoChart::paint(QPainter *painter)
{
    const Layout layout = this->layout();
    QFont font;
    font.setPixelSize(13);
    painter->setFont(font);
    if (layout.blocks.empty()) {
        painter->setPen(m_muted);
        painter->drawText(boundingRect(), Qt::AlignCenter | Qt::TextWordWrap, tr("No day has everything recorded"));
        return;
    }
    for (const Block &block : layout.blocks)
        paintBlock(painter, block, layout.dayWidth);
    if (!m_source->isGrouped())
        paintDates(painter, layout.blocks[0], layout.dayWidth);
}

void YesNoChart::paintBlock(QPainter *painter, const Block &block, double dayWidth) const
{
    const double wide = dayWidth * double(block.days.size());
    const auto &rows = m_source->rows();
    painter->setPen(Qt::NoPen);
    if (block.mix >= 0 && block.mix == m_source->pickedMix()) {
        painter->setBrush(m_pickedBack);
        painter->drawRoundedRect(QRectF(block.left - 3, 0, wide + 6, bottom() + 14), 7, 7);
    }
    if (block.mix >= 0) {
        // The longest count that fits.
        const Mix &mix = m_source->mixes().mixes[size_t(block.mix)];
        QFont font = painter->font();
        font.setWeight(QFont::Bold);
        painter->save();
        painter->setFont(font);
        painter->setPen(m_ink);
        for (const QString &text : {tr("%1 of %2").arg(mix.yes.size()).arg(mix.days()),
                                    QStringLiteral("%1/%2").arg(mix.yes.size()).arg(mix.days())}) {
            if (painter->fontMetrics().horizontalAdvance(text) <= wide + 2) {
                painter->drawText(QRectF(block.left - 4, 2, wide + 8, firstRow() - 6), Qt::AlignCenter, text);
                break;
            }
        }
        painter->restore();
    }

    // Wide days are squares of their own. Narrow ones with the same answer run together.
    const bool apart = dayWidth >= 9;
    for (size_t r = 0; r < rows.size(); ++r) {
        const double y = firstRow() + double(r) * (rowHeight() + rowGap());
        const auto answerOn = [&](size_t place) {
            const auto it = rows[r].days.find(block.days[place]);
            return it == rows[r].days.end() ? -1 : int(it->second);
        };
        for (size_t first = 0; first < block.days.size();) {
            const int answer = answerOn(first);
            size_t end = first + 1;
            while (!apart && end < block.days.size() && answerOn(end) == answer)
                ++end;
            const double left = block.left + double(first) * dayWidth;
            const double size = double(end - first) * dayWidth - (apart ? 2 : 0);
            if (answer >= 0) {
                painter->setBrush(answer == 0 ? m_noColor : r == 0 ? m_mainColor : m_layerColor);
                const double round = std::min(3.0, size / 3);
                painter->drawRoundedRect(QRectF(left, y, size, rowHeight()), round, round);
            } else if (dayWidth >= 4 || end - first > 3) {
                painter->setBrush(m_muted); // a small mark where nothing was recorded
                painter->drawRect(QRectF(left + size / 2 - 1, y + rowHeight() / 2 - 1, 2, 2));
            }
            first = end;
        }
    }

    const double half = std::clamp(dayWidth * 0.42, 2.2, 6.0);
    for (size_t i = 0; i < block.days.size(); ++i) {
        const double middle = block.left + (double(i) + 0.5) * dayWidth;
        if (m_source->isAgainst(block.days[i])) {
            QPainterPath mark(QPointF(middle, bottom() + 3));
            mark.lineTo(middle + half, bottom() + 12);
            mark.lineTo(middle - half, bottom() + 12);
            painter->fillPath(mark, m_ink);
        }
        if (m_source->pickedDay() && *m_source->pickedDay() == block.days[i]) {
            const double size = std::max(dayWidth, 5.0);
            painter->setPen(QPen(m_pickColor, 2.5));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(QRectF(middle - size / 2, firstRow() - 2, size, bottom() - firstRow() + 4), 3, 3);
            painter->setPen(Qt::NoPen);
        }
    }
}

void YesNoChart::paintDates(QPainter *painter, const Block &block, double dayWidth) const
{
    painter->setPen(m_muted);
    const QFontMetricsF metrics(painter->font());
    const auto count = block.days.size();
    const bool byDay = count <= 62;
    const bool byYear = count > 1100;
    const size_t step = std::max<size_t>(1, count / 5);
    double freeFrom = 0;
    for (size_t i = 0; i < count; ++i) {
        const QDate date = toQt(block.days[i]);
        if (byDay ? i % step != 0 : date.day() != 1 || (byYear && date.month() != 1))
            continue;
        const QString name = byDay ? QLocale().toString(date, QStringLiteral("MMM d"))
            : date.month() == 1    ? QString::number(date.year())
                                   : QLocale().toString(date, QStringLiteral("MMM"));
        const double left = block.left + double(i) * dayWidth;
        const double wide = metrics.horizontalAdvance(name);
        if (left < freeFrom || left + wide > width())
            continue;
        painter->drawText(QPointF(left, bottom() + 28), name);
        freeFrom = left + wide + 8;
    }
}

void YesNoChart::pickAt(double x)
{
    const Layout layout = this->layout();
    double nearest = -1;
    int day = 0;
    for (const Block &block : layout.blocks) {
        const auto last = double(block.days.size()) - 1;
        const double place = std::clamp(std::floor((x - block.left) / std::max(layout.dayWidth, 1e-6)), 0.0, last);
        const double away = std::abs(block.left + (place + 0.5) * layout.dayWidth - x);
        if (nearest < 0 || away < nearest) {
            nearest = away;
            day = block.days[size_t(place)].number();
        }
    }
    if (nearest >= 0)
        m_source->pickDay(day);
}

void YesNoChart::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    pickAt(event->position().x());
}

void YesNoChart::mouseMoveEvent(QMouseEvent *event)
{
    pickAt(event->position().x());
}

void YesNoChart::keyPressEvent(QKeyEvent *event)
{
    std::vector<Day> days; // from left to right
    for (const Block &block : layout().blocks)
        days.insert(days.end(), block.days.begin(), block.days.end());
    const bool back = event->key() == Qt::Key_Left;
    if (days.empty() || (!back && event->key() != Qt::Key_Right)) {
        event->ignore();
        return;
    }
    const auto picked = m_source->pickedDay();
    const auto it = picked ? std::find(days.begin(), days.end(), *picked) : days.end();
    if (it == days.end())
        m_source->pickDay((back ? days.back() : days.front()).number());
    else if (back ? it != days.begin() : it + 1 != days.end())
        m_source->pickDay((back ? it - 1 : it + 1)->number());
}
