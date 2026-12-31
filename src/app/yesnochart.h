// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "yesnomodel.h"

#include <QColor>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

// Draws the rows of YesNoModel: a block in one color for yes and in another for no, either
// with alike days side by side or in order of date. A triangle marks a day that broke
// its pattern. Touch it, or use the left and right arrow keys, to pick a day.
class YesNoChart : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(YesNoModel *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QColor ink MEMBER m_ink NOTIFY styleChanged)
    Q_PROPERTY(QColor muted MEMBER m_muted NOTIFY styleChanged)
    Q_PROPERTY(QColor mainColor MEMBER m_mainColor NOTIFY styleChanged)
    Q_PROPERTY(QColor mainNoColor MEMBER m_mainNoColor NOTIFY styleChanged)
    Q_PROPERTY(QColor layerColor MEMBER m_layerColor NOTIFY styleChanged)
    Q_PROPERTY(QColor layerNoColor MEMBER m_layerNoColor NOTIFY styleChanged)
    Q_PROPERTY(QColor pickColor MEMBER m_pickColor NOTIFY styleChanged)
    Q_PROPERTY(QColor pickedBack MEMBER m_pickedBack NOTIFY styleChanged)
    // Where the rows are, so that their names can be put next to them.
    Q_PROPERTY(double firstRow READ firstRow NOTIFY arranged)
    Q_PROPERTY(double rowHeight READ rowHeight CONSTANT)
    Q_PROPERTY(double rowGap READ rowGap CONSTANT)

public:
    explicit YesNoChart(QQuickItem *parent = nullptr);

    YesNoModel *source() const { return m_source; }
    void setSource(YesNoModel *source);
    double firstRow() const { return m_source && m_source->isGrouped() ? 44 : 6; }
    static double rowHeight() { return 62; }
    static double rowGap() { return 4; }

    void paint(QPainter *painter) override;

signals:
    void sourceChanged();
    void styleChanged();
    void arranged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    // Days next to each other: one mix, or all of them in order of date.
    struct Block
    {
        double left = 0;
        int mix = -1;
        std::vector<basset::Day> days;
    };
    struct Layout
    {
        double dayWidth = 0;
        std::vector<Block> blocks;
    };
    Layout layout() const;
    double bottom() const; // of the last row
    void paintBlock(QPainter *painter, const Block &block, double dayWidth) const;
    void paintHeading(QPainter *painter, const Block &block, double wide) const;
    void paintNames(QPainter *painter, const Block &block, double wide) const;
    void paintDates(QPainter *painter, const Block &block, double dayWidth) const;
    void pickAt(double x);

    YesNoModel *m_source = nullptr;
    QColor m_ink = Qt::black;
    QColor m_muted = Qt::darkGray;
    QColor m_mainColor = Qt::red;
    QColor m_mainNoColor = Qt::blue;
    QColor m_layerColor = Qt::darkGreen;
    QColor m_layerNoColor = Qt::darkYellow;
    QColor m_pickColor = Qt::blue;
    QColor m_pickedBack = Qt::lightGray;
};
