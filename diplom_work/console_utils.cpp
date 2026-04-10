#ifdef _WIN32
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#endif

#include "console_utils.h"
#include <iostream>
#include <string>
#include <cstdlib>
#include <ctime>
#include <chrono>
#include <thread>
#include <iomanip>
#include <sstream>
#include <limits>
#include <filesystem>

#include <QtCore/QDebug>

void ConsoleUtils::ClearScreen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void ConsoleUtils::WaitForEnter() 
{
    //std::cin.clear();
    //std::cin.ignore(10000, '\n');
    //std::cin.get();
}

void ConsoleUtils::PrintHeader(const std::string& title) {
    qDebug() << QString::fromStdString("========================================");
    qDebug() << "  " << title;
    qDebug() << QString::fromStdString("========================================");
}

void ConsoleUtils::PrintSeparator() {
    qDebug() << QString::fromStdString("----------------------------------------");
}

int ConsoleUtils::GetIntegerInput(const std::string& prompt, int min, int max) 
{
    int value;
    while (true) 
    {
        qDebug() << prompt << " [" << min << "-" << max << "]: ";
        std::cin >> value;
        if (std::cin.fail()) 
        {
            std::cin.clear();
            std::cin.ignore(10000, '\n');
            qDebug() << "Ошибка ввода. Введите целое число.\n";
        }
        else if (value < min || value > max) {
            qDebug() << "Значение должно быть от " << min << " до " << max << ".\n";
        }
        else {
            std::cin.ignore(10000, '\n');
            return value;
        }
    }
}

std::string ConsoleUtils::GetStringInput(const std::string& prompt) 
{
    std::string value;
    qDebug() << prompt << ": ";
    std::getline(std::cin, value);
    return value;
}

bool ConsoleUtils::GetYesNoInput(const std::string& prompt)
{
    std::string value;
    while (true) 
    {
        qDebug() << prompt << " [y/n]: ";
        std::getline(std::cin, value);
        if (value == "y" || value == "Y" || value == "д" || value == "Д") 
        {
            return true;
        }
        else if (value == "n" || value == "N" || value == "н" || value == "Н") 
        {
            return false;
        }
        else 
        {
            qDebug() << "Введите 'y' или 'n'.\n";
        }
    }
}

std::string ConsoleUtils::FormatFileSize(uintmax_t bytes) 
{
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    if (bytes < kb) 
    {
        oss << bytes << " B";
    }
    else if (bytes < mb) 
    {
        oss << (bytes / kb) << " KB";
    }
    else if (bytes < gb) 
    {
        oss << (bytes / mb) << " MB";
    }
    else 
    {
        oss << (bytes / gb) << " GB";
    }
    return oss.str();
}
std::string ConsoleUtils::GetCurrentDateTime() 
{
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}
double ConsoleUtils::GetDoubleInput(const std::string& prompt, double min, double max)
{
    double value;
    while (true)
    {
        qDebug() << prompt << " [" << min << "-" << max << "]: ";
        std::cin >> value;
        if (std::cin.fail())
        {
            std::cin.clear();
            std::cin.ignore(10000, '\n');
            qDebug() << "Ошибка ввода. Введите число.\n";
        }
        else if (value < min || value > max)
        {
            qDebug() << "Значение должно быть от " << min << " до " << max << ".\n";
        }
        else
        {
            std::cin.ignore(10000, '\n');
            return value;
        }
    }
}