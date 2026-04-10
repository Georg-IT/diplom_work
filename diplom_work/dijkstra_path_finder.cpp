#include "dijkstra_path_finder.h"
#include <chrono>
#include <functional>
#include <QtCore/QDebug>

DijkstraPathFinder::DijkstraPathFinder(const BathymetryGrid& grid) : grid_(grid)
{
}

void DijkstraPathFinder::BuildNavigationGraph()
{
    nodes_.clear();
    edges_.clear();
    adjacency_list_.clear();

    //qDebug() << "Создание узлов графа (вся область)...";
    nodes_ = grid_.CreateNavigationGraph();

    //qDebug() << "Создание рёбер (4-связность)...";
    edges_ = grid_.CreateEdges(nodes_);
    //qDebug() << "  Рёбер создано: " << edges_.size();

    for (size_t i = 0; i < edges_.size(); ++i)
    {
        adjacency_list_[edges_[i].from_node_id].push_back(static_cast<int>(i));
        adjacency_list_[edges_[i].to_node_id].push_back(static_cast<int>(i));
    }
}

void DijkstraPathFinder::BuildNavigationGraphInRect(double min_lat, double max_lat,double min_lon, double max_lon)
{
    nodes_.clear();
    edges_.clear();
    adjacency_list_.clear();

    //qDebug() << "Создание узлов в прямоугольнике...";
    nodes_ = grid_.CreateNavigationGraphInRect(min_lat, max_lat, min_lon, max_lon);

    if (nodes_.empty())
    {
        //qWarning() << "В указанном прямоугольнике нет узлов, удовлетворяющих критерию безопасной глубины.";
        return;
    }

    //qDebug() << "Создание рёбер (4-связность)...";
    edges_ = grid_.CreateEdges(nodes_);
    //qDebug() << "  Рёбер создано: " << edges_.size();

    for (size_t i = 0; i < edges_.size(); ++i)
    {
        adjacency_list_[edges_[i].from_node_id].push_back(static_cast<int>(i));
        adjacency_list_[edges_[i].to_node_id].push_back(static_cast<int>(i));
    }
}

