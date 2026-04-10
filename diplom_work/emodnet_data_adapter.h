#ifndef EMODNET_DATA_ADAPTER_H
#define EMODNET_DATA_ADAPTER_H

#include "wind_data.h"
#include "parallel_csv_reader.h"
#include "bathymetry_grid.h"
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <thread>
#include <QtCore/QString>
class EMODnetDataAdapter
{
public:
    static double parse_double(const std::string& s);
    static std::shared_ptr<BathymetryGrid> CreateTestDataFromBounds(double min_lat, double max_lat,double min_lon, double max_lon);
    static std::shared_ptr<BathymetryGrid> ConvertFromEMODnetData(const std::vector<double>& latitudes,
        const std::vector<double>& longitudes,
        const std::vector<std::vector<double>>& depths);
    static std::shared_ptr<BathymetryGrid> CreateTestData(double min_lat, double max_lat,
        double min_lon, double max_lon,
        double resolution = 0.01);
    static bool ValidateData(const BathymetryGrid& grid);
    static bool ExportToCSV(const BathymetryGrid& grid, const std::string& file_path);
    static std::shared_ptr<BathymetryGrid> LoadFromCSV(const std::string& file_path,std::function<void(int, const QString&)> progressCallback = nullptr);
private:
    static double CalculateRealisticDepth(double lat, double lon);
};

#endif