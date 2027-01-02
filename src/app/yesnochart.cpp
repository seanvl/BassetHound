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

static constexpr double EnoughForNames = 88; // for "Less cloudy" in two lines

// Dark or white, whichever stands out more.
static QColor readableOn(const QColor &back)
{
    const auto linear = [](double part) { return part <= 0.04045 ? part / 12.92 : std::pow((part + 0.055) / 1.055, 2.4); };
    const double light = 0.2126 * linear(back.redF()) + 0.7152 * linear(back.greenF()) + 0.0722 * linear(back.blueF());
    return light > 0.19 ? QColor(0x16, 0x13, 0x1c) : QColor(Qt::white);
}

YesNoChart::YesNoChart(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    connect(this, &YesNoChart::styleChanged, this, [this] {
        emit arranged();
        update();
    });
    connect(this, &QQuickItem::widthChanged, this, &YesNoChart::arranged);
}

void YesNoChart::setSource(YesNoModel *source)
{
    if (source == m_source)
        return;
    if (m_source)
        m_source->disconnect(this);
    m_source = source;
    if (m_source) {
        connect(m_source, &YesNoModel::changed, this, [this] {
            emit arranged();
            update();
        });
        connect(m_source, &YesNoModel::picked, this, [this] { update(); });
    }
    emit sourceChanged();
    emit arranged();
    update();
}

double YesNoChart::topOf(size_t row) const
{
    return firstRow() + (row == 0 ? 0 : m_mainHeight + rowGap() + double(row - 1) * (m_rowHeight + rowGap()));
}

double YesNoChart::bottom() const
{
    const size_t last = m_source->rows().empty() ? 0 : m_source->rows().size() - 1;
    return topOf(last) + heightOf(last);
}

double YesNoChart::neededHeight() const
{
    return m_source ? bottom() + (m_source->isGrouped() ? 6 : 34) : 0;
}

static double gapFor(size_t count)
{
    return count > 8 ? 4 : 12;
}

// Wider with more days, but never so narrow that the names don't fit, if there is room.
std::vector<YesNoChart::Block> YesNoChart::blocks() const
{
    std::vector<Block> blocks;
    if (!m_source || m_source->mixes().mixes.empty())
        return blocks;
    const auto &mixes = m_source->mixes().mixes;
    const double gap = gapFor(mixes.size());
    const double room = std::max(0.0, width() - gap * double(mixes.size() - 1));
    const double least = std::min(EnoughForNames, room / double(mixes.size()));
    // What is left after every narrow one got the least is shared by the others.
    std::vector<bool> isNarrow(mixes.size());
    double shared = room;
    double days = 0;
    for (const Mix &mix : mixes)
        days += double(mix.days());
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < mixes.size(); ++i) {
            if (!isNarrow[i] && days > 0 && shared * double(mixes[i].days()) / days < least) {
                isNarrow[i] = again = true;
                shared -= least;
                days -= double(mixes[i].days());
            }
        }
    }
    double left = 0;
    for (size_t i = 0; i < mixes.size(); ++i) {
        const double wide = isNarrow[i] ? least : shared * double(mixes[i].days()) / days;
        blocks.push_back({left, wide});
        left += wide + gap;
    }
    return blocks;
}

bool YesNoChart::isCrowded() const
{
    const auto blocks = this->blocks();
    return std::any_of(blocks.begin(), blocks.end(), [](const Block &block) { return block.width < EnoughForNames - 1; });
}

bool YesNoChart::isCrowdedAt(double width) const
{
    const size_t count = m_source ? m_source->mixes().mixes.size() : 0;
    return count > 0 && (width - gapFor(count) * double(count - 1)) / double(count) < EnoughForNames - 1;
}

double YesNoChart::dayWidth() const
{
    return width() / double(m_source->to().number() - m_source->from().number() + 1);
}

void YesNoChart::paint(QPainter *painter)
{
    if (!m_source || m_source->rows().empty())
        return;
    QFont font;
    font.setPixelSize(13);
    painter->setFont(font);
    if (m_source->rows()[0].days.empty() || (m_source->isGrouped() && m_source->mixes().mixes.empty())) {
        painter->setPen(m_muted);
        painter->drawText(boundingRect(), Qt::AlignCenter | Qt::TextWordWrap, tr("No day has everything recorded"));
        return;
    }
    if (m_source->isGrouped()) {
        const auto blocks = this->blocks();
        for (size_t i = 0; i < blocks.size(); ++i)
            paintGroup(painter, blocks[i], int(i));
        return;
    }
    paintByDate(painter);
    paintDates(painter);
}

