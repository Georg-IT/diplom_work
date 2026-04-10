#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QInputDialog>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <memory>
#include <vector>
#include <QtWidgets/QMenu>
#include <QtGui/QPolygonF>
#include <QtCore/QRectF>
#include <QtCore/QFutureWatcher>
#include <QtWidgets/QProgressDialog>
#include "bathymetry_grid.h"
#include "wind_data.h"
#include "emodnet_downloader.h"

class MapWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();
private slots:
    void onSelectWindFile();               
    void onRunAlgorithm();                
    void onLogMessage(const QString& msg);
    void onPathFound(const QPolygonF& route);
    void onSelectionChanged(const QRectF& geoRect);
    void onMouseMoved(const QPointF& geo);
    void onMouseClicked(const QPointF& geo);
    void onLoadBathymetryFile();           
    void onLoadStandardArea();             
    void onLoadCustomBbox();               
private:
    void downloadBathymetry(const QString& bbox, const QString& outputDir);
    MapWidget* mapWidget;
    std::shared_ptr<BathymetryGrid> grid;
    std::vector<WindPoint> windData;
    QRectF m_selectedArea;
    std::unique_ptr<EMODnetDownloader> m_downloader;
    void loadBathymetryFromFile(const QString& filePath);
    void loadBathymetryFromBbox(const QString& bbox, const QString& outputDir);
    QStringList standardAreas() const;
    void loadBathymetryWithProgress(const QString& filePath);
};

#endif