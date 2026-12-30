#include "mainwindow.h"
#include "bathymetry_loader.h"
#include "mapwidget.h"
#include "bathymetry_grid.h"
#include "dijkstra_path_finder.h"
#include "emodnet_data_adapter.h"
#include "wind_data.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QInputDialog>
#include <QtCore/QDebug>
#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtWidgets/QProgressDialog>
#include <memory>

static QString lastDownloadDir = QDir::currentPath();

MainWindow::MainWindow(QWidget* parent): QMainWindow(parent), mapWidget(new MapWidget(this)), grid(nullptr), m_downloader(std::make_unique<EMODnetDownloader>())
{
    setWindowTitle("Многокритериальная оптимизация траектории судна");
    resize(1024, 768);
    setCentralWidget(mapWidget);
    QToolBar* toolBar = addToolBar("Инструменты");
    QAction* loadBathymetryAction = new QAction("Загрузить батиметрию", this);
    QMenu* bathyMenu = new QMenu(this);
    bathyMenu->addAction("Выбрать файл...", this, &MainWindow::onLoadBathymetryFile);
    bathyMenu->addAction("Стандартная область...", this, &MainWindow::onLoadStandardArea);
    bathyMenu->addAction("Ввести координаты...", this, &MainWindow::onLoadCustomBbox);
    loadBathymetryAction->setMenu(bathyMenu);
    toolBar->addAction(loadBathymetryAction);
    QAction* selectWindAction = new QAction("Данные ветра", this);
    toolBar->addAction(selectWindAction);
    connect(selectWindAction, &QAction::triggered, this, &MainWindow::onSelectWindFile);
    QAction* runAction = new QAction("Запустить", this);
    toolBar->addAction(runAction);
    connect(runAction, &QAction::triggered, this, &MainWindow::onRunAlgorithm);
    statusBar()->showMessage("Готов");
    connect(mapWidget, &MapWidget::log, this, &MainWindow::onLogMessage);
    connect(mapWidget, &MapWidget::pathFound, this, &MainWindow::onPathFound);
    connect(mapWidget, &MapWidget::selectionChanged, this, &MainWindow::onSelectionChanged);
    connect(mapWidget, &MapWidget::mouseMoved, this, &MainWindow::onMouseMoved);
    connect(mapWidget, &MapWidget::mouseClicked, this, &MainWindow::onMouseClicked);
}

MainWindow::~MainWindow() = default;
void MainWindow::onLoadBathymetryFile()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Выбрать файл батиметрии", "", "CSV Files (*.csv)");
    if (fileName.isEmpty()) return;

    auto* loader = new BathymetryLoader(this);
    auto* progressDialog = new QProgressDialog("Загрузка данных...", "Отмена", 0, 100, this);
    progressDialog->setWindowModality(Qt::WindowModal);
    progressDialog->setMinimumDuration(0);
    progressDialog->show();

    connect(loader, &BathymetryLoader::progress, progressDialog, &QProgressDialog::setValue);
    connect(loader, &BathymetryLoader::progress, progressDialog, [progressDialog](int, const QString& text) {
        progressDialog->setLabelText(text);
        });
    connect(loader, &BathymetryLoader::finished, this, [this, progressDialog, loader](std::shared_ptr<BathymetryGrid> grid) {
        progressDialog->close();
        if (grid) {
            this->grid = grid;                     
            mapWidget->setGrid(grid);
            statusBar()->showMessage("Файл загружен.");
        }
        else {
            QMessageBox::warning(this, "Ошибка", "Не удалось загрузить данные.");
        }
        loader->deleteLater();
        });
    connect(progressDialog, &QProgressDialog::canceled, loader, &BathymetryLoader::deleteLater);

    loader->load(fileName);
}

