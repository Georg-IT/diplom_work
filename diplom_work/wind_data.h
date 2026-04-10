#pragma once
#ifndef WIND_DATA_H
#define WIND_DATA_H
#include <vector>
#include <string>
struct WindPoint
{
    double latitude;
    double longitude;
    double wind_speed;
};
class WindDataReader
{
public:
    static std::vector<WindPoint> LoadWindData(const std::string& file_path);
};

#endif