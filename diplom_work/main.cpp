#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#endif

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>
#include <map>
#include <limits>
#include <chrono>
#include <thread>

#include "console_utils.h"
#include "emodnet_interface.h"

namespace fs = std::filesystem;

void SetupConsoleEncoding() 
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    setlocale(LC_ALL, "ru_RU.UTF-8");
#else
    setlocale(LC_ALL, "ru_RU.UTF-8");
#endif
}

int main() 
{
    SetupConsoleEncoding();
    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    EMODnetInterface emodnet_interface;
    bool running = true;
    while (running) 
    {
        ConsoleUtils::ClearScreen();
        ConsoleUtils::PrintHeader("МНОГОКРИТЕРИАЛЬНАЯ ОПТИМИЗАЦИЯ ТРАЕКТОРИИ СУДНА");
        ConsoleUtils::PrintSeparator();
        std::cout << "Главное меню:" << std::endl;
        std::cout << "1. Работа с данными EMODnet" << std::endl;
        std::cout << "2. Информация о системе" << std::endl;
        std::cout << "3. Выход" << std::endl;
        ConsoleUtils::PrintSeparator();
        int choice = ConsoleUtils::GetIntegerInput("Выберите действие", 1, 3);
        switch (choice) 
        {
        case 1:
            emodnet_interface.Run();
            break;
        case 2:
            ConsoleUtils::ClearScreen();
            ConsoleUtils::PrintHeader("ИНФОРМАЦИЯ О СИСТЕМЕ");
            std::cout << "Многокритериальная оптимизация траектории движения судна" << std::endl;
            std::cout << "Версия: 2.0" << std::endl;
            ConsoleUtils::PrintSeparator();
            std::cout << "Возможности системы:" << std::endl;
            std::cout << "Загрузка батиметрических данных с EMODnet" << std::endl;
            std::cout << "Алгоритм Дейкстры для поиска оптимальных маршрутов" << std::endl;
            std::cout << "Многокритериальная оптимизация (глубина, расстояние, безопасность)" << std::endl;
            ConsoleUtils::WaitForEnter();
            break;
        case 3:
            running = false;
            std::cout << "\nЗавершение работы программы..." << std::endl;
            break;
        }
    }
    return 0;
}