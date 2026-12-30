#ifndef MAPWIDGET_H
#define MAPWIDGET_H

#include <QtWidgets/QWidget>
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtGui/QPolygonF>
#include <memory>
#include "bathymetry_grid.h"

class MapWidget : public QWidget
{
    Q_OBJECT
public:
    explicit MapWidget(QWidget* parent = nullptr);
    void setGrid(std::shared_ptr<BathymetryGrid> grid);
    void setRoute(const QPolygonF& route);
    QPointF startPoint() const { return m_startPoint; }
    QPointF endPoint() const { return m_endPoint; }
    QRectF selectionRect() const { return m_selectionRect; }
    bool hasGrid() const { return m_grid != nullptr; }

signals:
    void log(const QString& message);
    void pathFound(const QPolygonF& route);
    void selectionChanged(const QRectF& geoRect);
    void mouseMoved(const QPointF& geo);
    void mouseClicked(const QPointF& geo);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void updateCachedImage();
    void updateDownsampleStep();
    void drawSelection(QPainter& painter);
    void drawPoints(QPainter& painter);
    void drawRoute(QPainter& painter);

    std::shared_ptr<BathymetryGrid> m_grid;
    QPointF m_startPoint;
    QPointF m_endPoint;
    QRectF m_selectionRect;
    bool m_selecting;
    QPointF m_selectionStart;
    QPolygonF m_route;

    QPixmap m_cachedImage;
    bool m_cacheValid;
    int m_downsampleStep;

    QPointF pixelToGeo(const QPoint& pixel) const;
    QPoint geoToPixel(const QPointF& geo) const;
};

#endif