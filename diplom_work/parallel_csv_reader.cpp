#include "parallel_csv_reader.h"
#include <windows.h>
#include <thread>
#include <vector>
#include <iostream>
#include <charconv>  
#include <system_error>
static const char* findNextNewline(const char* start, const char* end) 
{
    while (start < end && *start != '\n') ++start;
    return start;
}
static const char* skipSpaces(const char* p, const char* end) 
{
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    return p;
}
static void parseChunk(const char* begin, const char* end, std::vector<ParsedPoint>& out) 
{
    const char* lineStart = begin;
    while (lineStart < end) 
    {
        const char* lineEnd = findNextNewline(lineStart, end);
        if (lineEnd == lineStart) 
        {
            lineStart = lineEnd + 1;
            continue;
        }
        double lat, lon, depth;
        const char* p = lineStart;
        auto res = std::from_chars(p, lineEnd, lat);
        if (res.ec != std::errc()) 
        {
            lineStart = lineEnd + 1;
            continue;
        }
        p = res.ptr;
        if (p < lineEnd && *p == ',') 
            ++p;
        p = skipSpaces(p, lineEnd);
        res = std::from_chars(p, lineEnd, lon);
        if (res.ec != std::errc()) 
        {
            lineStart = lineEnd + 1;
            continue;
        }
        p = res.ptr;
        if (p < lineEnd && *p == ',') 
            ++p;
        p = skipSpaces(p, lineEnd);
        res = std::from_chars(p, lineEnd, depth);
        if (res.ec != std::errc()) 
        {
            lineStart = lineEnd + 1;
            continue;
        }
        out.push_back({ lat, lon, depth });
        lineStart = lineEnd + 1;
    }
}

std::vector<ParsedPoint> ReadCSVParallel(const std::string& filename, int num_threads) 
{
    HANDLE hFile = CreateFileA(filename.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Не удалось открыть файл");
    DWORD fileSizeHigh = 0;
    DWORD fileSizeLow = GetFileSize(hFile, &fileSizeHigh);
    size_t fileSize = (static_cast<size_t>(fileSizeHigh) << 32) | fileSizeLow;
    HANDLE hMapping = CreateFileMapping(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hMapping) 
    {
        CloseHandle(hFile);
        throw std::runtime_error("Не удалось создать отображение");
    }
    const char* fileData = static_cast<const char*>(MapViewOfFile(hMapping, FILE_MAP_READ, 0, 0, 0));
    if (!fileData) 
    {
        CloseHandle(hMapping);
        CloseHandle(hFile);
        throw std::runtime_error("Не удалось отобразить файл");
    }
    const char* dataStart = fileData;
    for (int i = 0; i < 2; ++i) 
    {
        while (dataStart < fileData + fileSize && *dataStart != '\n') ++dataStart;
        if (dataStart < fileData + fileSize) ++dataStart;
    }
    size_t dataSize = fileSize - (dataStart - fileData);
    size_t chunkSize = dataSize / num_threads;
    std::vector<std::thread> threads;
    std::vector<std::vector<ParsedPoint>> threadResults(num_threads);
    for (int i = 0; i < num_threads; ++i) 
    {
        const char* chunkBegin = dataStart + i * chunkSize;
        const char* chunkEnd = (i == num_threads - 1) ? fileData + fileSize : dataStart + (i + 1) * chunkSize;
        if (i > 0) 
        {
            while (chunkBegin < chunkEnd && *chunkBegin != '\n') ++chunkBegin;
            if (chunkBegin < chunkEnd) ++chunkBegin;
        }
        if (i < num_threads - 1) 
        {
            while (chunkEnd > chunkBegin && *(chunkEnd - 1) != '\n') --chunkEnd;
        }
        if (chunkBegin >= chunkEnd) continue;
        threads.emplace_back(parseChunk, chunkBegin, chunkEnd, std::ref(threadResults[i]));
    }
    for (auto& t : threads) t.join();
    std::vector<ParsedPoint> allPoints;
    size_t total = 0;
    for (auto& v : threadResults) total += v.size();
    allPoints.reserve(total);
    for (auto& v : threadResults)
        allPoints.insert(allPoints.end(), v.begin(), v.end());
    UnmapViewOfFile(fileData);
    CloseHandle(hMapping);
    CloseHandle(hFile);
    return allPoints;
}