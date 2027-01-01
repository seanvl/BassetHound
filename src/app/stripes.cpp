// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "stripes.h"

#include <QPainter>
#include <QPainterPath>

Stripes::Stripes(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &Stripes::changed, this, [this] { update(); });
}

void Stripes::paint(QPainter *painter)
{
    constexpr double Apart = 8;
    const QRectF area = boundingRect().adjusted(1, 1, -1, -1);
    QPainterPath shape;
    const double corner = m_striped ? 4 : 7;
    shape.addRoundedRect(area, corner, corner);
    painter->setClipPath(shape);
    painter->setPen(QPen(m_ink, 2));
    for (double x = area.left() - area.height(); m_striped && x < area.right(); x += Apart)
        painter->drawLine(QPointF(x, area.bottom()), QPointF(x + area.height(), area.top()));
    painter->setClipping(false);
    painter->setPen(QPen(m_ink, 1.5, Qt::DashLine));
    painter->drawPath(shape);
}