void YesNoChart::paintGroup(QPainter *painter, const Block &block, int index) const
{
    const Mix &mix = m_source->mixes().mixes[size_t(index)];
    painter->setPen(Qt::NoPen);
    if (index == m_source->pickedMix()) {
        painter->setBrush(m_pickedBack);
        painter->drawRoundedRect(QRectF(block.left - 4, 0, block.width + 8, bottom() + 5), 8, 8);
    }
    paintHeading(painter, block, mix);
    painter->setPen(Qt::NoPen);

    const auto fill = [&](double left, double wide, size_t row, const QColor &color) {
        const double round = std::min(6.0, wide / 3);
        painter->setBrush(color);
        painter->drawRoundedRect(QRectF(block.left + left, topOf(row), wide, heightOf(row)), round, round);
    };
    const double apart = mix.yes.empty() || mix.no.empty() ? 0 : 2;
    const double yes = (block.width - apart) * mix.share();
    if (!mix.yes.empty())
        fill(0, yes, 0, m_mainColor);
    if (!mix.no.empty())
        fill(yes + apart, block.width - apart - yes, 0, m_mainNoColor);
    for (size_t i = 0; i < mix.answers.size(); ++i)
        fill(0, block.width, i + 1, mix.answers[i] ? m_layerColor : m_layerNoColor);
    paintNames(painter, block, mix);
}

int YesNoChart::lineSize(const QFont &font, const std::vector<Block> &blocks) const
{
    for (const int size : {18, 16}) {
        QFont bold = font;
        bold.setWeight(QFont::Bold);
        bold.setPixelSize(size);
        const QFontMetricsF metrics(bold);
        bool fits = false;
        for (size_t i = 0; i < blocks.size(); ++i) {
            if (blocks[i].width < EnoughForNames + 1)
                continue;
            fits = metrics.horizontalAdvance(m_source->shareOfDays(m_source->mixes().mixes[i])) <= blocks[i].width;
            if (!fits)
                break;
        }
        if (fits)
            return size;
    }
    return 0;
}

void YesNoChart::paintHeading(QPainter *painter, const Block &block, const Mix &mix) const
{
    const auto draw = [&](const QStringList &texts, QFont::Weight weight, int size, const QColor &color, double y) {
        QFont font = painter->font();
        font.setWeight(weight);
        font.setPixelSize(size);
        painter->setFont(font);
        painter->setPen(color);
        for (const QString &text : texts) {
            if (painter->fontMetrics().horizontalAdvance(text) <= block.width + 2) {
                painter->drawText(QRectF(block.left - 4, y, block.width + 8, 24), Qt::AlignCenter, text);
                return true;
            }
        }
        return false;
    };
    const bool isFew = YesNoModel::isFew(mix.days());
    painter->save();
    const int size = block.width < EnoughForNames + 1 ? 0 : lineSize(painter->font(), blocks());
    // Closer to the bar when there is nothing below it.
    if (size > 0 && draw({m_source->shareOfDays(mix)}, QFont::Bold, size, m_ink, isFew ? 1 : 14)) {
        if (isFew)
            draw({tr("few days")}, QFont::Normal, 14, m_muted, 22);
        painter->restore();
        return;
    }
    if (draw({m_source->shareOf(mix, true)}, QFont::Bold, 18, m_ink, 1)
        || draw({m_source->shareOf(mix, true), m_source->shareOf(mix, false)}, QFont::Bold, 15, m_ink, 1))
        draw({isFew ? YesNoModel::daysText(mix.days()) : tr("of %1 days").arg(mix.days()),
              mix.days() == 1 ? tr("1 day") : tr("%1 days").arg(mix.days()), QString::number(mix.days())},
             QFont::Normal, 14, m_muted, 22);
    painter->restore();
}

void YesNoChart::paintNames(QPainter *painter, const Block &block, const Mix &mix) const
{
    painter->save();
    QFont font = painter->font();
    font.setWeight(QFont::DemiBold);
    for (size_t i = 0; i < mix.answers.size(); ++i) {
        const QRectF box(block.left + 6, topOf(i + 1), block.width - 12, heightOf(i + 1));
        const QString name = m_source->sideName(i + 1, mix.answers[i]);
        const int how = Qt::AlignCenter | Qt::TextWordWrap;
        painter->setPen(readableOn(mix.answers[i] ? m_layerColor : m_layerNoColor));
        bool isThere = false;
        for (const int size : {16, 14, 13}) {
            font.setPixelSize(size);
            painter->setFont(font);
            const QRectF needed = painter->fontMetrics().boundingRect(QRect(0, 0, int(box.width()), 1000), how, name);
            if (box.width() < 20 || needed.width() > box.width() || needed.height() > box.height() - 4)
                continue;
            painter->drawText(box, how, name);
            isThere = true;
            break;
        }
        // The start of a name says more than an empty box. The list below has all of it.
        if (!isThere && box.width() >= 60)
            painter->drawText(box, Qt::AlignCenter, painter->fontMetrics().elidedText(name, Qt::ElideRight, int(box.width())));
    }
    painter->restore();
}

