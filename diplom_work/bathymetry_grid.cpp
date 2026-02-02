#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "bathymetry_grid.h"
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <filesystem>
#include <iterator>

namespace fs = std::filesystem;
constexpr double PI = 3.14159265358979323846;
constexpr double EARTH_RADIUS_M = 6371000.0;
constexpr double DEG_TO_RAD = PI / 180.0;
constexpr double RAD_TO_DEG = 180.0 / PI;

BathymetryGrid::BathymetryGrid(): min_depth_(0), max_depth_(0), depth_step_(0), data_loaded_(false) 
{
}

BathymetryGrid::BathymetryGrid(const std::vector<double>& latitudes,const std::vector<double>& longitudes,const std::vector<std::vector<double>>& depths): latitudes_(latitudes), longitudes_(longitudes), depths_(depths),data_loaded_(false) 
{
    if (!latitudes_.empty() && !longitudes_.empty() && !depths_.empty()) {
        CalculateDepthStatistics();
        data_loaded_ = true;
    }
}


bool BathymetryGrid::LoadFromArrays(const std::vector<double>& latitudes,const std::vector<double>& longitudes,const std::vector<std::vector<double>>& depths) 
{
    if (latitudes.empty() || longitudes.empty() || depths.empty()) 
    {
        std::cerr << "Ошибка: пустые входные данные" << std::endl;
        return false;
    }
    if (depths.size() != latitudes.size()) 
    {
        std::cerr << "Ошибка: несоответствие размеров depths и latitudes" << std::endl;
        return false;
    }
    for (const auto& row : depths) 
    {
        if (row.size() != longitudes.size()) 
        {
            std::cerr << "Ошибка: несоответствие размеров row в depths и longitudes" << std::endl;
            return false;
        }
    }
    latitudes_ = latitudes;
    longitudes_ = longitudes;
    depths_ = depths;
    std::sort(latitudes_.begin(), latitudes_.end());
    std::sort(longitudes_.begin(), longitudes_.end());
    CalculateDepthStatistics();
    data_loaded_ = true;
    return true;
}

void BathymetryGrid::CalculateDepthStatistics() 
{
    if (depths_.empty()) return;
    min_depth_ = depths_[0][0];
    max_depth_ = depths_[0][0];
    for (const auto& row : depths_) 
    {
        for (double depth : row) 
        {
            if (depth < min_depth_) min_depth_ = depth;
            if (depth > max_depth_) max_depth_ = depth;
        }
    }
    depth_step_ = (max_depth_ - min_depth_) / 10.0;
}

double BathymetryGrid::GetDepthAt(double latitude, double longitude) const 
{
    if (!data_loaded_) 
    {
        throw std::runtime_error("Данные не загружены");
    }
    return InterpolateDepth(latitude, longitude);
}

double BathymetryGrid::GetDepthAtIndices(int lat_idx, int lon_idx) const 
{
    if (!data_loaded_) 
    {
        throw std::runtime_error("Данные не загружены");
    }
    if (lat_idx < 0 || lat_idx >= static_cast<int>(latitudes_.size()) ||lon_idx < 0 || lon_idx >= static_cast<int>(longitudes_.size())) 
    {
        throw std::out_of_range("Индексы вне диапазона");
    }
    return depths_[lat_idx][lon_idx];
}

BathymetryGrid::GridPoint BathymetryGrid::GetGridPoint(double latitude, double longitude) const 
{
    if (!data_loaded_) 
    {
        throw std::runtime_error("Данные не загружены");
    }
    double depth = InterpolateDepth(latitude, longitude);
    return GridPoint(latitude, longitude, depth);
}

