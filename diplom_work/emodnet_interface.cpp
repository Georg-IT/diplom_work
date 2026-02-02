#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#endif

#include "emodnet_interface.h"
#include "console_utils.h"
#include "emodnet_downloader.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <utility>
#include <cstdlib>
#include <ctime>
#include <chrono>
#include <thread>
#include <iomanip>
#include <sstream>

#include "bathymetry_grid.h"
#include "dijkstra_path_finder.h"
#include "emodnet_data_adapter.h"

namespace fs = std::filesystem;

EMODnetInterface::EMODnetInterface() : current_bbox_("-5,50,5,55"), output_dir_("erddap_data"),
downloader_(nullptr)
{
    try
    {
        fs::create_directories(output_dir_);
    }
    catch (...)
    {
        std::cerr << "Предупреждение: не удалось создать директорию " << output_dir_ << std::endl;
    }
    downloader_ = new EMODnetDownloader(current_bbox_);
}

EMODnetInterface::~EMODnetInterface()
{
    if (downloader_) {
        delete downloader_;
    }
}

void EMODnetInterface::Run()
{
    bool running = true;
    while (running)
    {
        ConsoleUtils::ClearScreen();
        ConsoleUtils::PrintHeader("МНОГОКРИТЕРИАЛЬНАЯ ОПТИМИЗАЦИЯ ТРАЕКТОРИИ СУДНА");
        std::cout << "\nТекущая область: " << current_bbox_ << std::endl;
        std::cout << "Директория: " << output_dir_ << std::endl;
        ConsoleUtils::PrintSeparator();
        std::cout << "1. Загрузить батиметрию с ERDDAP\n";
        std::cout << "2. Проверить соединение\n";
        std::cout << "3. Анализ загруженных данных\n";
        std::cout << "4. Настройки\n";
        std::cout << "5. Выход\n";
        ConsoleUtils::PrintSeparator();

        int choice = ConsoleUtils::GetIntegerInput("Выберите действие", 1, 5);

        switch (choice)
        {
        case 1:
            ShowDownloadMenu();
            break;
        case 2:
            TestConnection();
            break;
        case 3:
            ShowDataMenu();
            break;
        case 4:
            ShowSettingsMenu();
            break;
        case 5:
            running = false;
            std::cout << "\nЗавершение программы...\n";
            break;
        }
    }
}

void EMODnetInterface::ShowDownloadMenu()
{
    bool back = false;

    while (!back)
    {
        ConsoleUtils::ClearScreen();
        ConsoleUtils::PrintHeader("ЗАГРУЗКА БАТИМЕТРИИ С ERDDAP");
        ConsoleUtils::PrintSeparator();

        std::cout << "1. Ввести координаты (BBOX)\n";
        std::cout << "2. Выбрать стандартную область\n";
        std::cout << "3. Загрузить батиметрию (DTM 2024)\n";
        std::cout << "4. Назад\n";
        ConsoleUtils::PrintSeparator();
        int choice = ConsoleUtils::GetIntegerInput("Выберите действие", 1, 4);
        switch (choice)
        {
        case 1:
            DownloadWithCustomBoundingBox();
            break;
        case 2:
            DownloadWithStandardBoundingBox();
            break;
        case 3:
            DownloadBathymetry();
            break;
        case 4:
            back = true;
            break;
        }
        if (!back && choice != 4)
        {
            ConsoleUtils::WaitForEnter();
        }
    }
}

void EMODnetInterface::DownloadWithCustomBoundingBox()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ВВОД КООРДИНАТ ДЛЯ ЗАГРУЗКИ");
    std::cout << "\nФормат: min_lon,min_lat,max_lon,max_lat\n";
    std::cout << "Пример: 9.0,53.0,30.0,66.0 (Балтийское море)\n";
    ConsoleUtils::PrintSeparator();
    std::string bbox = ConsoleUtils::GetStringInput("Введите Bounding Box");
    if (bbox.empty())
    {
        std::cout << "Отменено пользователем\n";
        return;
    }
    std::string error;
    if (downloader_->ValidateBoundingBox(bbox, error))
    {
        current_bbox_ = bbox;
        downloader_->SetBoundingBox(bbox);
        std::cout << "\nBBOX установлен: " << bbox << std::endl;
    }
    else
    {
        std::cout << "\nОшибка: " << error << "\n";
    }
}

