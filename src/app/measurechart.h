// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "appmodel.h"
#include "chartlayer.h"
#include "series.h"

#include <QColor>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

// Basset Hound's own chart of the main measure, drawn with QPainter: a line, and
// a dot for each day if the user wants them. Mood sits on its seven named levels, and any other number
// has a plain scale. The user's own groups of moods get a line each. Each layer gets a strip of its own below, with its own scale.
// Touch, hover or use the left and right arrow keys to read a day.
class MeasureChart : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(AppModel *source READ source WRITE setSource NOTIFY sourceChanged)
    // How many days to show, ending on the last one recorded. 0 shows them all.
    Q_PROPERTY(int days READ days WRITE setDays NOTIFY readingChanged)
    Q_PROPERTY(QColor ink MEMBER m_ink NOTIFY styleChanged)
    Q_PROPERTY(QColor muted MEMBER m_muted NOTIFY styleChanged)
    Q_PROPERTY(QColor gridLine MEMBER m_gridLine NOTIFY styleChanged)
    Q_PROPERTY(QColor pleasant MEMBER m_pleasant NOTIFY styleChanged)
    Q_PROPERTY(QColor unpleasant MEMBER m_unpleasant NOTIFY styleChanged)
    Q_PROPERTY(QColor layerColor MEMBER m_layerColor NOTIFY styleChanged)
    // Levels of mood that are higher or lower than any on the chart get only a thin strip,
    // and the others the height of a level.
    Q_PROPERTY(bool compact READ isCompact WRITE setCompact NOTIFY readingChanged)
    Q_PROPERTY(bool canSqueeze READ canSqueeze NOTIFY readingChanged) // whether there are any
    Q_PROPERTY(double levelHeight READ levelHeight WRITE setLevelHeight NOTIFY readingChanged)
    // How much height the chart needs, with its layers and dates.
    Q_PROPERTY(double neededHeight READ neededHeight NOTIFY readingChanged)
    // How much of that the layers add.
    Q_PROPERTY(double layersHeight READ layersHeight NOTIFY readingChanged)
    Q_PROPERTY(QString heading READ heading NOTIFY readingChanged)
    Q_PROPERTY(QString detail READ detail NOTIFY readingChanged)
    // The same for a screen reader, with the figures that are written on the strips.
    Q_PROPERTY(QString spoken READ spoken NOTIFY readingChanged)
    Q_PROPERTY(QString key READ key NOTIFY readingChanged)
    // What the marks on this chart mean, and what is not on it. Empty when there are none.
    Q_PROPERTY(QString marks READ marks NOTIFY readingChanged)
    // Where the days are, for what is shown under the chart, and the place of the selected
    // day, or -1.
    Q_PROPERTY(double plotLeft READ plotLeft NOTIFY readingChanged)
    Q_PROPERTY(double selectedAt READ selectedAt NOTIFY readingChanged)

public:
    explicit MeasureChart(QQuickItem *parent = nullptr);

    AppModel *source() const { return m_source; }
    void setSource(AppModel *source);
    int days() const { return m_days; }
    void setDays(int days);

    QString heading() const;
    QString detail() const;
    QString spoken() const;
    QString key() const;
    QString marks() const;
    double plotLeft() const { return plotArea().left(); }
    double selectedAt() const { return m_selected >= 0 ? xOf(m_selected) : -1; }
    double layersHeight() const;
    bool isCompact() const { return m_compact; }
    void setCompact(bool compact);
    bool canSqueeze() const;
    double levelHeight() const { return m_levelHeight; }
    void setLevelHeight(double height);
    double neededHeight() const;

    void paint(QPainter *painter) override;

signals:
    void sourceChanged();
    void styleChanged();
    void readingChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    struct Strip
    {
        ChartLayer layer;
        std::vector<std::optional<double>> values; // one for each day on the chart
        std::vector<std::optional<double>> line; // the same, or their 7-day average
        bool smoothed = false; // whether it is the average
        double bottom = 0; // the ends of its scale
        double top = 1;
        qsizetype waitingFrom = -1; // the days from here on are not in yet
    };

    void readSource();
    Strip stripFor(ChartLayer layer) const;
    void setRange();

    qsizetype count() const { return qsizetype(m_series.values.size()); }
    std::optional<double> valueAt(qsizetype day) const { return m_series.values[size_t(day)]; }
    QDate dateAt(qsizetype day) const;
    bool isNarrow() const { return width() < 560; }
    bool isSmoothed() const;
    QRectF plotArea() const;
    QRectF stripArea(size_t strip) const;
    QString stripText(const Strip &strip, qsizetype day) const;
    double xOf(qsizetype day) const;
    // The part of the chart that a span of days takes up, if any of it is on the chart.
    std::optional<std::pair<double, double>> placeOf(const basset::DoseSpan &span) const;
    bool isSqueezed(int level) const;
    double yOf(double value) const; // a mood level or a number
    size_t groupAt(double value) const; // its place in m_groups
    double dotValue(double value) const;
    QColor dotColor(double value) const;
    QString words(double value, bool exact) const;
    void select(qsizetype day);
    void selectAt(double x);

    void paintLevels(QPainter *painter) const;
    void paintSqueezed(QPainter *painter) const;
    void paintGroups(QPainter *painter) const;
    void paintNumbers(QPainter *painter) const;
    void paintDates(QPainter *painter) const;
    void paintDays(QPainter *painter) const;
    void paintStrip(QPainter *painter, size_t strip) const;
    void paintStripName(QPainter *painter, const Strip &strip, const QRectF &area) const;
    void paintLine(QPainter *painter, const Strip &strip, const QRectF &area) const;
    void paintYesNo(QPainter *painter, const Strip &strip, const QRectF &area) const;
    void paintDoses(QPainter *painter, const Strip &strip, const QRectF &area) const;
    // Behind the main measure: how long each dose was taken, and skipped doses.
    void paintDosesBehind(QPainter *painter) const;
    void paintWords(QPainter *painter, const Strip &strip, const QRectF &area) const;
    void paintSelection(QPainter *painter) const;

    AppModel *m_source = nullptr;
    int m_days = 182;
    bool m_compact = false;
    double m_levelHeight = 44;
    int m_lowest = -3; // the levels of mood on the chart, and always Neutral
    int m_highest = 3;

    bool m_isMood = true;
    // Each day is 100 or 0, so the line is how many of the days around it were yes.
    bool m_isYesNo = false;
    ChartLayer m_answers; // the words for yes and no
    // Each day is the place of its group, where the worst one is 0. Empty for any other view.
    std::vector<basset::MoodGroup> m_groups;
    int m_ungrouped = 0; // days with only a yes or no, which are in no group
    QString m_unit;
    basset::Series m_all; // everything recorded
    basset::Series m_allTrend;
    int m_gap = 1;

    basset::Series m_series; // the days on the chart
    basset::Series m_trend;
    std::vector<Strip> m_strips; // from top to bottom
    double m_bottom = 0; // the scale, when the measure is not mood
    double m_top = 1;
    double m_step = 1;
    qsizetype m_selected = -1; // -1 when no day is selected

    QColor m_ink = Qt::black;
    QColor m_muted = Qt::darkGray;
    QColor m_gridLine = Qt::lightGray;
    QColor m_pleasant = Qt::red;
    QColor m_unpleasant = Qt::blue;
    QColor m_layerColor = Qt::darkGreen;
};