BathymetryGrid::GridPoint BathymetryGrid::GetGridPointIndices(int lat_idx, int lon_idx) const {
    if (!data_loaded_) 
    {
        throw std::runtime_error("Данные не загружены");
    }
    if (lat_idx < 0 || lat_idx >= static_cast<int>(latitudes_.size()) || lon_idx < 0 || lon_idx >= static_cast<int>(longitudes_.size())) 
    {
        throw std::out_of_range("Индексы вне диапазона");
    }
    double lat = IndexToLatitude(lat_idx);
    double lon = IndexToLongitude(lon_idx);
    double depth = depths_[lat_idx][lon_idx];
    return GridPoint(lat, lon, depth);
}

std::vector<BathymetryGrid::NavigationNode>BathymetryGrid::CreateNavigationGraph(double min_safe_depth) const 
{
    std::vector<NavigationNode> nodes;
    if (!data_loaded_) 
    {
        std::cerr << "Предупреждение: данные не загружены" << std::endl;
        return nodes;
    }
    int node_id = 0;
    for (size_t i = 0; i < latitudes_.size(); ++i) 
    {
        for (size_t j = 0; j < longitudes_.size(); ++j) 
        {
            double depth = depths_[i][j];
            if (depth < 0 && depth < -min_safe_depth && depth < 1000.0) 
            {
                NavigationNode node(node_id, static_cast<int>(j), static_cast<int>(i),latitudes_[i], longitudes_[j], depth);
                nodes.push_back(node);
                node_id++;
            }
        }
    }
    std::cout << "Создано " << nodes.size() << " узлов навигации" << std::endl;
    std::cout << "  Минимальная безопасная глубина: " << min_safe_depth << " м" << std::endl;
    std::cout << "  Фильтрация: только вода с глубиной > " << min_safe_depth << " м" << std::endl;
    return nodes;
}

std::vector<BathymetryGrid::NavigationEdge>BathymetryGrid::CreateEdges(const std::vector<NavigationNode>& nodes, int connectivity) const {std::vector<NavigationEdge> edges;
    if (nodes.empty()) return edges;
    std::vector<std::pair<int, int>> directions;
    if (connectivity == 4) 
    {
        directions = { {-1, 0}, {1, 0}, {0, -1}, {0, 1} };
    }
    else if (connectivity == 8) 
    {
        directions = { {-1, -1}, {-1, 0}, {-1, 1},{0, -1},{0, 1},{1, -1}, {1, 0}, {1, 1} };
    }
    else 
    {
        std::cerr << "Предупреждение: неизвестный тип связности. Используется 8-связность." << std::endl;
        directions = { {-1, -1}, {-1, 0}, {-1, 1},{0, -1}, {0, 1},{1, -1}, {1, 0}, {1, 1} };
    }

    std::vector<std::vector<int>> node_map(latitudes_.size(),std::vector<int>(longitudes_.size(), -1));

    for (const auto& node : nodes) 
    {
        if (node.grid_y >= 0 && node.grid_y < static_cast<int>(latitudes_.size()) &&node.grid_x >= 0 && node.grid_x < static_cast<int>(longitudes_.size())) 
        {
            node_map[node.grid_y][node.grid_x] = node.id;
        }
    }

    for (const auto& node : nodes) 
    {
        for (const auto& dir : directions) 
        {
            int neighbor_y = node.grid_y + dir.first;
            int neighbor_x = node.grid_x + dir.second;
            if (neighbor_y >= 0 && neighbor_y < static_cast<int>(latitudes_.size()) &&neighbor_x >= 0 && neighbor_x < static_cast<int>(longitudes_.size())) 
            {
                int neighbor_id = node_map[neighbor_y][neighbor_x];
                if (neighbor_id != -1 && neighbor_id != node.id) 
                {
                    double lat1 = node.latitude;
                    double lon1 = node.longitude;
                    double lat2 = IndexToLatitude(neighbor_y);
                    double lon2 = IndexToLongitude(neighbor_x);
                    double distance = CalculateDistance(lat1, lon1, lat2, lon2);
                    edges.emplace_back(node.id, neighbor_id, distance, node.cost);
                }
            }
        }
    }
    return edges;
}