DijkstraPathFinder::PathResult
DijkstraPathFinder::FindPath(double start_lat, double start_lon,
    double end_lat, double end_lon,
    double min_safe_depth)
{
    PathResult result;
    if (start_lat == end_lat && start_lon == end_lon)
    {
        //qDebug() << "Предупреждение: начальная и конечная точки совпадают!";
        result.coordinates.emplace_back(start_lat, start_lon);
        result.node_ids.push_back(0);
        result.total_distance = 0;
        result.total_cost = 0;
        result.path_found = true;
        return result;
    }

    auto start_time = std::chrono::high_resolution_clock::now();

    BuildNavigationGraph();

    if (nodes_.empty())
    {
        //qDebug() << "Граф навигации пуст. Путь не может быть построен.";
        return result;
    }

    int start_node_id = FindNearestNode(start_lat, start_lon);
    int end_node_id = FindNearestNode(end_lat, end_lon);

    if (start_node_id == -1 || end_node_id == -1)
    {
       // qDebug() << "Не удалось найти ближайшие узлы для старта или финиша.";
        return result;
    }

    if (start_node_id == end_node_id)
    {
       // qDebug() << "Стартовый и конечный узлы совпадают.";
        for (const auto& node : nodes_)
        {
            if (node.id == start_node_id)
            {
                result.coordinates.emplace_back(node.latitude, node.longitude);
                result.node_ids.push_back(node.id);
                result.total_distance = 0;
                result.total_cost = 0;
                result.path_found = true;
                return result;
            }
        }
    }

    std::priority_queue<DijkstraNode, std::vector<DijkstraNode>, std::greater<DijkstraNode>> pq;
    std::unordered_map<int, DijkstraNode> node_info;
    std::unordered_set<int> visited;

    for (const auto& node : nodes_)
    {
        if (node.id == start_node_id)
        {
            node_info[node.id] = DijkstraNode(node.id, 0.0, 0.0, -1);
            pq.emplace(node.id, 0.0, 0.0, -1);
        }
        else
        {
            node_info[node.id] = DijkstraNode(node.id,
                std::numeric_limits<double>::max(),
                std::numeric_limits<double>::max(), -1);
        }
    }

    size_t iterations = 0;
    bool found_path = false;

    while (!pq.empty())
    {
        iterations++;
        DijkstraNode current = pq.top();
        pq.pop();

        if (visited.find(current.id) != visited.end()) continue;
        visited.insert(current.id);

        if (current.id == end_node_id)
        {
            found_path = true;
            break;
        }

        if (adjacency_list_.find(current.id) != adjacency_list_.end())
        {
            for (int edge_index : adjacency_list_[current.id])
            {
                const auto& edge = edges_[edge_index];
                int neighbor_id = (edge.from_node_id == current.id) ? edge.to_node_id : edge.from_node_id;
                if (visited.find(neighbor_id) != visited.end()) continue;

                const BathymetryGrid::NavigationNode* from_node = nullptr;
                const BathymetryGrid::NavigationNode* to_node = nullptr;
                for (const auto& n : nodes_)
                {
                    if (n.id == current.id) from_node = &n;
                    if (n.id == neighbor_id) to_node = &n;
                    if (from_node && to_node) break;
                }
                if (!from_node || !to_node) continue;

                double edge_cost = CalculateEdgeCost(edge, *from_node, *to_node);
                double new_cost = node_info[current.id].cost + edge_cost;
                double new_distance = node_info[current.id].distance + edge.distance;

                if (new_cost < node_info[neighbor_id].cost)
                {
                    node_info[neighbor_id] = DijkstraNode(neighbor_id, new_distance, new_cost, current.id);
                    pq.emplace(neighbor_id, new_distance, new_cost, current.id);
                }
            }
        }
    }

    if (found_path)
    {
        result = ReconstructPath(start_node_id, end_node_id, node_info);
        result.path_found = true;
    }
    else
    {
        //qDebug() << "Путь не найден.";
        result.path_found = false;
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    //qDebug() << "Время поиска пути: " << duration.count() << " мс";

    return result;
}

DijkstraPathFinder::PathResult
DijkstraPathFinder::FindPathInBoundingBox(double start_lat, double start_lon,
    double end_lat, double end_lon, double expand_ratio)
{
    double min_lat = std::min(start_lat, end_lat);
    double max_lat = std::max(start_lat, end_lat);
    double min_lon = std::min(start_lon, end_lon);
    double max_lon = std::max(start_lon, end_lon);

    double lat_extent = (max_lat - min_lat) * (expand_ratio - 1.0) / 2.0;
    double lon_extent = (max_lon - min_lon) * (expand_ratio - 1.0) / 2.0;
    min_lat = std::max(min_lat - lat_extent, grid_.GetMinLatitude());
    max_lat = std::min(max_lat + lat_extent, grid_.GetMaxLatitude());
    min_lon = std::max(min_lon - lon_extent, grid_.GetMinLongitude());
    max_lon = std::min(max_lon + lon_extent, grid_.GetMaxLongitude());

    return FindPathInBoundingBox(start_lat, start_lon, end_lat, end_lon,
        min_lat, max_lat, min_lon, max_lon);
}

int DijkstraPathFinder::FindNearestNode(double latitude, double longitude) const
{
    if (nodes_.empty()) return -1;
    int nearest_id = -1;
    double min_distance = std::numeric_limits<double>::max();
    for (const auto& node : nodes_)
    {
        double distance = BathymetryGrid::CalculateDistance(latitude, longitude, node.latitude, node.longitude);
        if (distance < min_distance)
        {
            min_distance = distance;
            nearest_id = node.id;
        }
    }
    return nearest_id;
}

DijkstraPathFinder::PathResult
DijkstraPathFinder::ReconstructPath(int start_node_id, int end_node_id,
    const std::unordered_map<int, DijkstraNode>& node_info) const
{
    PathResult result;
    if (node_info.find(end_node_id) == node_info.end() || node_info.at(end_node_id).previous_id == -1)
    {
        return result;
    }

    std::vector<int> reversed_node_ids;
    int current_id = end_node_id;
    while (current_id != -1)
    {
        reversed_node_ids.push_back(current_id);
        for (const auto& node : nodes_)
        {
            if (node.id == current_id)
            {
                result.coordinates.emplace_back(node.latitude, node.longitude);
                break;
            }
        }
        if (current_id == start_node_id) break;
        if (node_info.find(current_id) != node_info.end())
        {
            current_id = node_info.at(current_id).previous_id;
        }
        else
        {
            result.coordinates.clear();
            result.node_ids.clear();
            return result;
        }
    }
    std::reverse(result.coordinates.begin(), result.coordinates.end());
    std::reverse(reversed_node_ids.begin(), reversed_node_ids.end());
    result.node_ids = reversed_node_ids;

    if (node_info.find(end_node_id) != node_info.end())
    {
        result.total_distance = node_info.at(end_node_id).distance;
        result.total_cost = node_info.at(end_node_id).cost;
    }
    return result;
}

double DijkstraPathFinder::CalculateEdgeCost(const BathymetryGrid::NavigationEdge& edge,const BathymetryGrid::NavigationNode& from_node,const BathymetryGrid::NavigationNode& to_node) const
{
    double cost = distance_weight_ * edge.distance;
    double diff = std::abs(from_node.depth - to_node.depth);
    double w_diff = (diff > 20.0) ? 1.5 : 1.0;
    cost += depth_weight_ * w_diff * diff;
    double node_cost;
    if (to_node.depth >= 0)
        node_cost = 1e9;          
    else if (to_node.depth >= -10)
        node_cost = 10.0;
    else if (to_node.depth >= -50)
        node_cost = 5.0;
    else
        node_cost = 1.0;
    cost += safety_weight_ * node_cost;
    double wind_speed = GetWindSpeedAt(to_node.latitude, to_node.longitude);
    cost += wind_weight_ * wind_speed;

    return cost;
}

double DijkstraPathFinder::CalculateHeuristic(double lat1, double lon1, double lat2, double lon2)
{
    return BathymetryGrid::CalculateDistance(lat1, lon1, lat2, lon2);
}

void DijkstraPathFinder::PrintGraphInfo() const
{
    //qDebug() << "=== ИНФОРМАЦИЯ О ГРАФЕ ===";
    //qDebug() << "Количество узлов: " << nodes_.size();
    //qDebug() << "Количество ребер: " << edges_.size();
}
double DijkstraPathFinder::GetWindSpeedAt(double lat, double lon) const {
    if (wind_points_.empty()) return 0.0;
    double min_dist = std::numeric_limits<double>::max();
    double wind_speed = 0.0;
    for (const auto& wp : wind_points_) {
        double dist = BathymetryGrid::CalculateDistance(lat, lon, wp.latitude, wp.longitude);
        if (dist < min_dist) {
            min_dist = dist;
            wind_speed = wp.wind_speed;
        }
    }
    return wind_speed;
}
DijkstraPathFinder::PathResult
DijkstraPathFinder::FindPathInBoundingBox(double start_lat, double start_lon,
    double end_lat, double end_lon,
    double min_lat, double max_lat,
    double min_lon, double max_lon)
{
    PathResult result;
    if (start_lat == end_lat && start_lon == end_lon) {
       // qDebug() << "Предупреждение: начальная и конечная точки совпадают!";
        result.coordinates.emplace_back(start_lat, start_lon);
        result.node_ids.push_back(0);
        result.total_distance = 0;
        result.total_cost = 0;
        result.path_found = true;
        return result;
    }
    BuildNavigationGraphInRect(min_lat, max_lat, min_lon, max_lon);

    if (nodes_.empty()) {
        //qDebug() << "Граф навигации пуст. Путь не может быть построен.";
        return result;
    }

    int start_node_id = FindNearestNode(start_lat, start_lon);
    int end_node_id = FindNearestNode(end_lat, end_lon);

    if (start_node_id == -1 || end_node_id == -1) {
        //qDebug() << "Не удалось найти ближайшие узлы для старта или финиша.";
        return result;
    }

    if (start_node_id == end_node_id) {
        //qDebug() << "Стартовый и конечный узлы совпадают.";
        for (const auto& node : nodes_) {
            if (node.id == start_node_id) {
                result.coordinates.emplace_back(node.latitude, node.longitude);
                result.node_ids.push_back(node.id);
                result.total_distance = 0;
                result.total_cost = 0;
                result.path_found = true;
                return result;
            }
        }
    }
    std::priority_queue<DijkstraNode, std::vector<DijkstraNode>, std::greater<DijkstraNode>> pq;
    std::unordered_map<int, DijkstraNode> node_info;
    std::unordered_set<int> visited;

    for (const auto& node : nodes_) {
        if (node.id == start_node_id) {
            node_info[node.id] = DijkstraNode(node.id, 0.0, 0.0, -1);
            pq.emplace(node.id, 0.0, 0.0, -1);
        }
        else {
            node_info[node.id] = DijkstraNode(node.id,
                std::numeric_limits<double>::max(),
                std::numeric_limits<double>::max(), -1);
        }
    }

    bool found_path = false;
    while (!pq.empty()) {
        DijkstraNode current = pq.top();
        pq.pop();
        if (visited.find(current.id) != visited.end()) continue;
        visited.insert(current.id);

        if (current.id == end_node_id) {
            found_path = true;
            break;
        }

        if (adjacency_list_.find(current.id) != adjacency_list_.end()) {
            for (int edge_index : adjacency_list_[current.id]) {
                const auto& edge = edges_[edge_index];
                int neighbor_id = (edge.from_node_id == current.id) ? edge.to_node_id : edge.from_node_id;
                if (visited.find(neighbor_id) != visited.end()) continue;

                const BathymetryGrid::NavigationNode* from_node = nullptr;
                const BathymetryGrid::NavigationNode* to_node = nullptr;
                for (const auto& n : nodes_) {
                    if (n.id == current.id) from_node = &n;
                    if (n.id == neighbor_id) to_node = &n;
                    if (from_node && to_node) break;
                }
                if (!from_node || !to_node) continue;

                double edge_cost = CalculateEdgeCost(edge, *from_node, *to_node);
                double new_cost = node_info[current.id].cost + edge_cost;
                double new_distance = node_info[current.id].distance + edge.distance;

                if (new_cost < node_info[neighbor_id].cost) {
                    node_info[neighbor_id] = DijkstraNode(neighbor_id, new_distance, new_cost, current.id);
                    pq.emplace(neighbor_id, new_distance, new_cost, current.id);
                }
            }
        }
    }

    if (found_path) {
        result = ReconstructPath(start_node_id, end_node_id, node_info);
        result.path_found = true;
    }
    else {
        //qDebug() << "Путь не найден в заданной области.";
        result.path_found = false;
    }

    return result;
}
void DijkstraPathFinder::PrintNodeInfo(int nodeId) const
{
    for (const auto& node : nodes_) {
        if (node.id == nodeId) {
            qDebug() << "Узел ID:" << node.id
                << "Широта:" << node.latitude
                << "Долгота:" << node.longitude
                << "Глубина:" << node.depth
                << "Стоимость:" << node.cost;
            return;
        }
    }
    qDebug() << "Узел" << nodeId << "не найден в графе";
}
