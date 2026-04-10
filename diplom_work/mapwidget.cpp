#include "mapwidget.h"
#include "bathymetry_grid.h"
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtCore/QDebug>
#include <cmath>

MapWidget::MapWidget(QWidget* parent)
    : QWidget(parent)
    , m_grid(nullptr)
    , m_selecting(false)
{
    setMouseTracking(true);
    setMinimumSize(400, 300);
}

void MapWidget::setGrid(std::shared_ptr<BathymetryGrid> grid)
{
    m_grid = grid;
    m_startPoint = QPointF();
    m_endPoint = QPointF();
    m_selectionRect = QRectF();
    m_route = QPolygonF();
    update();
}

void MapWidget::setRoute(const QPolygonF& route)
{
    m_route = route;
    update();
}

void MapWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    if (m_grid)
    {
        int latCount = static_cast<int>(m_grid->GetLatitudeCount());
        int lonCount = static_cast<int>(m_grid->GetLongitudeCount());
        double cellW = width() / double(lonCount);
        double cellH = height() / double(latCount);
        for (int i = 0; i < latCount; ++i)
        {
            double y = i * cellH;
            int latIdx = latCount - 1 - i; 
            for (int j = 0; j < lonCount; ++j)
            {
                double x = j * cellW;
                double depth = m_grid->GetDepthAtIndices(latIdx, j);
                QRectF cell(x, y, cellW, cellH);
                if (depth < 0)
                    painter.fillRect(cell, Qt::blue);
                else
                    painter.fillRect(cell, QColor(139, 69, 19));
            }
        }
    }
    else
    {
        painter.fillRect(rect(), Qt::lightGray);
    }
    drawSelection(painter);
    drawPoints(painter);
    drawRoute(painter);
}

void MapWidget::drawSelection(QPainter& painter)
{
    if (!m_selectionRect.isNull()) {
        painter.setPen(QPen(Qt::white, 2, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(m_selectionRect);
    }
}

void MapWidget::drawPoints(QPainter& painter)
{
    painter.setPen(Qt::NoPen);
    if (!m_startPoint.isNull()) {
        QPoint p = geoToPixel(m_startPoint);
        painter.setBrush(Qt::white);
        painter.drawEllipse(p, 4, 4);
    }
    if (!m_endPoint.isNull()) {
        QPoint p = geoToPixel(m_endPoint);
        painter.setBrush(QColor(0, 255, 0));
        painter.drawEllipse(p, 4, 4);
    }
}

void MapWidget::drawRoute(QPainter& painter)
{
    if (m_route.isEmpty()) return;
    QPolygonF screenPoints;
    for (const QPointF& pt : m_route) {
        screenPoints << geoToPixel(pt);
    }
    painter.setPen(QPen(Qt::green, 3)); 
    painter.drawPolyline(screenPoints);
    painter.setBrush(Qt::green);
    for (const QPointF& pt : m_route) {
        painter.drawEllipse(geoToPixel(pt), 2, 2); 
    }
}

QPointF MapWidget::pixelToGeo(const QPoint& pixel) const
{
    if (!m_grid) return QPointF();
    double lon = m_grid->GetMinLongitude() + (pixel.x() / double(width())) * (m_grid->GetMaxLongitude() - m_grid->GetMinLongitude());
    double lat = m_grid->GetMaxLatitude() - (pixel.y() / double(height())) * (m_grid->GetMaxLatitude() - m_grid->GetMinLatitude());
    return QPointF(lon, lat);
}

QPoint MapWidget::geoToPixel(const QPointF& geo) const
{
    if (!m_grid) return QPoint();
    double x = (geo.x() - m_grid->GetMinLongitude()) / (m_grid->GetMaxLongitude() - m_grid->GetMinLongitude()) * width();
    double y = (m_grid->GetMaxLatitude() - geo.y()) / (m_grid->GetMaxLatitude() - m_grid->GetMinLatitude()) * height();
    return QPoint(static_cast<int>(x), static_cast<int>(y));
}

void MapWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_selecting = true;
        m_selectionStart = event->pos();
        m_selectionRect = QRectF();
        update();
    }
}

void MapWidget::mouseMoveEvent(QMouseEvent* event)
{
    QPointF geo = pixelToGeo(event->pos());
    if (m_grid) {
        emit mouseMoved(geo);   
    }
    if (m_selecting) {
        QRectF rect(m_selectionStart, event->pos());
        m_selectionRect = rect.normalized();
        update();
    }
}

void MapWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_selecting = false;
        if (m_selectionRect.isValid()) {
            QPointF topLeftGeo = pixelToGeo(m_selectionRect.topLeft().toPoint());
            QPointF bottomRightGeo = pixelToGeo(m_selectionRect.bottomRight().toPoint());
            QRectF geoRect(topLeftGeo, bottomRightGeo);
            emit selectionChanged(geoRect);
            m_selectionRect = QRectF();
        }
        else {
            QPointF geo = pixelToGeo(event->pos());
            if (m_startPoint.isNull()) {
                m_startPoint = geo;
                emit log("Стартовая точка: " + QString::number(geo.x()) + ", " + QString::number(geo.y()));
            }
            else if (m_endPoint.isNull()) {
                m_endPoint = geo;
                emit log("Конечная точка: " + QString::number(geo.x()) + ", " + QString::number(geo.y()));
            }
            else {
                m_startPoint = geo;
                m_endPoint = QPointF();
                emit log("Сброшены точки. Новая стартовая: " + QString::number(geo.x()) + ", " + QString::number(geo.y()));
            }
            emit mouseClicked(geo);
        }
        update();
    }
}

void MapWidget::resizeEvent(QResizeEvent* event)
{
    Q_UNUSED(event);
    update(); 
}