void EMODnetInterface::DownloadWithStandardBoundingBox()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ВЫБОР СТАНДАРТНОЙ ОБЛАСТИ");
    std::vector<std::pair<std::string, std::string>> standard_areas =
    {
        {"Северное море/Ла-Манш", "-5,50,5,55"},
        {"Балтийское море", "9,53,30,66"},
        {"Средиземное море", "-6,30,36,46"},
        {"Бискайский залив", "-10,43,0,48"},
        {"Адриатическое море", "12,40,20,46"},
        {"Черное море", "28,41,42,48"}
    };

    std::cout << "\nДоступные стандартные области:\n";
    ConsoleUtils::PrintSeparator();

    for (size_t i = 0; i < standard_areas.size(); ++i)
    {
        std::cout << i + 1 << ". " << standard_areas[i].first << "\n";
        std::cout << "  BBOX: " << standard_areas[i].second << "\n\n";
    }

    std::cout << standard_areas.size() + 1 << ". Назад\n";
    ConsoleUtils::PrintSeparator();

    int choice = ConsoleUtils::GetIntegerInput("Выберите область", 1, static_cast<int>(standard_areas.size()) + 1);

    if (choice <= static_cast<int>(standard_areas.size()))
    {
        current_bbox_ = standard_areas[choice - 1].second;
        downloader_->SetBoundingBox(current_bbox_);
        std::cout << "\nОбласть выбрана: " << standard_areas[choice - 1].first << std::endl;
    }
}

void EMODnetInterface::TestConnection()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ПРОВЕРКА СОЕДИНЕНИЯ С ERDDAP");
    std::cout << "\nПроверка подключения к ERDDAP EMODnet...\n";
    ConsoleUtils::PrintSeparator();
    std::cout << "1. Проверка интернет-соединения... ";
    int result = system("ping -n 1 8.8.8.8 > nul 2>&1");
    if (result == 0)
    {
        std::cout << "OK\n";
    }
    else
    {
        std::cout << "Нет соединения\n";
        ConsoleUtils::WaitForEnter();
        return;
    }
    std::cout << "2. Проверка ERDDAP EMODnet... ";
    if (downloader_->TestConnection().erddap_available)
    {
        std::cout << "Доступен\n";
    }
    else {
        std::cout << "Недоступен\n";
        ConsoleUtils::WaitForEnter();
        return;
    }
    std::cout << "3. Проверка текущего BBOX... ";
    std::string error;
    if (downloader_->ValidateBoundingBox(current_bbox_, error))
    {
        std::cout << "Валиден\n";
        if (downloader_->IsBoundingBoxOverWater(current_bbox_))
        {
            std::cout << "  Область находится над морем\n";
        }
        else
        {
            std::cout << "  Область может содержать сушу\n";
        }
    }
    else
    {
        std::cout << "Невалиден: " << error << "\n";
    }
    std::cout << "\nВсе проверки пройдены\n";
    std::cout << "Система готова к работе!\n";
}

void EMODnetInterface::DownloadBathymetry()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ЗАГРУЗКА БАТИМЕТРИИ С ERDDAP");
    std::cout << "\nОбласть: " << current_bbox_ << std::endl;
    std::cout << "Директория: " << output_dir_ << std::endl;
    ConsoleUtils::PrintSeparator();
    if (!ConsoleUtils::GetYesNoInput("Начать загрузку батиметрии (DTM 2024)?"))
    {
        return;
    }
    std::cout << "\nНачало загрузки батиметрии...\n";
    std::cout << "Это может занять некоторое время в зависимости от размера области.\n";
    auto result = downloader_->DownloadBathymetryCSV("bathymetry_dtm_2024", output_dir_, current_bbox_);
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("РЕЗУЛЬТАТ ЗАГРУЗКИ БАТИМЕТРИИ");

    if (result.success)
    {
        std::cout << "\n Загрузка завершена успешно!\n\n";
        std::cout << "Dataset: " << result.dataset_id << "\n";
        std::cout << "Размер файла: " << result.file_size << " байт\n";
        std::cout << "Файл: " << result.file_path << "\n";
        std::filesystem::path file_path(result.file_path);
        if (std::filesystem::exists(file_path))
        {
            std::cout << "Файл успешно сохранен на диск.\n";
            if (result.file_size > 0)
            {
                std::cout << "Размер: " << EMODnetDownloader::FormatFileSize(result.file_size) << "\n";
            }
        }
    }
    else
    {
        std::cout << "\nОшибка загрузки!\n\n";
        std::cout << "Ошибка: " << result.error_message << "\n\n";
        std::cout << "Возможные причины:\n";
        std::cout << "Нет интернет-соединения\n";
        std::cout << "Сервер ERDDAP временно недоступен\n";
        std::cout << "В указанной области нет данных\n";
        std::cout << "Область слишком большая или маленькая\n";
    }
}

