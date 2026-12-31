// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

// A tiny line without a scale, to recognize a data set by.
class Sketch : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    // From 0 at the bottom to 1 at the top, evenly spaced.
    Q_PROPERTY(QVariantList values MEMBER m_values NOTIFY changed)
    Q_PROPERTY(QColor ink MEMBER m_ink NOTIFY changed)

public:
    explicit Sketch(QQuickItem *parent = nullptr);
    void paint(QPainter *painter) override;

signals:
    void changed();

private:
    QVariantList m_values;
    QColor m_ink = Qt::gray;
};
