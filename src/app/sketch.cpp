// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "sketch.h"

#include <QPainter>

Sketch::Sketch(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &Sketch::changed, this, [this] { update(); });
}

void Sketch::paint(QPainter *painter)
{
    if (m_values.size() < 2)
        return;
    QPolygonF line;
    for (qsizetype i = 0; i < m_values.size(); ++i)
        line.append(QPointF(1 + double(i) * (width() - 2) / double(m_values.size() - 1),
                            2 + (1 - m_values[i].toDouble()) * (height() - 4)));
    painter->setPen(QPen(m_ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPolyline(line);
}
