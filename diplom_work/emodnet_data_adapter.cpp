#include "parallel_csv_reader.h"
#include "emodnet_data_adapter.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <filesystem>
#include <set>
#include <map>
#include <queue>
#include <tuple>
#include <cctype>
#include <future>
#include <thread>
#include <QtCore/QDebug>
#include <charconv>
#include <locale> 
#ifdef _MSC_VER
#pragma warning(disable: 4267)
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
namespace fs = std::filesystem;

std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::ConvertFromEMODnetData(const std::vector<double>& latitudes,
    const std::vector<double>& longitudes,
    const std::vector<std::vector<double>>& depths)
{
    auto grid = std::make_shared<BathymetryGrid>();
    if (grid->LoadFromArrays(latitudes, longitudes, depths))
    {
       // qDebug() << "Данные успешно преобразованы";
        //qDebug() << "  Размер сетки: " << grid->GetLatitudeCount() << "x" << grid->GetLongitudeCount();
        return grid;
    }
    return nullptr;
}

std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::CreateTestData(double min_lat, double max_lat,
    double min_lon, double max_lon,
    double resolution)
{
    auto grid = std::make_shared<BathymetryGrid>();
    std::vector<double> latitudes;
    std::vector<double> longitudes;
    for (double lat = min_lat; lat <= max_lat; lat += resolution)
    {
        latitudes.push_back(lat);
    }
    for (double lon = min_lon; lon <= max_lon; lon += resolution)
    {
        longitudes.push_back(lon);
    }
    if (latitudes.empty() || longitudes.empty())
    {
        //qWarning() << "Ошибка: не удалось создать сетку координат";
        return nullptr;
    }

    std::vector<std::vector<double>> depths(latitudes.size(), std::vector<double>(longitudes.size()));
    for (size_t i = 0; i < latitudes.size(); ++i)
    {
        for (size_t j = 0; j < longitudes.size(); ++j)
        {
            depths[i][j] = CalculateRealisticDepth(latitudes[i], longitudes[j]);
        }
    }
    if (grid->LoadFromArrays(latitudes, longitudes, depths))
    {
        //qDebug() << "Тестовые данные созданы:";
       // qDebug() << "  Область: " << min_lat << "°- " << max_lat << "°N, " << min_lon << "°- " << max_lon << "°E";
        //qDebug() << "  Разрешение: " << resolution << " градуса";
        //qDebug() << "  Размер сетки: " << grid->GetLatitudeCount() << "x" << grid->GetLongitudeCount();
       // qDebug() << "  Глубины: " << grid->GetMinDepth() << " до " << grid->GetMaxDepth() << " м";
        return grid;
    }
    return nullptr;
}

bool EMODnetDataAdapter::ValidateData(const BathymetryGrid& grid)
{
    size_t lat_count = grid.GetLatitudeCount();
    size_t lon_count = grid.GetLongitudeCount();
    if (lat_count == 0 || lon_count == 0)
    {
        //qWarning() << "Ошибка: пустая сетка данных";
        return false;
    }
    return true;
}

bool EMODnetDataAdapter::ExportToCSV(const BathymetryGrid& grid, const std::string& file_path)
{
    std::ofstream file(file_path);
    if (!file.is_open())
    {
        //qWarning() << "Ошибка создания CSV файла: " << file_path;
        return false;
    }

    try
    {
        file << "latitude,longitude,depth\n";
        for (size_t i = 0; i < grid.GetLatitudeCount(); ++i)
        {
            for (size_t j = 0; j < grid.GetLongitudeCount(); ++j)
            {
                double lat = grid.GetGridPointIndices(static_cast<int>(i), static_cast<int>(j)).latitude;
                double lon = grid.GetGridPointIndices(static_cast<int>(i), static_cast<int>(j)).longitude;
                double depth = grid.GetDepthAtIndices(static_cast<int>(i), static_cast<int>(j));
                file << std::fixed << std::setprecision(6) << lat << "," << lon << "," << depth << "\n";
            }
        }
        file.close();
        //qDebug() << "Данные экспортированы в: " << file_path;
        return true;
    }
    catch (const std::exception& e)
    {
       // qWarning() << "Ошибка экспорта в CSV: " << e.what();
        return false;
    }
}
double EMODnetDataAdapter::CalculateRealisticDepth(double lat, double lon)
{
    if (lat >= 53.0 && lat <= 66.0 && lon >= 9.0 && lon <= 30.0)
    {
        double base_depth = -55.0;
        double variation = sin(lat * 10) * cos(lon * 10) * 20.0;
        return base_depth + variation;
    }
    if (lat >= 50.0 && lat <= 62.0 && lon >= -5.0 && lon <= 10.0)
    {
        double base_depth = -95.0;
        double variation = sin(lat * 8) * cos(lon * 8) * 30.0;
        return base_depth + variation;
    }
    if (lat >= 30.0 && lat <= 46.0 && lon >= -6.0 && lon <= 36.0)
    {
        double base_depth = -1500.0;
        double variation = sin(lat * 5) * cos(lon * 5) * 200.0;
        return base_depth + variation;
    }
    return -1000.0 + sin(lat * 3) * cos(lon * 3) * 500.0;
}