void EMODnetInterface::ShowDataMenu()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("АНАЛИЗ ЗАГРУЖЕННЫХ ДАННЫХ");
    ConsoleUtils::PrintSeparator();
    std::cout << "1. Просмотреть список загруженных файлов\n";
    std::cout << "2. Тестирование алгоритма поиска пути\n";
    std::cout << "3. Назад\n";
    ConsoleUtils::PrintSeparator();
    int choice = ConsoleUtils::GetIntegerInput("Выберите действие", 1, 3);
    switch (choice)
    {
    case 1:
        ShowDownloadedFiles();
        break;
    case 2:
        TestPathFinding();
        break;
    case 3:
        break;
    }
}

void EMODnetInterface::ShowSettingsMenu()
{
    bool back = false;
    while (!back) {
        ConsoleUtils::ClearScreen();
        ConsoleUtils::PrintHeader("НАСТРОЙКИ ПРОГРАММЫ");
        ConsoleUtils::PrintSeparator();
        std::cout << "1.Изменить директорию для сохранения\n";
        std::cout << "2.Настройки таймаута\n";
        std::cout << "3.Настройки повторных попыток\n";
        std::cout << "4.Показать текущие настройки\n";
        std::cout << "5. Назад\n";
        ConsoleUtils::PrintSeparator();
        int choice = ConsoleUtils::GetIntegerInput("Выберите действие", 1, 5);
        switch (choice)
        {
        case 1:
            ChangeOutputDirectory();
            break;
        case 2:
            ChangeTimeoutSettings();
            break;
        case 3:
            ChangeRetrySettings();
            break;
        case 4:
            ShowCurrentSettings();
            break;
        case 5:
            back = true;
            break;
        }
        if (!back && choice != 5)
        {
            ConsoleUtils::WaitForEnter();
        }
    }
}

void EMODnetInterface::ShowDownloadedFiles()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ЗАГРУЖЕННЫЕ ФАЙЛЫ");
    try
    {
        std::filesystem::path dir(output_dir_);
        if (!std::filesystem::exists(dir))
        {
            std::cout << "Директория не существует: " << output_dir_ << std::endl;
            ConsoleUtils::WaitForEnter();
            return;
        }

        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(dir))
        {
            if (entry.is_regular_file()) {
                files.push_back(entry.path());
            }
        }

        if (files.empty())
        {
            std::cout << "\nВ директории нет файлов.\n";
        }
        else
        {
            std::cout << "\nНайдено " << files.size() << " файлов:\n";
            ConsoleUtils::PrintSeparator();
            for (size_t i = 0; i < files.size(); ++i)
            {
                std::cout << i + 1 << ". " << files[i].filename().string() << "\n";
                try
                {
                    auto file_size = std::filesystem::file_size(files[i]);
                    std::cout << "   Размер: " << ConsoleUtils::FormatFileSize(file_size) << "\n";
                }
                catch (...)
                {
                    std::cout << "   Размер: неизвестен\n";
                }
                std::cout << "   Путь: " << files[i] << "\n\n";
            }
        }
    }
    catch (const std::exception& e)
    {
        std::cout << "\nОшибка при чтении директории: " << e.what() << std::endl;
    }
    ConsoleUtils::WaitForEnter();
}

void EMODnetInterface::ChangeOutputDirectory()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ИЗМЕНЕНИЕ ДИРЕКТОРИИ СОХРАНЕНИЯ");
    std::cout << "\nТекущая директория: " << output_dir_ << "\n";
    ConsoleUtils::PrintSeparator();

    std::string new_dir = ConsoleUtils::GetStringInput("Введите новую директорию (оставьте пустым для отмены)");

    if (!new_dir.empty())
    {
        try
        {
            std::filesystem::create_directories(new_dir);
            output_dir_ = new_dir;
            std::cout << "\nДиректория изменена на: " << output_dir_ << std::endl;
        }
        catch (const std::exception& e)
        {
            std::cout << "\nОшибка создания директории: " << e.what() << std::endl;
        }
    }
    else
    {
        std::cout << "\nОтмена изменения директории.\n";
    }
}

