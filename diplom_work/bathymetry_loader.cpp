#include "bathymetry_loader.h"
#include "emodnet_data_adapter.h"
#include <thread>
#include <memory>
#include <functional>
#include <QtCore/QMetaObject>
#include <QtCore/QDebug>

BathymetryLoader::BathymetryLoader(QObject* parent) : QObject(parent) {}

void BathymetryLoader::load(const QString& filePath)
{
    std::thread([this, filePath]() {
        auto callback = [this](int percent, const QString& text) {
            qDebug() << "Progress:" << percent << text;
            QMetaObject::invokeMethod(this, "progress", Qt::QueuedConnection,
                Q_ARG(int, percent), Q_ARG(QString, text));
            };
        auto grid = EMODnetDataAdapter::LoadFromCSV(filePath.toStdString(), callback);
        QMetaObject::invokeMethod(this, "finished", Qt::QueuedConnection,
            Q_ARG(std::shared_ptr<BathymetryGrid>, grid));
        }).detach();
}