void MainWindow::loadBathymetryWithProgress(const QString& filePath)
{
    auto* loader = new BathymetryLoader(this);
    auto* progressDialog = new QProgressDialog("Загрузка данных...", "Отмена", 0, 100, this);
    progressDialog->setWindowModality(Qt::WindowModal);
    progressDialog->setMinimumDuration(0);
    progressDialog->show();

    connect(loader, &BathymetryLoader::progress, progressDialog, &QProgressDialog::setValue);
    connect(loader, &BathymetryLoader::progress, progressDialog, [progressDialog](int, const QString& text) {
        progressDialog->setLabelText(text);
        });
    connect(loader, &BathymetryLoader::finished, this, [this, progressDialog, loader](std::shared_ptr<BathymetryGrid> grid) {
        progressDialog->close();
        if (grid) {
            this->grid = grid;                     
            mapWidget->setGrid(grid);
            statusBar()->showMessage("Файл загружен.");
        }
        else {
            QMessageBox::warning(this, "Ошибка", "Не удалось загрузить данные.");
        }
        loader->deleteLater();
        });
    connect(progressDialog, &QProgressDialog::canceled, loader, &BathymetryLoader::deleteLater);

    loader->load(filePath);
}

void MainWindow::downloadBathymetry(const QString& bbox, const QString& outputDir)
{
    QProgressDialog* progressDialog = new QProgressDialog("Подготовка к загрузке...", "Отмена", 0, 100, this);
    progressDialog->setWindowModality(Qt::WindowModal);
    progressDialog->setMinimumDuration(0);
    progressDialog->setAutoClose(false);
    progressDialog->show();
    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    auto future = std::async(std::launch::async, [this, bbox, outputDir, cancelFlag]() {
        return m_downloader->DownloadBathymetryCSV("bathymetry_dtm_2024",
            outputDir.toStdString(),
            bbox.toStdString());
        });
    QObject::connect(m_downloader.get(), &EMODnetDownloader::progress, progressDialog,
        [progressDialog](int percent, const QString& status) {
            progressDialog->setValue(percent);
            progressDialog->setLabelText(status);
        });
    QObject::connect(progressDialog, &QProgressDialog::canceled, this, [cancelFlag, progressDialog]() {
        cancelFlag->store(true);
        progressDialog->close();
        });
    std::thread([this, future = std::move(future), progressDialog]() mutable {
        auto result = future.get();  
        QMetaObject::invokeMethod(this, [this, result, progressDialog]() {
            progressDialog->close();
            if (result.success && !result.file_path.empty()) {
                loadBathymetryWithProgress(QString::fromStdString(result.file_path));
            }
            else if (!result.success && result.error_message != "Отменено пользователем") {
                QMessageBox::warning(this, "Ошибка загрузки",
                    QString("Не удалось скачать батиметрию: %1").arg(QString::fromStdString(result.error_message)));
            }
            progressDialog->deleteLater();
            });
        }).detach();
}
void MainWindow::loadBathymetryFromFile(const QString& filePath)
{
    statusBar()->showMessage("Загрузка данных...");
    auto newGrid = EMODnetDataAdapter::LoadFromCSV(filePath.toStdString());
    if (newGrid) {
        this->grid = newGrid;                     
        mapWidget->setGrid(newGrid);
        statusBar()->showMessage("Файл загружен: " + filePath);
    }
    else {
        QMessageBox::warning(this, "Ошибка", "Не удалось загрузить данные.");
    }
}

void MainWindow::onLoadStandardArea()
{
    QStringList areas = standardAreas();
    bool ok;
    QString area = QInputDialog::getItem(this, "Стандартные области", "Выберите область:", areas, 0, false, &ok);
    if (!ok || area.isEmpty()) return;
    int start = area.indexOf('(');
    int end = area.lastIndexOf(')');
    if (start == -1 || end == -1) {
        QMessageBox::warning(this, "Ошибка", "Не удалось распознать BBOX.");
        return;
    }
    QString bbox = area.mid(start + 1, end - start - 1);
    QString dir = QFileDialog::getExistingDirectory(this, "Выберите папку для сохранения батиметрии", lastDownloadDir);
    if (dir.isEmpty()) return;
    lastDownloadDir = dir;
    downloadBathymetry(bbox, dir);
}