void EMODnetInterface::ChangeTimeoutSettings()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("НАСТРОЙКИ ТАЙМАУТА");
    int current_timeout = downloader_->GetTimeout();
    std::cout << "\nТекущий таймаут: " << current_timeout << " мс\n";
    ConsoleUtils::PrintSeparator();
    std::cout << "Рекомендуемые значения:\n";
    std::cout << "Быстрое соединение: 10000-20000 мс\n";
    std::cout << "Среднее соединение: 30000-60000 мс\n";
    std::cout << "Медленное соединение: 60000+ мс\n";
    int new_timeout = ConsoleUtils::GetIntegerInput("Введите новый таймаут (мс)", 1000, 360000);
    downloader_->SetTimeout(new_timeout);
    std::cout << "\nТаймаут установлен: " << new_timeout << " мс\n";
}

void EMODnetInterface::ChangeRetrySettings()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("НАСТРОЙКИ ПОВТОРНЫХ ПОПЫТОК");
    int current_retries = downloader_->GetMaxRetries();
    std::cout << "\nТекущее количество попыток: " << current_retries << "\n";
    ConsoleUtils::PrintSeparator();
    int new_retries = ConsoleUtils::GetIntegerInput("Введите новое количество попыток", 1, 10);
    downloader_->SetMaxRetries(new_retries);
    std::cout << "\n✓ Количество попыток установлено: " << new_retries << "\n";
}

void EMODnetInterface::ShowCurrentSettings()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ТЕКУЩИЕ НАСТРОЙКИ");
    std::cout << "\nОсновные настройки:\n";
    ConsoleUtils::PrintSeparator();
    std::cout << "Текущий BBOX: " << current_bbox_ << "\n";
    std::cout << "Директория сохранения: " << output_dir_ << "\n";
    std::cout << "Таймаут соединения: " << downloader_->GetTimeout() << " мс\n";
    std::cout << "Максимальное количество попыток: " << downloader_->GetMaxRetries() << "\n";
    std::cout << "Режим подробного вывода: " << (downloader_->IsVerbose() ? "Включен" : "Выключен") << "\n";
    ConsoleUtils::WaitForEnter();
}

