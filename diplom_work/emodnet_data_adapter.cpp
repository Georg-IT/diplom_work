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
#include <tuple>     
#include <cctype>    
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include <cmath>

namespace fs = std::filesystem;
using std::set;      
using std::map;     
using std::tuple;    
using std::pair;    

std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::ConvertFromEMODnetData(const std::vector<double>& latitudes,const std::vector<double>& longitudes,const std::vector<std::vector<double>>& depths) 
{
    auto grid = std::make_shared<BathymetryGrid>();
    if (grid->LoadFromArrays(latitudes, longitudes, depths)) 
    {
        std::cout << "Данные успешно преобразованы" << std::endl;
        std::cout << "  Размер сетки: " << grid->GetLatitudeCount()<< "x" << grid->GetLongitudeCount() << std::endl;
        return grid;
    }
    return nullptr;
}
std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::CreateTestData(double min_lat, double max_lat,double min_lon, double max_lon,double resolution) 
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
        std::cerr << "Ошибка: не удалось создать сетку координат" << std::endl;
        return nullptr;
    }

    std::vector<std::vector<double>> depths(latitudes.size(),std::vector<double>(longitudes.size()));
    for (size_t i = 0; i < latitudes.size(); ++i) 
    {
        for (size_t j = 0; j < longitudes.size(); ++j) 
        {
            depths[i][j] = CalculateRealisticDepth(latitudes[i], longitudes[j]);
        }
    }
    if (grid->LoadFromArrays(latitudes, longitudes, depths)) 
    {
        std::cout << "Тестовые данные созданы:" << std::endl;
        std::cout << "  Область: " << min_lat << "°- " << max_lat << "°N, "<< min_lon << "°- " << max_lon << "°E" << std::endl;
        std::cout << "  Разрешение: " << resolution << " градуса" << std::endl;
        std::cout << "  Размер сетки: " << grid->GetLatitudeCount()<< "x" << grid->GetLongitudeCount() << std::endl;
        std::cout << "  Глубины: " << grid->GetMinDepth() << " до "<< grid->GetMaxDepth() << " м" << std::endl;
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
        std::cerr << "Ошибка: пустая сетка данных" << std::endl;
        return false;
    }
    if (lat_count > 1000 || lon_count > 1000) 
    {
        std::cout << "Предупреждение: очень большая сетка ("<< lat_count << "x" << lon_count << ")" << std::endl;
        std::cout << "  Рекомендуется использовать субдискретизацию" << std::endl;
    }
    double min_depth = grid.GetMinDepth();
    double max_depth = grid.GetMaxDepth();
    if (min_depth > 0) 
    {
        std::cout << "Предупреждение: все глубины положительные (возможно, данные о высоте)" << std::endl;
    }
    if (max_depth < -1000) 
    {
        std::cout << "Предупреждение: очень большие глубины (более 1000 м)" << std::endl;
    }
    if (lat_count > 1) 
    {
        double lat_step = (grid.GetMaxLatitude() - grid.GetMinLatitude()) / (lat_count - 1);
        if (lat_step < 0.001 || lat_step > 0.1) 
        {
            std::cout << "Предупреждение: необычный шаг по широте: " << lat_step << " градусов" << std::endl;
        }
    }
    if (lon_count > 1) 
    {
        double lon_step = (grid.GetMaxLongitude() - grid.GetMinLongitude()) / (lon_count - 1);
        if (lon_step < 0.001 || lon_step > 0.1) 
        {
            std::cout << "Предупреждение: необычный шаг по долготе: " << lon_step << " градусов" << std::endl;
        }
    }
    return true;
}

