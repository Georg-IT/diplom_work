#ifndef PARALLEL_CSV_READER_H
#define PARALLEL_CSV_READER_H

#include <vector>
#include <string>

struct ParsedPoint 
{
    double lat;
    double lon;
    double depth;
};

std::vector<ParsedPoint> ReadCSVParallel(const std::string& filename, int num_threads);

#endif