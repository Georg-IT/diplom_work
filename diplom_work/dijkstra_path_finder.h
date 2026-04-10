#ifndef DIJKSTRA_PATH_FINDER_H
#define DIJKSTRA_PATH_FINDER_H

#include "wind_data.h"
#include "bathymetry_grid.h"
#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <limits>
#include <iostream>
#include <algorithm>
class DijkstraPathFinder
{
public:
    struct PathResult
    {
        std::vector<std::pair<double, double>> coordinates;
        std::vector<int> node_ids;
        double total_distance;
        double total_cost;
        bool path_found;
        PathResult() : total_distance(0), total_cost(0), path_found(false) {}
    };
    struct DijkstraNode
    {
        int id;
        double distance;
        double cost;
        int previous_id;
        DijkstraNode() : id(-1), distance(0.0), cost(0.0), previous_id(-1) {}
        DijkstraNode(int i, double d, double c, int p) : id(i), distance(d), cost(c), previous_id(p) {}
        bool operator>(const DijkstraNode& other) const
        {
            return cost > other.cost;
        }
    };
    DijkstraPathFinder(const BathymetryGrid& grid);
    PathResult FindPath(double start_lat, double start_lon,double end_lat, double end_lon,double min_safe_depth = 10.0);
    PathResult FindPathInBoundingBox(double start_lat, double start_lon,double end_lat, double end_lon,double expand_ratio = 1.2);
    PathResult FindPathInBoundingBox(double start_lat, double start_lon,double end_lat, double end_lon,double min_lat, double max_lat,double min_lon, double max_lon);
    void SetDepthWeight(double weight) { depth_weight_ = weight; }
    void SetDistanceWeight(double weight) { distance_weight_ = weight; }
    void SetSafetyWeight(double weight) { safety_weight_ = weight; }
    size_t GetNodeCount() const { return nodes_.size(); }
    size_t GetEdgeCount() const { return edges_.size(); }
    void PrintGraphInfo() const;
    void SetWindWeight(double weight) { wind_weight_ = weight; }
    void SetWindData(const std::vector<WindPoint>& wind_data) { wind_points_ = wind_data; }
    int GetNearestNode(double lat, double lon) const { return FindNearestNode(lat, lon); }
    void PrintNodeInfo(int nodeId) const;
private:
    const BathymetryGrid& grid_;
    std::vector<BathymetryGrid::NavigationNode> nodes_;
    std::vector<BathymetryGrid::NavigationEdge> edges_;
    std::unordered_map<int, std::vector<int>> adjacency_list_;
    double depth_weight_ = 1.0;
    double distance_weight_ = 1.0;
    double safety_weight_ = 1.0;
    void BuildNavigationGraph();
    void BuildNavigationGraphInRect(double min_lat, double max_lat,double min_lon, double max_lon);
    int FindNearestNode(double latitude, double longitude) const;
    PathResult ReconstructPath(int start_node_id, int end_node_id,const std::unordered_map<int, DijkstraNode>& node_info) const;
    double CalculateEdgeCost(const BathymetryGrid::NavigationEdge& edge,const BathymetryGrid::NavigationNode& from_node,const BathymetryGrid::NavigationNode& to_node) const;
    static double CalculateHeuristic(double lat1, double lon1, double lat2, double lon2);
    double wind_weight_ = 0.0;
    std::vector<WindPoint> wind_points_;
    double GetWindSpeedAt(double lat, double lon) const;
};

#endif