bool EMODnetDataAdapter::ExportToCSV(const BathymetryGrid& grid, const std::string& file_path) 
{
    std::ofstream file(file_path);
    if (!file.is_open()) 
    {
        std::cerr << "Ошибка создания CSV файла: " << file_path << std::endl;
        return false;
    }

    try 
    {
        file << "latitude,longitude,depth\n";
        for (size_t i = 0; i < grid.GetLatitudeCount(); ++i) 
        {
            for (size_t j = 0; j < grid.GetLongitudeCount(); ++j) 
            {
                try 
                {
                    double lat = grid.GetGridPointIndices(static_cast<int>(i),static_cast<int>(j)).latitude;
                    double lon = grid.GetGridPointIndices(static_cast<int>(i),static_cast<int>(j)).longitude;
                    double depth = grid.GetDepthAtIndices(static_cast<int>(i),static_cast<int>(j));
                    file << std::fixed << std::setprecision(6)<< lat << "," << lon << "," << depth << "\n";
                }
                catch (...) 
                {
                }
            }
        }
        file.close();
        std::cout << "Данные экспортированы в: " << file_path << std::endl;
        std::cout << "  Количество точек: "<< grid.GetLatitudeCount() * grid.GetLongitudeCount() << std::endl;
        return true;
    }
    catch (const std::exception& e) 
    {
        std::cerr << "Ошибка экспорта в CSV: " << e.what() << std::endl;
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
std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::LoadFromCSV(const std::string& file_path) {std::cout << "=== НАЧАЛО ЗАГРУЗКИ CSV ===" << std::endl;std::cout << "Файл: " << file_path << std::endl;

    auto grid = std::make_shared<BathymetryGrid>();
    std::ifstream file(file_path);
    if (!file.is_open()) 
    {
        std::cerr << "ОШИБКА: Не удалось открыть CSV файл: " << file_path << std::endl;
        return nullptr;
    }

    try 
    {
        std::string line;
        std::getline(file, line);
        std::cout << "Заголовок 1: " << line << std::endl;
        std::getline(file, line);
        std::cout << "Заголовок 2 (единицы): " << line << std::endl;
        file.seekg(0, std::ios::end);
        size_t file_size = file.tellg();
        file.seekg(0, std::ios::beg);
        std::cout << "Размер файла: " << file_size << " байт" << std::endl;
        size_t sampling_ratio = 100; 
        if (file_size > 500 * 1024 * 1024) 
        { 
            sampling_ratio = 500; 
            std::cout << "Файл очень большой, используется субдискретизация 1:" << sampling_ratio << std::endl;
        }
        else if (file_size > 100 * 1024 * 1024) 
        { 
            sampling_ratio = 200;
            std::cout << "Файл большой, используется субдискретизация 1:" << sampling_ratio << std::endl;
        }
        else 
        {
            std::cout << "Используется субдискретизация 1:" << sampling_ratio << std::endl;
        }
        std::vector<std::tuple<double, double, double>> all_data;
        size_t line_count = 0;
        size_t read_count = 0;
        double min_lat = 90.0, max_lat = -90.0;
        double min_lon = 180.0, max_lon = -180.0;
        double min_depth = std::numeric_limits<double>::max();
        double max_depth = std::numeric_limits<double>::lowest();
        std::set<double> unique_lats;
        std::set<double> unique_lons;
        std::cout << "Чтение данных..." << std::endl;
        while (std::getline(file, line)) 
        {
            line_count++;
            if (line_count % sampling_ratio != 0) continue;
            if (line.empty()) continue;
            std::stringstream ss(line);
            std::string lat_str, lon_str, elevation_str;
            std::getline(ss, lat_str, ',');
            std::getline(ss, lon_str, ',');
            std::getline(ss, elevation_str);
            try 
            {
                double lat = std::stod(lat_str);
                double lon = std::stod(lon_str);
                double elevation = std::stod(elevation_str);
                all_data.emplace_back(lat, lon, elevation);
                unique_lats.insert(lat);
                unique_lons.insert(lon);
                if (lat < min_lat) min_lat = lat;
                if (lat > max_lat) max_lat = lat;
                if (lon < min_lon) min_lon = lon;
                if (lon > max_lon) max_lon = lon;
                if (elevation < min_depth) min_depth = elevation;
                if (elevation > max_depth) max_depth = elevation;
                read_count++;
                if (read_count % 10000 == 0) 
                {
                    std::cout << "  Прочитано " << read_count << " точек..." << std::endl;
                }

            }
            catch (const std::exception& e) 
            {
                continue;
            }
        }
        std::cout << "Данные прочитаны: " << read_count << " точек" << std::endl;
        std::cout << "Уникальных широт: " << unique_lats.size() << std::endl;
        std::cout << "Уникальных долгот: " << unique_lons.size() << std::endl;
        std::cout << "Диапазон координат: " << min_lat << "°-" << max_lat << "°N, "<< min_lon << "°-" << max_lon << "°E" << std::endl;
        std::cout << "Диапазон глубин: " << min_depth << " до " << max_depth << " м" << std::endl;
        if (all_data.empty()) 
        {
            std::cerr << "ОШИБКА: Нет данных для создания сетки" << std::endl;
            return nullptr;
        }
        std::vector<double> lat_vector(unique_lats.begin(), unique_lats.end());
        std::vector<double> lon_vector(unique_lons.begin(), unique_lons.end());
        std::sort(lat_vector.begin(), lat_vector.end());
        std::sort(lon_vector.begin(), lon_vector.end());
        double lat_step = 0.0;
        double lon_step = 0.0;
        if (lat_vector.size() > 1) 
        {
            lat_step = lat_vector[1] - lat_vector[0];
        }
        if (lon_vector.size() > 1) {
            lon_step = lon_vector[1] - lon_vector[0];
        }
        std::cout << "Шаг сетки: " << lat_step << "° по широте, " << lon_step << "° по долготе" << std::endl;
        double target_resolution_lat = (max_lat - min_lat) / 50.0;
        double target_resolution_lon = (max_lon - min_lon) / 50.0;
        double resolution = std::max(target_resolution_lat, target_resolution_lon);
        resolution = std::max(resolution, std::max(lat_step, lon_step));
        std::cout << "Целевое разрешение сетки: " << resolution << " градусов" << std::endl;
        int lat_points = static_cast<int>((max_lat - min_lat) / resolution) + 1;
        int lon_points = static_cast<int>((max_lon - min_lon) / resolution) + 1;
        if (lat_points > 100) lat_points = 100;
        if (lon_points > 100) lon_points = 100;
        std::cout << "Размер сетки: " << lat_points << "x" << lon_points<< " (" << lat_points * lon_points << " точек)" << std::endl;
        std::vector<double> latitudes;
        std::vector<double> longitudes;
        std::vector<std::vector<double>> depths(lat_points, std::vector<double>(lon_points, 9999.0));
        for (int i = 0; i < lat_points; i++) 
        {
            latitudes.push_back(min_lat + i * resolution);
        }
        for (int j = 0; j < lon_points; j++) 
        {
            longitudes.push_back(min_lon + j * resolution);
        }
        std::cout << "Заполнение сетки данными..." << std::endl;
        for (const auto& point : all_data) 
        {
            double lat = std::get<0>(point);
            double lon = std::get<1>(point);
            double depth = std::get<2>(point);
            int lat_idx = static_cast<int>((lat - min_lat) / resolution);
            int lon_idx = static_cast<int>((lon - min_lon) / resolution);
            if (lat_idx >= 0 && lat_idx < lat_points && lon_idx >= 0 && lon_idx < lon_points) 
            {
                if (depths[lat_idx][lon_idx] == 9999.0 || depth < depths[lat_idx][lon_idx]) 
                {
                    depths[lat_idx][lon_idx] = depth;
                }
            }
        }
        file.close();
        std::cout << "Интерполяция пропущенных значений..." << std::endl;
        for (int i = 0; i < lat_points; i++) 
        {
            for (int j = 0; j < lon_points; j++) 
            {
                if (depths[i][j] == 9999.0) 
                {
                    double sum = 0.0;
                    int count = 0;
                    for (int di = -1; di <= 1; di++) 
                    {
                        for (int dj = -1; dj <= 1; dj++) 
                        {
                            int ni = i + di;
                            int nj = j + dj;
                            if (ni >= 0 && ni < lat_points && nj >= 0 && nj < lon_points) {
                                if (depths[ni][nj] != 9999.0) 
                                {
                                    sum += depths[ni][nj];
                                    count++;
                                }
                            }
                        }
                    }
                    if (count > 0) 
                    {
                        depths[i][j] = sum / count;
                    }
                    else 
                    {
                        depths[i][j] = (min_depth + max_depth) / 2.0;
                    }
                }
            }
        }
        if (grid->LoadFromArrays(latitudes, longitudes, depths)) 
        {
            std::cout << "Сетка успешно создана" << std::endl;
            std::cout << "Размер: " << grid->GetLatitudeCount()<< "x" << grid->GetLongitudeCount() << " точек" << std::endl;
            std::cout << "Диапазон глубин: " << grid->GetMinDepth()<< " до " << grid->GetMaxDepth() << " м" << std::endl;
            int water_points = 0;
            int land_points = 0;
            for (size_t i = 0; i < grid->GetLatitudeCount(); i++) 
            {
                for (size_t j = 0; j < grid->GetLongitudeCount(); j++) 
                {
                    double depth = grid->GetDepthAtIndices(static_cast<int>(i), static_cast<int>(j));
                    if (depth < 0) 
                    {
                        water_points++;
                    }
                    else 
                    {
                        land_points++;
                    }
                }
            }
            std::cout << "  Водные точки: " << water_points<< " (" << (water_points * 100.0 / (water_points + land_points)) << "%)" << std::endl;
            std::cout << "  Сухопутные точки: " << land_points<< " (" << (land_points * 100.0 / (water_points + land_points)) << "%)" << std::endl;
            std::cout << "=== ЗАГРУЗКА CSV ЗАВЕРШЕНА ===" << std::endl;
            return grid;
        }
        else 
        {
            std::cerr << "ОШИБКА: Не удалось загрузить данные в сетку" << std::endl;
            return nullptr;
        }

    }
    catch (const std::exception& e) 
    {
        std::cerr << "Исключение при чтении CSV: " << e.what() << std::endl;
        return nullptr;
    }
}
std::shared_ptr<BathymetryGrid> EMODnetDataAdapter::CreateTestDataFromBounds(double min_lat, double max_lat, double min_lon, double max_lon) {
    std::cout << "Создание тестовых данных на основе границ..." << std::endl;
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
    std::vector<std::vector<double>> depths(grid_size,std::vector<double>(grid_size));
    double center_lat = (min_lat + max_lat) / 2.0;
    double center_lon = (min_lon + max_lon) / 2.0;
    for (int i = 0; i < grid_size; ++i) 
    {
        for (int j = 0; j < grid_size; ++j) 
        {
            double lat = latitudes[i];
            double lon = longitudes[j];
            double dist_from_center = sqrt(pow(lat - center_lat, 2) +pow(lon - center_lon, 2));
            double base_depth = -10.0 - dist_from_center * 100.0;
            double variation = sin(lat * 10.0) * cos(lon * 10.0) * 5.0;
            depths[i][j] = base_depth + variation;
        }
    }
    auto grid = std::make_shared<BathymetryGrid>();
    if (grid->LoadFromArrays(latitudes, longitudes, depths)) 
    {
        std::cout << "Тестовые данные созданы" << std::endl;
        return grid;
    }

    return nullptr;
}