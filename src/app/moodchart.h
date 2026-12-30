// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dailyseries.h"

#include <QColor>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

// Basset Hound's own mood chart, drawn with QPainter: a dot for each day on
// seven named levels, and a line for the 7-day average. Touch, hover or use the
// left and right arrow keys to read a day.
class MoodChart : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QColor ink MEMBER m_ink NOTIFY styleChanged)
    Q_PROPERTY(QColor muted MEMBER m_muted NOTIFY styleChanged)
    Q_PROPERTY(QColor gridLine MEMBER m_gridLine NOTIFY styleChanged)
    Q_PROPERTY(QColor pleasant MEMBER m_pleasant NOTIFY styleChanged)
    Q_PROPERTY(QColor unpleasant MEMBER m_unpleasant NOTIFY styleChanged)
    Q_PROPERTY(QString heading READ heading NOTIFY readingChanged)
    Q_PROPERTY(QString detail READ detail NOTIFY readingChanged)

public:
    explicit MoodChart(QQuickItem *parent = nullptr);

    QString heading() const;
    QString detail() const;

    void paint(QPainter *painter) override;

signals:
    void styleChanged();
    void readingChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    bool isNarrow() const { return width() < 560; }
    QRectF plotArea() const;
    double xOf(qsizetype day) const;
    double yOf(double level) const;
    void select(qsizetype day);
    void selectAt(double x);

    void paintLevels(QPainter *painter) const;
    void paintMonths(QPainter *painter) const;
    void paintDays(QPainter *painter) const;
    void paintSelection(QPainter *painter) const;

    DailySeries m_series;
    QList<std::optional<double>> m_trend;
    qsizetype m_selected = -1; // -1 when no day is selected

    QColor m_ink = Qt::black;
    QColor m_muted = Qt::darkGray;
    QColor m_gridLine = Qt::lightGray;
    QColor m_pleasant = Qt::red;
    QColor m_unpleasant = Qt::blue;
};
