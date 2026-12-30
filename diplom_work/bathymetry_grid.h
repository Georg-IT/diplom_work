#ifndef BATHYMETRY_GRID_H
#define BATHYMETRY_GRID_H

#include <vector>
#include <memory>
#include <string>
#include <cmath>
#include <stdexcept>
#include <algorithm>
#include <limits>

class BathymetryGrid
{
public:
    struct GridPoint
    {
        double latitude;
        double longitude;
        double depth;
        bool is_land;

        GridPoint() : latitude(0), longitude(0), depth(0), is_land(true) {}
        GridPoint(double lat, double lon, double d) : latitude(lat), longitude(lon), depth(d), is_land(d >= 0) {}
    };

    struct NavigationNode
    {
        int id;
        int grid_x;
        int grid_y;
        double latitude;
        double longitude;
        double depth;
        double cost;

        NavigationNode() : id(-1), grid_x(-1), grid_y(-1), latitude(0), longitude(0), depth(0), cost(0) {}

        NavigationNode(int i, int x, int y, double lat, double lon, double d)
            : id(i), grid_x(x), grid_y(y), latitude(lat), longitude(lon), depth(d),
            cost(CalculateBaseCost(d)) {
        }

    private:
        static double CalculateBaseCost(double depth)
        {
            if (depth >= 0) return 1e9;
            if (depth > -50) return 10.0;
            return 1.0;
        }
    };

    struct NavigationEdge
    {
        int from_node_id;
        int to_node_id;
        double distance;
        double cost;

        NavigationEdge(int from, int to, double dist, double base_cost)
            : from_node_id(from), to_node_id(to), distance(dist),
            cost(CalculateTransitionCost(dist, base_cost)) {
        }

    private:
        static double CalculateTransitionCost(double distance, double base_cost)
        {
            return distance * base_cost;
        }
    };

    BathymetryGrid();
    BathymetryGrid(const std::vector<double>& latitudes,const std::vector<double>& longitudes,const std::vector<std::vector<double>>& depths);
    bool LoadFromArrays(const std::vector<double>& latitudes,const std::vector<double>& longitudes,const std::vector<std::vector<double>>& depths);
    double GetDepthAt(double latitude, double longitude) const;
    double GetDepthAtIndices(int lat_idx, int lon_idx) const;
    GridPoint GetGridPoint(double latitude, double longitude) const;
    GridPoint GetGridPointIndices(int lat_idx, int lon_idx) const;

    std::vector<NavigationNode> CreateNavigationGraph() const;
    std::vector<NavigationNode> CreateNavigationGraphInRect(double min_lat, double max_lat,double min_lon, double max_lon) const;
    std::vector<NavigationEdge> CreateEdges(const std::vector<NavigationNode>& nodes) const;

    size_t GetLatitudeCount() const { return latitudes_.size(); }
    size_t GetLongitudeCount() const { return longitudes_.size(); }
    double GetMinLatitude() const { return latitudes_.empty() ? 0 : latitudes_.front(); }
    double GetMaxLatitude() const { return latitudes_.empty() ? 0 : latitudes_.back(); }
    double GetMinLongitude() const { return longitudes_.empty() ? 0 : longitudes_.front(); }
    double GetMaxLongitude() const { return longitudes_.empty() ? 0 : longitudes_.back(); }
    double GetMinDepth() const { return min_depth_; }
    double GetMaxDepth() const { return max_depth_; }
    double GetDepthStep() const { return depth_step_; }

    static double CalculateDistance(double lat1, double lon1, double lat2, double lon2);
    static double DegreesToRadians(double degrees);
    static double RadiansToDegrees(double radians);

private:
    std::vector<double> latitudes_;
    std::vector<double> longitudes_;
    std::vector<std::vector<double>> depths_;

    double min_depth_;
    double max_depth_;
    double depth_step_;

    bool data_loaded_;
    void CalculateDepthStatistics();
    std::pair<int, int> FindNearestIndices(double latitude, double longitude) const;
    double InterpolateDepth(double latitude, double longitude) const;
    int LatitudeToIndex(double latitude) const;
    int LongitudeToIndex(double longitude) const;
    double IndexToLatitude(int index) const;
    double IndexToLongitude(int index) const;
};

#endif