double EMODnetDataAdapter::parse_double(const std::string& s)
{
    std::stringstream ss(s);
    ss.imbue(std::locale::classic());
    double val;
    ss >> val;
    return val;
}

std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::CreateTestDataFromBounds(double min_lat, double max_lat,
    double min_lon, double max_lon)
{
   // std::cout << "Создание тестовых данных на основе границ..." << std::endl;
    if (max_lat - min_lat < 0.01 || max_lon - min_lon < 0.01)
    {
        min_lat = 53.0; max_lat = 54.0;
        min_lon = 9.0; max_lon = 10.0;
    }
    std::vector<double> latitudes;
    std::vector<double> longitudes;
    int grid_size = 30;
    double lat_step = (max_lat - min_lat) / (grid_size - 1);
    double lon_step = (max_lon - min_lon) / (grid_size - 1);
    for (int i = 0; i < grid_size; ++i)
    {
        latitudes.push_back(min_lat + i * lat_step);
    }
    for (int j = 0; j < grid_size; ++j)
    {
        longitudes.push_back(min_lon + j * lon_step);
    }
    std::vector<std::vector<double>> depths(grid_size, std::vector<double>(grid_size));
    double center_lat = (min_lat + max_lat) / 2.0;
    double center_lon = (min_lon + max_lon) / 2.0;
    for (int i = 0; i < grid_size; ++i)
    {
        for (int j = 0; j < grid_size; ++j)
        {
            double lat = latitudes[i];
            double lon = longitudes[j];
            double dist_from_center = sqrt(pow(lat - center_lat, 2) + pow(lon - center_lon, 2));
            double base_depth = -10.0 - dist_from_center * 100.0;
            double variation = sin(lat * 10.0) * cos(lon * 10.0) * 5.0;
            depths[i][j] = base_depth + variation;
        }
    }
    auto grid = std::make_shared<BathymetryGrid>();
    if (grid->LoadFromArrays(latitudes, longitudes, depths))
    {
        //qDebug() << "Тестовые данные созданы";
        return grid;
    }
    return nullptr;
}