std::pair<int, int> BathymetryGrid::FindNearestIndices(double latitude, double longitude) const {
    if (!data_loaded_ || latitudes_.empty() || longitudes_.empty()) 
    {
        return { -1, -1 };
    }
    auto lat_it = std::lower_bound(latitudes_.begin(), latitudes_.end(), latitude);
    int lat_idx;
    if (lat_it == latitudes_.end()) 
    {
        lat_idx = static_cast<int>(latitudes_.size() - 1);
    }
    else if (lat_it == latitudes_.begin()) 
    {
        lat_idx = 0;
    }
    else 
    {
        double prev = *(lat_it - 1);
        double curr = *lat_it;
        lat_idx = (std::abs(latitude - prev) < std::abs(latitude - curr))? static_cast<int>(lat_it - latitudes_.begin() - 1): static_cast<int>(lat_it - latitudes_.begin());
    }
    auto lon_it = std::lower_bound(longitudes_.begin(), longitudes_.end(), longitude);
    int lon_idx;
    if (lon_it == longitudes_.end()) 
    {
        lon_idx = static_cast<int>(longitudes_.size() - 1);
    }
    else if (lon_it == longitudes_.begin()) 
    {
        lon_idx = 0;
    }
    else 
    {
        double prev = *(lon_it - 1);
        double curr = *lon_it;
        lon_idx = (std::abs(longitude - prev) < std::abs(longitude - curr))? static_cast<int>(lon_it - longitudes_.begin() - 1): static_cast<int>(lon_it - longitudes_.begin());
    }
    return { lat_idx, lon_idx };
}

double BathymetryGrid::InterpolateDepth(double latitude, double longitude) const 
{
    auto [lat_idx, lon_idx] = FindNearestIndices(latitude, longitude);
    if (lat_idx == -1 || lon_idx == -1) 
    {
        return 0.0;
    }
    return depths_[lat_idx][lon_idx];
}

double BathymetryGrid::CalculateDistance(double lat1, double lon1,double lat2, double lon2) {
    double lat1_rad = DegreesToRadians(lat1);
    double lon1_rad = DegreesToRadians(lon1);
    double lat2_rad = DegreesToRadians(lat2);
    double lon2_rad = DegreesToRadians(lon2);
    double dlat = lat2_rad - lat1_rad;
    double dlon = lon2_rad - lon1_rad;
    double a = std::sin(dlat / 2) * std::sin(dlat / 2) +std::cos(lat1_rad) * std::cos(lat2_rad) *std::sin(dlon / 2) * std::sin(dlon / 2);
    double c = 2 * std::atan2(std::sqrt(a), std::sqrt(1 - a));
    return EARTH_RADIUS_M * c;
}
double BathymetryGrid::DegreesToRadians(double degrees) 
{
    return degrees * DEG_TO_RAD;
}
double BathymetryGrid::RadiansToDegrees(double radians) 
{
    return radians * RAD_TO_DEG;
}
int BathymetryGrid::LatitudeToIndex(double latitude) const 
{
    auto it = std::lower_bound(latitudes_.begin(), latitudes_.end(), latitude);
    if (it == latitudes_.end()) return static_cast<int>(latitudes_.size() - 1);
    return static_cast<int>(it - latitudes_.begin());
}
int BathymetryGrid::LongitudeToIndex(double longitude) const 
{
    auto it = std::lower_bound(longitudes_.begin(), longitudes_.end(), longitude);
    if (it == longitudes_.end()) return static_cast<int>(longitudes_.size() - 1);
    return static_cast<int>(it - longitudes_.begin());
}
double BathymetryGrid::IndexToLatitude(int index) const 
{
    if (index < 0 || index >= static_cast<int>(latitudes_.size())) {
        throw std::out_of_range("Индекс широты вне диапазона");
    }
    return latitudes_[index];
}
double BathymetryGrid::IndexToLongitude(int index) const 
{
    if (index < 0 || index >= static_cast<int>(longitudes_.size())) {
        throw std::out_of_range("Индекс долготы вне диапазона");
    }
    return longitudes_[index];
}