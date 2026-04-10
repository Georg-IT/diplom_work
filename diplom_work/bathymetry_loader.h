#pragma once
#ifndef BATHYMETRY_LOADER_H
#define BATHYMETRY_LOADER_H

#include <QtCore/QObject>
#include <memory>
#include <functional>

class BathymetryGrid;

class BathymetryLoader : public QObject
{
    Q_OBJECT
public:
    explicit BathymetryLoader(QObject* parent = nullptr);
    void load(const QString& filePath);

signals:
    void progress(int percent, const QString& text);
    void finished(std::shared_ptr<BathymetryGrid> grid);
};

#endif