#include "dijkstra_path_finder.h"
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <queue>
#include <unordered_set>
#include <chrono>
#include <functional>

namespace fs = std::filesystem;

DijkstraPathFinder::DijkstraPathFinder(const BathymetryGrid& grid): grid_(grid) 
{
}

DijkstraPathFinder::PathResult DijkstraPathFinder::FindPath(double start_lat, double start_lon,double end_lat, double end_lon,double min_safe_depth,int connectivity) 
{
    PathResult result;
    if (start_lat == end_lat && start_lon == end_lon) 
    {
        std::cout << "Предупреждение: начальная и конечная точки совпадают!" << std::endl;
        result.coordinates.push_back(std::make_pair(start_lat, start_lon));
        result.node_ids.push_back(0);
        result.total_distance = 0;
        result.total_cost = 0;
        result.path_found = true;
        return result;
    }
    auto start_time = std::chrono::high_resolution_clock::now();
    std::cout << "Начало построения графа навигации..." << std::endl;
    std::cout << "  Минимальная безопасная глубина: " << min_safe_depth << " м" << std::endl;
    std::cout << "  Тип связности: " << connectivity << "-связный граф" << std::endl;
    BuildNavigationGraph(min_safe_depth, connectivity);
    auto build_time = std::chrono::high_resolution_clock::now();
    auto build_duration = std::chrono::duration_cast<std::chrono::milliseconds>(build_time - start_time);
    std::cout << "Граф построен за " << build_duration.count() << " мс" << std::endl;
    if (nodes_.empty()) 
    {
        std::cout << "Предупреждение: граф навигации пуст!" << std::endl;
        std::cout << "  Возможные причины:" << std::endl;
        std::cout << "  Нет точек с достаточной глубиной (" << min_safe_depth << " м)" << std::endl;
        std::cout << "  Все точки являются сушей (глубина >= 0)" << std::endl;
        return result;
    }
    std::cout << "Граф построен: " << nodes_.size() << " узлов, "<< edges_.size() << " ребер" << std::endl;
    int start_node_id = FindNearestNode(start_lat, start_lon);
    int end_node_id = FindNearestNode(end_lat, end_lon);
    std::cout << "\nНачальный узел: " << start_node_id<< ", Конечный узел: " << end_node_id << std::endl;
    if (start_node_id == -1 || end_node_id == -1) 
    {
        std::cout << "✗ Ошибка: не удалось найти узлы для начальной или конечной точки" << std::endl;
        std::cout << "  Старт: (" << start_lat << ", " << start_lon << ")" << std::endl;
        std::cout << "  Финиш: (" << end_lat << ", " << end_lon << ")" << std::endl;
        return result;
    }

    if (start_node_id == end_node_id) 
    {
        std::cout << "Начальный и конечный узлы совпадают!" << std::endl;
        for (const auto& node : nodes_) 
        {
            if (node.id == start_node_id) 
            {
                result.coordinates.push_back(std::make_pair(node.latitude, node.longitude));
                result.node_ids.push_back(node.id);
                result.total_distance = 0;
                result.total_cost = 0;
                result.path_found = true;
                std::cout << "  Возвращаем путь из одной точки" << std::endl;
                return result;
            }
        }
    }
    std::cout << "\nЗапуск алгоритма Дейкстры..." << std::endl;
    auto dijkstra_start_time = std::chrono::high_resolution_clock::now();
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
        if (visited.find(current.id) != visited.end()) 
        {
            continue;
        }
        visited.insert(current.id);
        if (current.id == end_node_id) 
        {
            found_path = true;
            std::cout << "  Достигнут конечный узел на итерации " << iterations << std::endl;
            break;
        }
        if (adjacency_list_.find(current.id) != adjacency_list_.end()) 
        {
            for (int edge_index : adjacency_list_.at(current.id)) {

                const auto& edge = edges_[edge_index];
                int neighbor_id = (edge.from_node_id == current.id)? edge.to_node_id: edge.from_node_id;
                if (visited.find(neighbor_id) != visited.end()) 
                {
                    continue;
                }
                const BathymetryGrid::NavigationNode* from_node = nullptr;
                const BathymetryGrid::NavigationNode* to_node = nullptr;
                for (size_t i = 0; i < nodes_.size(); ++i) 
                {
                    if (nodes_[i].id == current.id) from_node = &nodes_[i];
                    if (nodes_[i].id == neighbor_id) to_node = &nodes_[i];
                    if (from_node && to_node) break;
                }
                if (!from_node || !to_node) 
                {
                    continue;
                }
                double edge_cost = CalculateEdgeCost(edge, *from_node, *to_node);
                double new_cost = node_info[current.id].cost + edge_cost;
                double new_distance = node_info[current.id].distance + edge.distance;

                if (new_cost < node_info[neighbor_id].cost) 
                {
                    node_info[neighbor_id] = DijkstraNode(neighbor_id, new_distance,
                        new_cost, current.id);
                    pq.emplace(neighbor_id, new_distance, new_cost, current.id);
                }
            }
        }

        if (iterations % 10000 == 0) 
        {
            std::cout << "  Обработано " << iterations << " итераций, посещено "<< visited.size() << " узлов" << std::endl;
        }
    }
    auto dijkstra_end_time = std::chrono::high_resolution_clock::now();
    auto dijkstra_duration = std::chrono::duration_cast<std::chrono::milliseconds>(dijkstra_end_time - dijkstra_start_time);
    std::cout << "Алгоритм Дейкстры выполнен за " << dijkstra_duration.count() << " мс" << std::endl;
    std::cout << "  Всего итераций: " << iterations << std::endl;
    std::cout << "  Посещено узлов: " << visited.size() << " из " << nodes_.size() << std::endl;

    if (found_path) 
    {
        result = ReconstructPath(start_node_id, end_node_id, node_info);
        result.path_found = true;
    }
    else 
    {
        std::cout << "Путь не найден: алгоритм не достиг конечного узла" << std::endl;
        result.path_found = false;
    }
    auto total_time = std::chrono::high_resolution_clock::now();
    auto total_duration = std::chrono::duration_cast<std::chrono::milliseconds>(total_time - start_time);
    std::cout << "\nОбщее время выполнения: " << total_duration.count() << " мс" << std::endl;
    return result;
}