void MainWindow::onLoadCustomBbox()
{
    bool ok;
    QString bbox = QInputDialog::getText(this, "Ввод координат",
        "Введите BBOX в формате: min_lon,min_lat,max_lon,max_lat\nПример: -5,50,5,55",
        QLineEdit::Normal, "", &ok);
    if (!ok || bbox.isEmpty()) return;
    QString dir = QFileDialog::getExistingDirectory(this, "Выберите папку для сохранения батиметрии", lastDownloadDir);
    if (dir.isEmpty()) return;
    lastDownloadDir = dir;
    downloadBathymetry(bbox, dir);
}

QStringList MainWindow::standardAreas() const
{
    return 
    {
        "Северное море (2,51,6,54)",           
        "Балтийское море (14,54,18,57)",       
        "Средиземное море (3,37,9,42)",        
        "Бискайский залив (-4,44,0,47)",       
        "Адриатическое море (14,42,17,44)",    
        "Черное море (30,43,33,45)"            
    };
}

void MainWindow::onSelectWindFile()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Выбрать файл ветра", "", "CSV Files (*.csv)");
    if (fileName.isEmpty()) return;

    statusBar()->showMessage("Загрузка данных ветра...");
    windData = WindDataReader::LoadWindData(fileName.toStdString());
    if (windData.empty()) {
        QMessageBox::warning(this, "Ошибка", "Не удалось загрузить данные ветра.");
        return;
    }
    statusBar()->showMessage(QString("Загружено %1 точек ветра").arg(windData.size()));
    double minLon = 180, maxLon = -180, minLat = 90, maxLat = -90;
    for (const auto& wp : windData) {
        if (wp.longitude < minLon) minLon = wp.longitude;
        if (wp.longitude > maxLon) maxLon = wp.longitude;
        if (wp.latitude < minLat) minLat = wp.latitude;
        if (wp.latitude > maxLat) maxLat = wp.latitude;
    }
    minLon -= 0.5; maxLon += 0.5;
    minLat -= 0.5; maxLat += 0.5;
    QString bbox = QString("%1,%2,%3,%4").arg(minLon).arg(minLat).arg(maxLon).arg(maxLat);
    QString safeBbox = bbox;
    safeBbox.replace(',', '_');
    safeBbox.replace('.', 'd');
    QString expectedFileName = QString("bathymetry_dtm_2024_%1.csv").arg(safeBbox);
    QString expectedPath = QDir(lastDownloadDir).filePath(expectedFileName);
    if (QFile::exists(expectedPath)) {
        QMessageBox::StandardButton reply = QMessageBox::question(this, "Батиметрия",
            QString("Найден файл батиметрии для этой области:\n%1\n\nЗагрузить его?").arg(expectedFileName),
            QMessageBox::Yes | QMessageBox::No);
        if (reply == QMessageBox::Yes) {
            loadBathymetryWithProgress(expectedPath);
            return;
        }
    }
    QMessageBox::StandardButton action = QMessageBox::question(this, "Батиметрия",
        "Файл батиметрии для этой области не найден.\nЧто сделать?",
        QMessageBox::Open | QMessageBox::Save | QMessageBox::Cancel);
    action = (action == QMessageBox::Open) ? QMessageBox::Open : (action == QMessageBox::Save) ? QMessageBox::Save : QMessageBox::Cancel;

    if (action == QMessageBox::Open) {
        QString bathFile = QFileDialog::getOpenFileName(this, "Выбрать файл батиметрии", lastDownloadDir, "CSV Files (*.csv)");
        if (!bathFile.isEmpty()) {
            loadBathymetryWithProgress(bathFile);
        }
    }
    else if (action == QMessageBox::Save) {
        QString dir = QFileDialog::getExistingDirectory(this, "Выберите папку для сохранения батиметрии", lastDownloadDir);
        if (dir.isEmpty()) return;
        lastDownloadDir = dir;
        downloadBathymetry(bbox, dir);
    }
}
void MainWindow::onRunAlgorithm()
{
    if (!grid) {
        QMessageBox::warning(this, "Ошибка", "Сначала загрузите файл батиметрии.");
        return;
    }

    QPointF start = mapWidget->startPoint();
    QPointF end = mapWidget->endPoint();

    if (start.isNull() || end.isNull()) {
        QMessageBox::warning(this, "Ошибка", "Выберите начальную и конечную точки на карте.");
        return;
    }

    qDebug() << "Стартовая точка:" << start.y() << start.x();
    qDebug() << "Конечная точка:" << end.y() << end.x();

    double startDepth = grid->GetDepthAt(start.y(), start.x());
    double endDepth = grid->GetDepthAt(end.y(), end.x());
    if (startDepth >= 0) {
        QMessageBox::warning(this, "Ошибка", "Стартовая точка находится на суше.\nВыберите точку в море.");
        return;
    }
    if (endDepth >= 0) {
        QMessageBox::warning(this, "Ошибка", "Конечная точка находится на суше.\nВыберите точку в море.");
        return;
    }
    if (start == end) {
        QMessageBox::warning(this, "Ошибка", "Начальная и конечная точки совпадают.");
        return;
    }

    qDebug() << "Глубина в стартовой точке:" << startDepth;
    qDebug() << "Глубина в конечной точке:" << endDepth;

    bool ok;
    double w1 = QInputDialog::getDouble(this, "Вес расстояния", "w1 (расстояние):", 1.0, 0.0, 100.0, 2, &ok);
    if (!ok) return;
    double w2 = QInputDialog::getDouble(this, "Вес перепада глубин", "w2 (перепад глубин):", 1.0, 0.0, 100.0, 2, &ok);
    if (!ok) return;
    double w3 = QInputDialog::getDouble(this, "Вес опасности узла", "w3 (опасность узла):", 1.0, 0.0, 100.0, 2, &ok);
    if (!ok) return;
    double w4 = QInputDialog::getDouble(this, "Вес ветра", "w4 (ветер):", 0.0, 0.0, 100.0, 2, &ok);
    if (!ok) return;

    qDebug() << "Веса: w1=" << w1 << ", w2=" << w2 << ", w3=" << w3 << ", w4=" << w4;

    QStringList modes = { "По всей области", "В прямоугольнике между точками", "По выделенной области" };
    QString mode = QInputDialog::getItem(this, "Режим поиска", "Выберите режим", modes, 0, false, &ok);
    if (!ok) return;

    qDebug() << "Режим поиска:" << mode;

    DijkstraPathFinder pathFinder(*grid);
    pathFinder.SetDistanceWeight(w1);
    pathFinder.SetDepthWeight(w2);
    pathFinder.SetSafetyWeight(w3);
    pathFinder.SetWindWeight(w4);
    if (!windData.empty())
        pathFinder.SetWindData(windData);

    DijkstraPathFinder::PathResult result;
    QElapsedTimer timer;
    timer.start();

    if (mode == "По всей области") {
        result = pathFinder.FindPath(start.y(), start.x(), end.y(), end.x());
    }
    else if (mode == "В прямоугольнике между точками") {
        double expandRatio = QInputDialog::getDouble(this, "Расширение", "Коэффициент расширения (1.2 = 120%):", 1.2, 1.0, 5.0, 2, &ok);
        if (!ok) return;
        qDebug() << "Коэффициент расширения:" << expandRatio;
        result = pathFinder.FindPathInBoundingBox(start.y(), start.x(), end.y(), end.x(), expandRatio);
    }
    else {
        if (m_selectedArea.isNull()) {
            QMessageBox::warning(this, "Ошибка", "Сначала выделите область на карте.");
            return;
        }
        double minLat = m_selectedArea.top();
        double maxLat = m_selectedArea.bottom();
        double minLon = m_selectedArea.left();
        double maxLon = m_selectedArea.right();
        qDebug() << "Границы области: lat [" << minLat << "," << maxLat
            << "], lon [" << minLon << "," << maxLon << "]";
        result = pathFinder.FindPathInBoundingBox(start.y(), start.x(), end.y(), end.x(),
            minLat, maxLat, minLon, maxLon);
    }

    qint64 elapsed = timer.elapsed();
    qDebug() << "Поиск пути занял" << elapsed << "мс";
    qDebug() << "Узлов в графе:" << pathFinder.GetNodeCount();
    qDebug() << "Рёбер в графе:" << pathFinder.GetEdgeCount();

    if (result.path_found) {
        QPolygonF route;
        for (const auto& coord : result.coordinates) {
            route << QPointF(coord.second, coord.first);
        }
        mapWidget->setRoute(route);
        statusBar()->showMessage(QString("Путь найден. Длина = %1 м, стоимость = %2")
            .arg(result.total_distance).arg(result.total_cost));
    }
    else {
        QMessageBox::information(this, "Результат", "Путь не найден.\nПопробуйте увеличить область поиска (коэффициент расширения) или проверить, что точки находятся в воде.");
        qWarning() << "Путь не найден";
    }
}
void MainWindow::onLogMessage(const QString& msg)
{
    qDebug() << msg;
    statusBar()->showMessage(msg, 5000);
}