static std::shared_ptr<BathymetryGrid> LoadFromCSVInternal(const std::string& file_path,
    std::function<void(int, const QString&)> progressCallback)
{
    if (progressCallback) progressCallback(0, "Начало загрузки...");
    if (progressCallback) progressCallback(5, "Чтение файла...");
    std::ifstream file(file_path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        qWarning() << "ОШИБКА: Не удалось открыть CSV файл:" << QString::fromStdString(file_path);
        return nullptr;
    }
    size_t fileSize = file.tellg();
    file.seekg(0);
    std::vector<char> buffer(fileSize);
    if (!file.read(buffer.data(), fileSize)) {
        qWarning() << "Ошибка чтения файла";
        return nullptr;
    }
    file.close();

    if (progressCallback) progressCallback(10, "Парсинг данных...");
    const char* data = buffer.data();
    const char* end = data + fileSize;
    const char* p = data;
    for (int skip = 0; skip < 2; ++skip) {
        while (p < end && *p != '\n') ++p;
        if (p < end) ++p;
    }

    std::vector<double> all_lat, all_lon, all_depth;
    all_lat.reserve(5000000);
    all_lon.reserve(5000000);
    all_depth.reserve(5000000);
    std::set<double> unique_lats, unique_lons;
    double min_lat = 90.0, max_lat = -90.0;
    double min_lon = 180.0, max_lon = -180.0;

    auto parse_double = [](const char* start, const char* end, double& out) -> bool {
        auto result = std::from_chars(start, end, out);
        return result.ec == std::errc();
        };

    size_t lineCount = 0;
    while (p < end) {
        const char* lineStart = p;
        const char* lineEnd = lineStart;
        while (lineEnd < end && *lineEnd != '\n') ++lineEnd;
        p = lineEnd + 1;
        if (lineEnd == lineStart) continue;

        const char* latEnd = lineStart;
        while (latEnd < lineEnd && *latEnd != ',') ++latEnd;
        if (latEnd == lineStart) continue;
        double lat;
        if (!parse_double(lineStart, latEnd, lat)) continue;

        const char* lonStart = latEnd + 1;
        const char* lonEnd = lonStart;
        while (lonEnd < lineEnd && *lonEnd != ',') ++lonEnd;
        if (lonEnd == lonStart) continue;
        double lon;
        if (!parse_double(lonStart, lonEnd, lon)) continue;

        const char* depthStart = lonEnd + 1;
        double depth;
        if (!parse_double(depthStart, lineEnd, depth)) continue;
        if (std::isnan(depth)) continue;

        all_lat.push_back(lat);
        all_lon.push_back(lon);
        all_depth.push_back(depth);
        unique_lats.insert(lat);
        unique_lons.insert(lon);
        if (lat < min_lat) min_lat = lat;
        if (lat > max_lat) max_lat = lat;
        if (lon < min_lon) min_lon = lon;
        if (lon > max_lon) max_lon = lon;

        lineCount++;
        if (lineCount % 500000 == 0 && progressCallback) {
            int percent = 10 + std::min(30, (int)(lineCount * 30 / (all_lat.size() + 1)));
            progressCallback(percent, QString("Парсинг: %1 строк").arg(lineCount));
        }
    }
    if (progressCallback) progressCallback(40, "Построение сетки...");
    if (all_lat.empty()) return nullptr;

    std::vector<double> lat_vec(unique_lats.begin(), unique_lats.end());
    std::vector<double> lon_vec(unique_lons.begin(), unique_lons.end());
    std::sort(lat_vec.begin(), lat_vec.end());
    std::sort(lon_vec.begin(), lon_vec.end());

    size_t nlat = lat_vec.size();
    size_t nlon = lon_vec.size();
    std::vector<std::vector<double>> depths(nlat, std::vector<double>(nlon, std::numeric_limits<double>::quiet_NaN()));

    const double eps = 1e-9;
    for (size_t k = 0; k < all_lat.size(); ++k) {
        double lat = all_lat[k];
        double lon = all_lon[k];
        double depth = all_depth[k];
        auto it_lat = std::lower_bound(lat_vec.begin(), lat_vec.end(), lat - eps);
        if (it_lat == lat_vec.end() || std::abs(*it_lat - lat) > eps) continue;
        auto it_lon = std::lower_bound(lon_vec.begin(), lon_vec.end(), lon - eps);
        if (it_lon == lon_vec.end() || std::abs(*it_lon - lon) > eps) continue;
        size_t i = it_lat - lat_vec.begin();
        size_t j = it_lon - lon_vec.begin();
        if (i < nlat && j < nlon) {
            depths[i][j] = depth;
        }
    }
    int rows = (int)nlat;
    int cols = (int)nlon;
    std::vector<std::vector<bool>> was_land(nlat, std::vector<bool>(nlon, false));
    std::vector<std::vector<bool>> was_water(nlat, std::vector<bool>(nlon, false));
    for (size_t i = 0; i < nlat; ++i) {
        for (size_t j = 0; j < nlon; ++j) {
            if (!std::isnan(depths[i][j])) {
                if (depths[i][j] >= 0) was_land[i][j] = true;
                else was_water[i][j] = true;
            }
        }
    }
    const int INPAINT_ITER = 8;  
    if (progressCallback) progressCallback(50, "Заполнение пропусков...");
    for (int iter = 0; iter < INPAINT_ITER; ++iter) {
        auto newDepths = depths;
        for (int i = 0; i < rows; ++i) {
            for (int j = 0; j < cols; ++j) {
                if (std::isnan(depths[i][j])) {
                    std::vector<double> vals;
                    for (int di = -1; di <= 1; ++di) {
                        for (int dj = -1; dj <= 1; ++dj) {
                            int ni = i + di, nj = j + dj;
                            if (ni >= 0 && ni < rows && nj >= 0 && nj < cols && !std::isnan(depths[ni][nj])) {
                                vals.push_back(depths[ni][nj]);
                            }
                        }
                    }
                    if (!vals.empty()) {
                        std::sort(vals.begin(), vals.end());
                        newDepths[i][j] = vals[vals.size() / 2];
                    }
                }
            }
        }
        depths = newDepths;
        if (progressCallback && (iter % 2 == 0 || iter == INPAINT_ITER - 1)) {
            int percent = 50 + (iter * 10 / INPAINT_ITER);
            progressCallback(percent, QString("Заполнение пропусков... %1%").arg(percent));
        }
    }
    if (progressCallback) progressCallback(65, "Сглаживание...");
    auto filtered = depths;
    for (int i = 1; i < rows - 1; ++i) {
        for (int j = 1; j < cols - 1; ++j) {
            double vals[9];
            int idx = 0;
            for (int di = -1; di <= 1; ++di)
                for (int dj = -1; dj <= 1; ++dj)
                    vals[idx++] = depths[i + di][j + dj];
            std::sort(vals, vals + 9);
            filtered[i][j] = vals[4];
        }
    }
    depths = filtered;
    if (progressCallback) progressCallback(75, "Удаление артефактов...");
    const int MIN_LINE_LEN = 25;
    const int MAX_THICKNESS = 1;
    for (int i = 1; i < rows - 1; ++i) {
        int j = 0;
        while (j < cols) {
            if (depths[i][j] < 0) {
                int start = j;
                while (j < cols && depths[i][j] < 0) ++j;
                int len = j - start;
                if (len >= MIN_LINE_LEN) {
                    bool thin = true;
                    for (int k = start; k < j; ++k) {
                        int above = (i > 0 && depths[i - 1][k] < 0) ? 1 : 0;
                        int below = (i + 1 < rows && depths[i + 1][k] < 0) ? 1 : 0;
                        if (above + below > 1) { thin = false; break; }
                        if (above + below == 0) { thin = false; break; }
                    }
                    if (thin) {
                        for (int k = start; k < j; ++k) depths[i][k] = 0.0;
                    }
                }
            }
            else ++j;
        }
    }
    for (int j = 1; j < cols - 1; ++j) {
        int i = 0;
        while (i < rows) {
            if (depths[i][j] < 0) {
                int start = i;
                while (i < rows && depths[i][j] < 0) ++i;
                int len = i - start;
                if (len >= MIN_LINE_LEN) {
                    bool thin = true;
                    for (int k = start; k < i; ++k) {
                        int left = (j > 0 && depths[k][j - 1] < 0) ? 1 : 0;
                        int right = (j + 1 < cols && depths[k][j + 1] < 0) ? 1 : 0;
                        if (left + right > 1) { thin = false; break; }
                        if (left + right == 0) { thin = false; break; }
                    }
                    if (thin) {
                        for (int k = start; k < i; ++k) depths[k][j] = 0.0;
                    }
                }
            }
            else ++i;
        }
    }
    if (progressCallback) progressCallback(90, "Восстановление суши и воды...");
    for (size_t i = 0; i < nlat; ++i) {
        for (size_t j = 0; j < nlon; ++j) {
            if (was_land[i][j]) {
                depths[i][j] = 0.0;
            }
            else if (was_water[i][j]) {
                if (depths[i][j] >= 0) depths[i][j] = -1.0;
            }
            else {
                depths[i][j] = 0.0;
            }
        }
    }
    double water_avg = -10.0;
    int water_cnt = 0;
    for (size_t i = 0; i < nlat; ++i) {
        for (size_t j = 0; j < nlon; ++j) {
            if (!std::isnan(depths[i][j]) && depths[i][j] < 0) {
                water_avg += depths[i][j];
                water_cnt++;
            }
        }
    }
    if (water_cnt > 0) water_avg /= water_cnt;
    else water_avg = -10.0;

    for (size_t i = 0; i < nlat; ++i) {
        for (size_t j = 0; j < nlon; ++j) {
            if (std::isnan(depths[i][j])) {
                double sum = 0.0;
                int cnt = 0;
                for (int di = -1; di <= 1; ++di) {
                    for (int dj = -1; dj <= 1; ++dj) {
                        int ni = (int)i + di;
                        int nj = (int)j + dj;
                        if (ni >= 0 && ni < (int)nlat && nj >= 0 && nj < (int)nlon && !std::isnan(depths[ni][nj])) {
                            sum += depths[ni][nj];
                            cnt++;
                        }
                    }
                }
                depths[i][j] = (cnt > 0) ? sum / cnt : water_avg;
                if (!was_water[i][j] && depths[i][j] < 0) depths[i][j] = 0.0;
            }
        }
    }
    for (size_t i = 0; i < nlat; ++i) {
        for (size_t j = 0; j < nlon; ++j) {
            if (!was_water[i][j]) {
                depths[i][j] = 0.0;
            }
            else if (depths[i][j] >= 0) {
                depths[i][j] = -1.0;   
            }
        }
    }

    if (progressCallback) progressCallback(100, "Готово");

    auto grid = std::make_shared<BathymetryGrid>();
    if (grid->LoadFromArrays(lat_vec, lon_vec, depths)) {
        return grid;
    }
    else {
        return nullptr;
    }
}
std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::LoadFromCSV(const std::string& file_path,
    std::function<void(int, const QString&)> progressCallback)
{
    return LoadFromCSVInternal(file_path, progressCallback);
}