void EMODnetInterface::TestPathFinding()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ТЕСТИРОВАНИЕ АЛГОРИТМА ДЕЙКСТРЫ");
    try
    {
        std::vector<std::string> csv_files;
        std::cout << "Доступные CSV файлы:" << std::endl;
        for (const auto& entry : fs::directory_iterator(output_dir_))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".csv")
            {
                csv_files.push_back(entry.path().string());
                std::cout << "  " << csv_files.size() << ". " << entry.path().filename().string() << std::endl;
            }
        }
        if (csv_files.empty())
        {
            std::cout << "CSV файлы не найдены в директории: " << output_dir_ << std::endl;
            ConsoleUtils::WaitForEnter();
            return;
        }
        int file_choice = 1;
        if (csv_files.size() > 1) {
            file_choice = ConsoleUtils::GetIntegerInput("Выберите файл", 1, static_cast<int>(csv_files.size()));
        }
        std::string csv_file = csv_files[file_choice - 1];
        std::cout << "Выбран файл: " << fs::path(csv_file).filename().string() << std::endl;
        auto grid = EMODnetDataAdapter::LoadFromCSV(csv_file);
        if (!grid) {
            std::cout << "Не удалось загрузить данные из файла." << std::endl;
            ConsoleUtils::WaitForEnter();
            return;
        }
        double min_lat = grid->GetMinLatitude();
        double max_lat = grid->GetMaxLatitude();
        double min_lon = grid->GetMinLongitude();
        double max_lon = grid->GetMaxLongitude();
        std::cout << "\nДиапазон координат в данных:" << std::endl;
        std::cout << "  Широта: " << min_lat << "° до " << max_lat << "°" << std::endl;
        std::cout << "  Долгота: " << min_lon << "° до " << max_lon << "°" << std::endl;

        size_t water_points = 0; 
        size_t total_points = grid->GetLatitudeCount() * grid->GetLongitudeCount();  

        for (size_t i = 0; i < grid->GetLatitudeCount(); i++)
        {
            for (size_t j = 0; j < grid->GetLongitudeCount(); j++)
            {
                double depth = grid->GetDepthAtIndices(static_cast<int>(i), static_cast<int>(j));
                if (depth < 0) water_points++;
            }
        }

        if (water_points == 0)
        {
            std::cout << "\nВНИМАНИЕ: В данных нет водных точек!" << std::endl;
            std::cout << "Все глубины неотрицательные (>= 0)." << std::endl;
            std::cout << "Попробуйте загрузить данные другого региона." << std::endl;
            ConsoleUtils::WaitForEnter();
            return;
        }

        std::cout << "  Водные точки: " << water_points << "/" << total_points << " (" << (water_points * 100.0 / total_points) << "%)" << std::endl;

        ConsoleUtils::PrintSeparator();
        std::cout << "\nВыберите способ задания точек:" << std::endl;
        std::cout << "1. Автоматический (выбрать из середины области)" << std::endl;
        std::cout << "2. Ручной ввод координат" << std::endl;

        int mode_choice = ConsoleUtils::GetIntegerInput("Выбор [1-2]", 1, 2);
        double start_lat, start_lon, end_lat, end_lon;

        if (mode_choice == 1)
        {
            std::cout << "\nПоиск хороших точек для маршрута..." << std::endl;
            std::vector<std::pair<double, double>> good_points;
            for (size_t i = 0; i < grid->GetLatitudeCount(); i++)
            {
                for (size_t j = 0; j < grid->GetLongitudeCount(); j++)
                {
                    double depth = grid->GetDepthAtIndices(static_cast<int>(i), static_cast<int>(j));
                    if (depth < -20.0)
                    {
                        double lat = grid->GetGridPointIndices(static_cast<int>(i), static_cast<int>(j)).latitude;
                        double lon = grid->GetGridPointIndices(static_cast<int>(i), static_cast<int>(j)).longitude;
                        good_points.emplace_back(lat, lon);
                    }
                }
            }

            if (good_points.size() < 2)
            {
                std::cout << "Недостаточно глубоких точек для маршрута." << std::endl;
                std::cout << "Попробуйте ручной ввод координат." << std::endl;
                mode_choice = 2;
            }
            else
            {
                std::srand(static_cast<unsigned int>(std::time(nullptr)));
                size_t idx1 = std::rand() % good_points.size();  
                size_t idx2;  
                do {
                    idx2 = std::rand() % good_points.size();
                } while (idx2 == idx1);

                start_lat = good_points[idx1].first;
                start_lon = good_points[idx1].second;
                end_lat = good_points[idx2].first;
                end_lon = good_points[idx2].second;

                std::cout << "Выбраны точки:" << std::endl;
                std::cout << "  Старт: " << start_lat << "°, " << start_lon << "°" << std::endl;
                std::cout << "  Финиш: " << end_lat << "°, " << end_lon << "°" << std::endl;
            }
        }

        if (mode_choice == 2)
        {
            std::cout << "\nВведите координаты стартовой точки:" << std::endl;
            while (true)
            {
                std::string lat_str = ConsoleUtils::GetStringInput("Широта");
                std::string lon_str = ConsoleUtils::GetStringInput("Долгота");
                try
                {
                    start_lat = std::stod(lat_str);
                    start_lon = std::stod(lon_str);

                    if (start_lat >= min_lat && start_lat <= max_lat &&
                        start_lon >= min_lon && start_lon <= max_lon)
                    {
                        break;
                    }
                    else
                    {
                        std::cout << "Координаты вне диапазона данных!" << std::endl;
                    }
                }
                catch (...)
                {
                    std::cout << "Ошибка ввода координат!" << std::endl;
                }
            }

            std::cout << "\nВведите координаты конечной точки:" << std::endl;
            while (true)
            {
                std::string lat_str = ConsoleUtils::GetStringInput("Широта");
                std::string lon_str = ConsoleUtils::GetStringInput("Долгота");
                try
                {
                    end_lat = std::stod(lat_str);
                    end_lon = std::stod(lon_str);
                    if (end_lat >= min_lat && end_lat <= max_lat &&
                        end_lon >= min_lon && end_lon <= max_lon)
                    {
                        break;
                    }
                    else
                    {
                        std::cout << "Координаты вне диапазона данных!" << std::endl;
                    }
                }
                catch (...)
                {
                    std::cout << "Ошибка ввода координат!" << std::endl;
                }
            }
        }
        if (start_lat == end_lat && start_lon == end_lon)
        {
            std::cout << "Ошибка: начальная и конечная точки совпадают!" << std::endl;
            ConsoleUtils::WaitForEnter();
            return;
        }
        ConsoleUtils::PrintSeparator();
        std::cout << "\nПараметры поиска пути:" << std::endl;

        double min_safe_depth = ConsoleUtils::GetIntegerInput("Минимальная безопасная глубина (м) [1-100]", 1, 100);

        int connectivity = ConsoleUtils::GetIntegerInput("Связность графа [4-8]", 4, 8);

        std::cout << "\nНачинаю поиск пути..." << std::endl;
        std::cout << "  Старт: " << start_lat << "°, " << start_lon << "°" << std::endl;
        std::cout << "  Финиш: " << end_lat << "°, " << end_lon << "°" << std::endl;
        std::cout << "  Минимальная глубина: " << min_safe_depth << " м" << std::endl;
        std::cout << "  Связность графа: " << connectivity << "-связный" << std::endl;

        DijkstraPathFinder path_finder(*grid);
        path_finder.SetDepthWeight(1.0);
        path_finder.SetDistanceWeight(1.0);
        path_finder.SetSafetyWeight(1.0);
        auto path_result = path_finder.FindPath(start_lat, start_lon,
            end_lat, end_lon,
            min_safe_depth,
            connectivity);

        if (path_result.path_found)
        {
            std::cout << "\nПуть найден!" << std::endl;
            std::cout << "  Длина пути: " << path_result.total_distance << " м" << std::endl;
            std::cout << "  Стоимость пути: " << path_result.total_cost << std::endl;
            std::cout << "  Количество точек в пути: " << path_result.coordinates.size() << std::endl;
            std::string path_file = output_dir_ + "/path_result.txt";
            std::ofstream out_file(path_file);
            if (out_file.is_open()) {
                out_file << "Результаты поиска пути" << std::endl;
                out_file << "==========================" << std::endl;
                out_file << "Дата и время: " << ConsoleUtils::GetCurrentDateTime() << std::endl;
                out_file << "Исходный файл данных: " << fs::path(csv_file).filename().string() << std::endl;
                out_file << "Начальная точка: " << start_lat << ", " << start_lon << std::endl;
                out_file << "Конечная точка: " << end_lat << ", " << end_lon << std::endl;
                out_file << "Длина пути: " << path_result.total_distance << " м" << std::endl;
                out_file << "Стоимость: " << path_result.total_cost << std::endl;
                out_file << "Минимальная безопасная глубина: " << min_safe_depth << " м" << std::endl;
                out_file << "Связность графа: " << connectivity << "-связный" << std::endl;
                out_file << "Количество точек в пути: " << path_result.coordinates.size() << std::endl;
                out_file << "Точки пути:" << std::endl;

                for (size_t i = 0; i < path_result.coordinates.size(); i++)
                {
                    const auto& coord = path_result.coordinates[i];
                    out_file << i + 1 << ". " << coord.first << ", " << coord.second;
                    try
                    {
                        double depth = grid->GetDepthAt(coord.first, coord.second);
                        out_file << " (глубина: " << depth << " м)";
                    }
                    catch (...)
                    {
                        out_file << " (глубина: неизвестно)";
                    }
                    out_file << std::endl;
                }
                out_file.close();
                std::cout << "  Результаты сохранены в: " << path_file << std::endl;
            }
        }
        else
        {
            std::cout << "\nПуть не найден!" << std::endl;
            std::cout << "  Возможные причины:" << std::endl;
            std::cout << "  Нет проходимого маршрута между точками" << std::endl;
            std::cout << "  Слишком высокие требования к глубине" << std::endl;
            std::cout << "  Точки находятся на суше или изолированы" << std::endl;
            std::cout << "  Недостаточно узлов в графе навигации" << std::endl;
        }
        ConsoleUtils::WaitForEnter();
    }
    catch (const std::exception& e)
    {
        std::cout << "\nОшибка при тестировании поиска пути: " << e.what() << std::endl;
        ConsoleUtils::WaitForEnter();
    }
}