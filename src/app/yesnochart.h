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
    Q_PROPERTY(double rowGap READ rowGap CONSTANT)
    // The first row can be higher than the others.
    Q_PROPERTY(double mainHeight MEMBER m_mainHeight NOTIFY styleChanged)
    Q_PROPERTY(double rowHeight MEMBER m_rowHeight NOTIFY styleChanged)
    // Where the last row ends, and how much height the chart needs.
    Q_PROPERTY(double neededHeight READ neededHeight NOTIFY arranged)
    // Whether the groups are too narrow for the names of their sides.
    Q_PROPERTY(bool isCrowded READ isCrowded NOTIFY arranged)

public:
    explicit YesNoChart(QQuickItem *parent = nullptr);

    YesNoModel *source() const { return m_source; }
    void setSource(YesNoModel *source);
    double firstRow() const { return m_source && m_source->isGrouped() ? 48 : 4; }
    static double rowGap() { return 6; }
    double neededHeight() const;
    bool isCrowded() const;
    // The same for another width, before the chart has it.
    Q_INVOKABLE bool isCrowdedAt(double width) const;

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
    // The days of one mix.
    struct Block
    {
        double left = 0;
        double width = 0;
    };
    std::vector<Block> blocks() const; // one for each mix
    double dayWidth() const; // by date
    double topOf(size_t row) const;
    double heightOf(size_t row) const { return row == 0 ? m_mainHeight : m_rowHeight; }
    double bottom() const; // of the last row
    void paintGroup(QPainter *painter, const Block &block, int mix) const;
    // The size for the share and its days in one line, if that fits wherever a group is not at its
    // narrowest, so that the wide ones all look the same. Otherwise 0.
    int lineSize(const QFont &font, const std::vector<Block> &blocks) const;
    void paintHeading(QPainter *painter, const Block &block, const basset::Mix &mix) const;
    void paintNames(QPainter *painter, const Block &block, const basset::Mix &mix) const;
    void paintByDate(QPainter *painter) const;
    void paintDates(QPainter *painter) const;
    void pickAt(double x, bool isNew);

    YesNoModel *m_source = nullptr;
    double m_mainHeight = 64;
    double m_rowHeight = 52;
    QColor m_ink = Qt::black;
    QColor m_muted = Qt::darkGray;
    QColor m_mainColor = Qt::red;
    QColor m_mainNoColor = Qt::blue;
    QColor m_layerColor = Qt::darkGreen;
    QColor m_layerNoColor = Qt::darkYellow;
    QColor m_pickColor = Qt::blue;
    QColor m_pickedBack = Qt::lightGray;
};