void DijkstraPathFinder::BuildNavigationGraph(double min_safe_depth, int connectivity) 
{
    nodes_.clear();
    edges_.clear();
    adjacency_list_.clear();
    std::cout << "Создание узлов графа..." << std::endl;
    auto all_nodes = grid_.CreateNavigationGraph(min_safe_depth);
    if (all_nodes.empty()) 
    {
        std::cerr << "Предупреждение: нет узлов, удовлетворяющих критерию безопасной глубины ("
            << min_safe_depth << " м)" << std::endl;
        std::cerr << "Проверьте данные - возможно, все глубины неотрицательные (суша)" << std::endl;
        std::cerr << "или минимальная глубина слишком велика для этой области" << std::endl;
        return;
    }
    std::cout << "  Исходных узлов: " << all_nodes.size() << std::endl;
    const size_t MAX_NODES = 10000;
    size_t step = 1;
    if (all_nodes.size() > MAX_NODES) 
    {
        step = all_nodes.size() / MAX_NODES;
        if (step < 1) step = 1;
        std::cout << "  Слишком много узлов (" << all_nodes.size()<< "). Использую субдискретизацию 1:" << step << std::endl;
    }
    for (size_t i = 0; i < all_nodes.size(); i += step) 
    {
        nodes_.push_back(all_nodes[i]);
        if (nodes_.size() >= MAX_NODES) break;
    }

    std::cout << " Использовано узлов: " << nodes_.size() << std::endl;
    if (nodes_.empty()) 
    {
        std::cerr << "Предупреждение: после субдискретизации граф пуст!" << std::endl;
        return;
    }
    int water_nodes = 0;
    for (const auto& node : nodes_) 
    {
        if (node.depth < 0) water_nodes++;
    }
    if (water_nodes == 0) 
    {
        std::cerr << "Предупреждение: в графе нет водных узлов!" << std::endl;
        std::cerr << "Все узлы имеют неотрицательную глубину (суша)" << std::endl;
    }
    std::cout << "  Водных узлов: " << water_nodes << "/" << nodes_.size()
        << " (" << (water_nodes * 100.0 / nodes_.size()) << "%)" << std::endl;

    std::cout << "Создание ребер графа..." << std::endl;
    edges_ = grid_.CreateEdges(nodes_, 4);
    std::cout << "  Использована 4-связность" << std::endl;
    std::cout << "Построение списка смежности..." << std::endl;
    for (size_t i = 0; i < edges_.size(); ++i) 
    {
        const auto& edge = edges_[i];
        adjacency_list_[edge.from_node_id].push_back(static_cast<int>(i));
        adjacency_list_[edge.to_node_id].push_back(static_cast<int>(i));
    }

    if (!adjacency_list_.empty()) 
    {
        std::cout << "Анализ графа:" << std::endl;
        std::cout << "  Количество узлов: " << nodes_.size() << std::endl;
        std::cout << "  Количество ребер: " << edges_.size() << std::endl;
    }
}
int DijkstraPathFinder::FindNearestNode(double latitude, double longitude) const 
{
    if (nodes_.empty()) return -1;
    int nearest_id = -1;
    double min_distance = std::numeric_limits<double>::max();
    for (size_t i = 0; i < nodes_.size(); ++i) 
    {
        const auto& node = nodes_[i];
        double distance = BathymetryGrid::CalculateDistance(latitude, longitude, node.latitude, node.longitude);
        if (distance < min_distance) 
        {
            min_distance = distance;
            nearest_id = node.id;
        }
    }
    if (nearest_id != -1) 
    {
        std::cout << "  Найден ближайший узел: " << nearest_id<< " на расстоянии " << min_distance << " м" << std::endl;
    }

    return nearest_id;
}
DijkstraPathFinder::PathResult DijkstraPathFinder::ReconstructPath(int start_node_id, int end_node_id,const std::unordered_map<int, DijkstraNode>& node_info) const 
{
    PathResult result;
    if (node_info.find(end_node_id) == node_info.end() ||node_info.at(end_node_id).previous_id == -1) 
    {
        std::cout << "  Путь не найден: нет связи между начальным и конечным узлами" << std::endl;
        return result;  
    }
    std::vector<int> reversed_node_ids;
    int current_id = end_node_id;
    while (current_id != -1) 
    {
        reversed_node_ids.push_back(current_id);
        for (size_t i = 0; i < nodes_.size(); ++i) 
        {
            if (nodes_[i].id == current_id) 
            {
                result.coordinates.push_back(std::make_pair(nodes_[i].latitude, nodes_[i].longitude));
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
            std::cout << "Ошибка: нет информации о предыдущем узле для узла " << current_id << std::endl;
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
    std::cout << "  Путь восстановлен: " << result.coordinates.size() << " точек" << std::endl;
    std::cout << "  Общая длина: " << result.total_distance << " м" << std::endl;
    std::cout << "  Общая стоимость: " << result.total_cost << std::endl;
    int land_points = 0;
    double min_path_depth = std::numeric_limits<double>::max();
    double max_path_depth = std::numeric_limits<double>::lowest();
    for (size_t i = 0; i < result.coordinates.size(); ++i) 
    {
        try
        {
            double depth = grid_.GetDepthAt(result.coordinates[i].first, result.coordinates[i].second);
            if (depth >= 0) 
            {
                land_points++;
            }
            if (depth < min_path_depth) min_path_depth = depth;
            if (depth > max_path_depth) max_path_depth = depth;
        }
        catch (...) 
        {
        }
    }

    if (land_points > 0) 
    {
        std::cout << "Предупреждение: путь проходит через " << land_points
            << " точек суши!" << std::endl;
    }
    else 
    {
        std::cout << "Путь не проходит через сушу" << std::endl;
    }
    std::cout << "Диапазон глубин на пути: " << min_path_depth << " до "<< max_path_depth << " м" << std::endl;
    result.path_found = true;
    return result;
}

double DijkstraPathFinder::CalculateEdgeCost(const BathymetryGrid::NavigationEdge& edge,const BathymetryGrid::NavigationNode& from_node,const BathymetryGrid::NavigationNode& to_node) const 
{
    double base_cost = edge.cost;
    double depth_difference = std::abs(from_node.depth - to_node.depth);
    double depth_factor = depth_difference * depth_weight_;
    double safety_factor = 1.0;
    if (from_node.depth >= -10.0 || to_node.depth >= -10.0) 
    {
        safety_factor = 10.0;  
    }
    else if (from_node.depth >= -50.0 || to_node.depth >= -50.0) 
    {
        safety_factor = 5.0;   
    }
    safety_factor *= safety_weight_;
    double depth_change_factor = 1.0;
    if (depth_difference > 20.0) 
    {
        depth_change_factor = 1.5;  
    }
    double final_cost = base_cost * distance_weight_ * depth_change_factor+ depth_factor+ (safety_factor - 1.0) * base_cost;
    if (from_node.depth >= 0 || to_node.depth >= 0) 
    {
        final_cost *= 1000.0;  
    }
    return final_cost;
}

double DijkstraPathFinder::CalculateHeuristic(double lat1, double lon1,double lat2, double lon2) 
{
    return BathymetryGrid::CalculateDistance(lat1, lon1, lat2, lon2);
}

void DijkstraPathFinder::PrintGraphInfo() const 
{
    std::cout << "=== ИНФОРМАЦИЯ О ГРАФЕ ===" << std::endl;
    std::cout << "Количество узлов: " << nodes_.size() << std::endl;
    std::cout << "Количество ребер: " << edges_.size() << std::endl;
    if (!nodes_.empty()) 
    {
        double min_depth = nodes_[0].depth;
        double max_depth = nodes_[0].depth;
        double min_cost = nodes_[0].cost;
        double max_cost = nodes_[0].cost;
        for (size_t i = 0; i < nodes_.size(); ++i) 
        {
            if (nodes_[i].depth < min_depth) min_depth = nodes_[i].depth;
            if (nodes_[i].depth > max_depth) max_depth = nodes_[i].depth;
            if (nodes_[i].cost < min_cost) min_cost = nodes_[i].cost;
            if (nodes_[i].cost > max_cost) max_cost = nodes_[i].cost;
        }
        std::cout << "Диапазон глубин узлов: " << min_depth << " до " << max_depth << " м" << std::endl;
        std::cout << "Диапазон стоимостей узлов: " << min_cost << " до " << max_cost << std::endl;

        int water_nodes = 0;
        int land_nodes = 0;
        for (size_t i = 0; i < nodes_.size(); ++i) 
        {
            if (nodes_[i].depth < 0) 
            {
                water_nodes++;
            }
            else 
            {
                land_nodes++;
            }
        }
        std::cout << "Узлов воды: " << water_nodes << " ("<< (static_cast<double>(water_nodes) / nodes_.size() * 100.0) << "%)" << std::endl;
        std::cout << "Узлов суши: " << land_nodes << " ("<< (static_cast<double>(land_nodes) / nodes_.size() * 100.0) << "%)" << std::endl;
    }

    if (!adjacency_list_.empty()) 
    {
        size_t min_degree = std::numeric_limits<size_t>::max();
        size_t max_degree = 0;
        size_t total_degree = 0;
        for (auto it = adjacency_list_.begin(); it != adjacency_list_.end(); ++it) 
        {
            size_t degree = it->second.size();
            total_degree += degree;
            if (degree < min_degree) min_degree = degree;
            if (degree > max_degree) max_degree = degree;
        }
        std::cout << "Минимальная степень связности: " << min_degree << std::endl;
        std::cout << "Максимальная степень связности: " << max_degree << std::endl;
        std::cout << "Средняя степень связности: "<< (static_cast<double>(total_degree) / adjacency_list_.size()) << std::endl;
    }
    std::cout << "==========================" << std::endl;
}