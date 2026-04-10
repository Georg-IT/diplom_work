#include "wind_data.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <string>
#include <algorithm>
#include <QtCore/QDebug>
std::vector<WindPoint> WindDataReader::LoadWindData(const std::string& file_path) {std::vector<WindPoint> points;std::ifstream file(file_path);
    if (!file.is_open()) 
    {
        //qWarning() << "Не удалось открыть файл ветра: " << file_path;
        return points;
    }
    std::string line;
    std::getline(file, line);
    while (std::getline(file, line)) 
    {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::vector<std::string> fields;
        std::string field;
        while (std::getline(ss, field, ',')) 
        {
            fields.push_back(field);
        }
        if (fields.size() < 14) continue;
        try 
        {
            double lat = std::stod(fields[12]);
            double lon = std::stod(fields[13]);
            double wind_speed = std::stod(fields[7]);
            points.push_back({ lat, lon, wind_speed });
        }
        catch (...) 
        {
        }
    }
   // qDebug() << "Загружено точек ветра: " << points.size();
    return points;
}