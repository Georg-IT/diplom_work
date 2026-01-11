#include "Dijkstra_method.h"
struct DijkstraNode 
{
    int index;                     
    double distance;               
    vector<int> path;              
    DijkstraNode(int idx, double dist, const vector<int>& p): index(idx), distance(dist), path(p) 
    {
    }
    bool operator>(const DijkstraNode& other) const 
    {
        return distance > other.distance;
    }
};
double calculateAverageWeight(float f1_u, float f2_u, float f3_u,float f1_v, float f2_v, float f3_v) 
{
    return (f1_u + f1_v) / 2.0 + (f2_u + f2_v) / 2.0 + (f3_u + f3_v) / 2.0;
}
double calculateDistance(int x1, int y1, int z1, int x2, int y2, int z2) 
{
    int dx = x2 - x1;
    int dy = y2 - y1;
    int dz = z2 - z1;
    return sqrt(dx * dx + dy * dy + dz * dz);
}
int findVertexIndex(const array<tuple<int, int, int>, 36>& vertices,int x, int y, int z) 
{
    for (int i = 0; i < vertices.size(); i++) {
        auto [vx, vy, vz] = vertices[i];
        if (vx == x && vy == y && vz == z) {
            return i;
        }
    }
    return -1;
}

string Dijkstra_method(Data_storage &D_S)
{
    auto& vertices = D_S.Get_ar_of_vertex_coordinates();
    int startIdx = findVertexIndex(vertices, 0, 0, 0);
    int endIdx = findVertexIndex(vertices, 5, 5, 5);
    stringstream result;
    if (startIdx == -1 || endIdx == -1) 
    {
        return "The initial (0,0,0) or final (5,5,5) vertex is not found in the array!";
    }
    const int n = vertices.size();  
    vector<array<float, 3>> vertexCriteria(n);
    for (int i = 0; i < n; i++) 
    {
        auto [x, y, z] = vertices[i];
        bool hasData = D_S.Get_info_from_data_piece(x, y, z,vertexCriteria[i][0], vertexCriteria[i][1], vertexCriteria[i][2]);
        if (!hasData) 
        {
            vertexCriteria[i][0] = static_cast<float>(x);
            vertexCriteria[i][1] = static_cast<float>(y);
            vertexCriteria[i][2] = static_cast<float>(z);
        }
    }
    {
        cout << "\nMethod 1: Average of the criteria\n" << endl;
        vector<double> dist(n, numeric_limits<double>::max());
        vector<int> prev(n, -1);
        vector<bool> visited(n, false);
        priority_queue<DijkstraNode, vector<DijkstraNode>, greater<DijkstraNode>> pq;
        dist[startIdx] = 0.0;
        pq.push(DijkstraNode(startIdx, 0.0, { startIdx }));
        while (!pq.empty()) 
        {
            DijkstraNode current = pq.top();
            pq.pop();
            int u = current.index;
            if (visited[u]) continue;
            visited[u] = true;
            if (u == endIdx) 
            {
                cout << "path length: " << current.distance << endl;
                for (size_t i = 0; i < current.path.size(); i++) 
                {
                    int idx = current.path[i];
                    auto [x, y, z] = vertices[idx];
                    result << x << "," << y << "," << z;
                    if (i < current.path.size() - 1) 
                    {
                        result << " -> ";
                    }
                }
            }
            for (int v = 0; v < n; v++) {
                if (u == v || visited[v]) continue;
                auto [x1, y1, z1] = vertices[u];
                auto [x2, y2, z2] = vertices[v];
                int dx = abs(x2 - x1);
                int dy = abs(y2 - y1);
                int dz = abs(z2 - z1);
                if (dx + dy + dz == 1) 
                {
                    double weight = calculateAverageWeight(vertexCriteria[u][0], vertexCriteria[u][1], vertexCriteria[u][2],vertexCriteria[v][0], vertexCriteria[v][1], vertexCriteria[v][2]);
                    weight *= calculateDistance(x1, y1, z1, x2, y2, z2);
                    double newDist = dist[u] + weight;
                    if (newDist < dist[v]) 
                    {
                        dist[v] = newDist;
                        prev[v] = u;
                        vector<int> newPath = current.path;
                        newPath.push_back(v);
                        pq.push(DijkstraNode(v, newDist, newPath));
                    }
                }
            }
        }
        if (dist[endIdx] == numeric_limits<double>::max()) 
        {
            cout << "The path is not found using method 1!" << endl;
            return "No path from (0,0,0) to (5,5,5) was found!";
        }
    }
    return result.str();
}