void YesNoChart::paintByDate(QPainter *painter) const
{
    const double dayWidth = this->dayWidth();
    const auto &rows = m_source->rows();
    const int first = m_source->from().number();
    const int count = m_source->to().number() - first + 1;
    painter->setPen(Qt::NoPen);
    // Wide days are squares of their own. Narrow ones with the same answer run together.
    const bool apart = dayWidth >= 9;
    for (size_t r = 0; r < rows.size(); ++r) {
        const double y = topOf(r);
        const double high = heightOf(r);
        const auto answerOn = [&](int place) {
            const auto it = rows[r].days.find(Day(first + place));
            return it == rows[r].days.end() ? -1 : int(it->second);
        };
        for (int from = 0; from < count;) {
            const int answer = answerOn(from);
            int end = from + 1;
            while (!apart && end < count && answerOn(end) == answer)
                ++end;
            const double left = from * dayWidth;
            const double size = (end - from) * dayWidth - (apart ? 2 : 0);
            if (answer >= 0) {
                painter->setBrush(r == 0 ? (answer ? m_mainColor : m_mainNoColor) : answer ? m_layerColor : m_layerNoColor);
                const double round = std::min(3.0, size / 3);
                painter->drawRoundedRect(QRectF(left, y, size, high), round, round);
            } else if (dayWidth >= 4 || end - from > 3) {
                painter->setBrush(m_muted); // a small mark where nothing was recorded
                painter->drawRect(QRectF(left + size / 2 - 1, y + high / 2 - 1, 2, 2));
            }
            from = end;
        }
    }
    const double half = std::clamp(dayWidth * 0.42, 2.2, 6.0);
    for (int i = 0; i < count; ++i) {
        const Day day(first + i);
        const double middle = (i + 0.5) * dayWidth;
        if (m_source->isAgainst(day)) {
            QPainterPath mark(QPointF(middle, bottom() + 3));
            mark.lineTo(middle + half, bottom() + 12);
            mark.lineTo(middle - half, bottom() + 12);
            painter->fillPath(mark, m_ink);
        }
        if (m_source->pickedDay() && *m_source->pickedDay() == day) {
            const double size = std::max(dayWidth, 5.0);
            painter->setPen(QPen(m_pickColor, 2.5));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(QRectF(middle - size / 2, firstRow() - 2, size, bottom() - firstRow() + 4), 3, 3);
            painter->setPen(Qt::NoPen);
        }
    }
}

void YesNoChart::paintDates(QPainter *painter) const
{
    painter->setPen(m_muted);
    const QFontMetricsF metrics(painter->font());
    const double dayWidth = this->dayWidth();
    const int first = m_source->from().number();
    const int count = m_source->to().number() - first + 1;
    const bool byDay = count <= 62;
    const bool byYear = count > 1100;
    const int step = std::max(1, count / 5);
    double freeFrom = 0;
    for (int i = 0; i < count; ++i) {
        const QDate date = toQt(Day(first + i));
        if (byDay ? i % step != 0 : date.day() != 1 || (byYear && date.month() != 1))
            continue;
        const QString name = byDay ? QLocale().toString(date, QStringLiteral("MMM d"))
            : date.month() == 1    ? QString::number(date.year())
                                   : QLocale().toString(date, QStringLiteral("MMM"));
        const double left = i * dayWidth;
        const double wide = metrics.horizontalAdvance(name);
        if (left < freeFrom || left + wide > width())
            continue;
        painter->drawText(QPointF(left, bottom() + 28), name);
        freeFrom = left + wide + 8;
    }
}

// A tap on a group shows its days, and another one hides them. By date, it is the day itself.
void YesNoChart::pickAt(double x, bool isNew)
{
    if (!m_source || m_source->rows().empty() || m_source->rows()[0].days.empty())
        return;
    if (!m_source->isGrouped()) {
        const int last = m_source->to().number();
        const int first = m_source->from().number();
        m_source->pickDay(std::clamp(first + int(std::floor(x / std::max(dayWidth(), 1e-6))), first, last));
        return;
    }
    if (!isNew)
        return;
    const auto blocks = this->blocks();
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (x >= blocks[i].left - 6 && x <= blocks[i].left + blocks[i].width + 6) {
            m_source->pickMix(int(i));
            return;
        }
    }
}

void YesNoChart::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    pickAt(event->position().x(), true);
}

void YesNoChart::mouseMoveEvent(QMouseEvent *event)
{
    pickAt(event->position().x(), false);
}

void YesNoChart::keyPressEvent(QKeyEvent *event)
{
    const bool back = event->key() == Qt::Key_Left;
    if (!m_source || m_source->rows().empty() || m_source->rows()[0].days.empty() || (!back && event->key() != Qt::Key_Right)) {
        event->ignore();
        return;
    }
    if (m_source->isGrouped()) {
        const int last = int(m_source->mixes().mixes.size()) - 1;
        const int now = m_source->pickedMix();
        const int next = now < 0 ? (back ? last : 0) : std::clamp(now + (back ? -1 : 1), 0, last);
        if (next != now)
            m_source->pickMix(next);
        return;
    }
    const int first = m_source->from().number();
    const int last = m_source->to().number();
    const auto picked = m_source->pickedDay();
    m_source->pickDay(!picked ? (back ? last : first) : std::clamp(picked->number() + (back ? -1 : 1), first, last));
}
