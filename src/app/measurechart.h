// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "appmodel.h"
#include "series.h"

#include <QColor>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

// Basset Hound's own chart of the main measure, drawn with QPainter: a dot for
// each day and a line. Mood sits on its seven named levels, and any other number
// has a plain scale. Daylight, when it is on, gets a strip of its own below with
// its own scale. Touch, hover or use the left and right arrow keys to read a
// day.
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
    Q_PROPERTY(QColor daylight MEMBER m_daylight NOTIFY styleChanged)
    Q_PROPERTY(QString heading READ heading NOTIFY readingChanged)
    Q_PROPERTY(QString detail READ detail NOTIFY readingChanged)
    Q_PROPERTY(QString key READ key NOTIFY readingChanged)

public:
    explicit MeasureChart(QQuickItem *parent = nullptr);

    AppModel *source() const { return m_source; }
    void setSource(AppModel *source);
    int days() const { return m_days; }
    void setDays(int days);

    QString heading() const;
    QString detail() const;
    QString key() const;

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
    void readSource();
    void setRange();

    qsizetype count() const { return qsizetype(m_series.values.size()); }
    std::optional<double> valueAt(qsizetype day) const { return m_series.values[size_t(day)]; }
    QDate dateAt(qsizetype day) const;
    bool isNarrow() const { return width() < 560; }
    bool isSmoothed() const;
    QRectF plotArea() const;
    QRectF daylightArea() const;
    double xOf(qsizetype day) const;
    double yOf(double value) const; // a mood level or a number
    double dotValue(double value) const;
    QColor dotColor(double value) const;
    QString words(double value, bool exact) const;
    void select(qsizetype day);
    void selectAt(double x);

    void paintLevels(QPainter *painter) const;
    void paintNumbers(QPainter *painter) const;
    void paintDates(QPainter *painter) const;
    void paintDays(QPainter *painter) const;
    void paintDaylight(QPainter *painter) const;
    void paintSelection(QPainter *painter) const;

    AppModel *m_source = nullptr;
    int m_days = 182;

    bool m_isMood = true;
    QString m_unit;
    basset::Series m_all; // everything recorded
    basset::Series m_allTrend;
    int m_gap = 1;

    basset::Series m_series; // the days on the chart
    basset::Series m_trend;
    std::vector<double> m_light; // hours of daylight on those days, if shown
    double m_leastLight = 0; // the ends of its scale
    double m_mostLight = 24;
    double m_bottom = 0; // the scale, when the measure is not mood
    double m_top = 1;
    double m_step = 1;
    qsizetype m_selected = -1; // -1 when no day is selected

    QColor m_ink = Qt::black;
    QColor m_muted = Qt::darkGray;
    QColor m_gridLine = Qt::lightGray;
    QColor m_pleasant = Qt::red;
    QColor m_unpleasant = Qt::blue;
    QColor m_daylight = Qt::darkGreen;
};