void MainWindow::onPathFound(const QPolygonF& route)
{
    Q_UNUSED(route);
}

void MainWindow::onSelectionChanged(const QRectF& geoRect)
{
    m_selectedArea = geoRect;
    qDebug() << "Выделена область: широта [" << geoRect.top() << "," << geoRect.bottom()
        << "], долгота [" << geoRect.left() << "," << geoRect.right() << "]";
    statusBar()->showMessage(QString("Выделена область: широта [%1, %2], долгота [%3, %4]")
        .arg(geoRect.top()).arg(geoRect.bottom())
        .arg(geoRect.left()).arg(geoRect.right()));
}

void MainWindow::onMouseMoved(const QPointF& geo)
{
    if (!grid) return;
    double depth = grid->GetDepthAt(geo.y(), geo.x());
    QString text;

    if (depth < 0) {
        text = QString("Координаты: %1, %2 | Глубина: %3 м")
            .arg(geo.x(), 0, 'f', 6)
            .arg(geo.y(), 0, 'f', 6)
            .arg(depth, 0, 'f', 2);
    }
    else {
        text = QString("Координаты: %1, %2 | Суша")
            .arg(geo.x(), 0, 'f', 6)
            .arg(geo.y(), 0, 'f', 6);
    }
    if (!windData.empty()) {
        double minDist = std::numeric_limits<double>::max();
        double windSpeed = 0.0;
        for (const auto& wp : windData) {
            double dist = BathymetryGrid::CalculateDistance(geo.y(), geo.x(), wp.latitude, wp.longitude);
            if (dist < minDist) {
                minDist = dist;
                windSpeed = wp.wind_speed;
            }
        }
        text += QString(" | Ветер: %1 м/с").arg(windSpeed, 0, 'f', 2);
    }

    statusBar()->showMessage(text);
}
void MainWindow::onMouseClicked(const QPointF& geo)
{
    if (!grid) return;
    double depth = grid->GetDepthAt(geo.y(), geo.x());
    qDebug() << "Клик в точке:" << geo.x() << geo.y() << "глубина:" << depth;
    statusBar()->showMessage(QString("Клик: (%1, %2) глубина %3 м").arg(geo.x()).arg(geo.y()).arg(depth), 2000);
}