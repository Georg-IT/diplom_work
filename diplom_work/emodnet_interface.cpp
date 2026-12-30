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
#include <QtCore/QDebug>
namespace fs = std::filesystem;

EMODnetInterface::EMODnetInterface() : current_bbox_("-5,50,5,55"), downloader_(nullptr)
{
    downloader_ = new EMODnetDownloader(current_bbox_);
}

EMODnetInterface::~EMODnetInterface()
{
    if (downloader_)
    {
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
        qDebug() << "\nТекущая область: " << current_bbox_;
        ConsoleUtils::PrintSeparator();
        qDebug() << "1. Загрузить батиметрию с ERDDAP\n";
        qDebug() << "2. Проверить соединение\n";
        qDebug() << "3. Анализ загруженных данных\n";
        qDebug() << "4. Настройки\n";
        qDebug() << "5. Выход\n";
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

        qDebug() << "1. Ввести координаты (BBOX)\n";
        qDebug() << "2. Выбрать стандартную область\n";
        qDebug() << "3. Загрузить батиметрию (DTM 2024)\n";
        qDebug() << "4. Назад\n";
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
    qDebug() << "\nФормат: min_lon,min_lat,max_lon,max_lat\n";
    qDebug() << "Пример: 9.0,53.0,30.0,66.0 (Балтийское море)\n";
    ConsoleUtils::PrintSeparator();
    std::string bbox = ConsoleUtils::GetStringInput("Введите Bounding Box");
    if (bbox.empty())
    {
        qDebug() << "Отменено пользователем\n";
        return;
    }
    std::string error;
    if (downloader_->ValidateBoundingBox(bbox, error))
    {
        current_bbox_ = bbox;
        downloader_->SetBoundingBox(bbox);
        qDebug() << "\nBBOX установлен: " << bbox;
    }
    else
    {
        qDebug() << "\nОшибка: " << error;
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

    qDebug() << "\nДоступные стандартные области:\n";
    ConsoleUtils::PrintSeparator();

    for (size_t i = 0; i < standard_areas.size(); ++i)
    {
        qDebug() << i + 1 << ". " << standard_areas[i].first << "\n";
        qDebug() << "  BBOX: " << standard_areas[i].second << "\n\n";
    }

    qDebug() << standard_areas.size() + 1 << ". Назад\n";
    ConsoleUtils::PrintSeparator();

    int choice = ConsoleUtils::GetIntegerInput("Выберите область", 1, static_cast<int>(standard_areas.size()) + 1);

    if (choice <= static_cast<int>(standard_areas.size()))
    {
        current_bbox_ = standard_areas[choice - 1].second;
        downloader_->SetBoundingBox(current_bbox_);
        qDebug() << "\nОбласть выбрана: " << standard_areas[choice - 1].first;
    }
}

void EMODnetInterface::TestConnection()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ПРОВЕРКА СОЕДИНЕНИЯ С ERDDAP");
    qDebug() << "\nПроверка подключения к ERDDAP EMODnet...\n";
    ConsoleUtils::PrintSeparator();

    auto result = downloader_->TestConnection();
    if (result.internet_available)
        qDebug() << "✓ Интернет-соединение доступно\n";
    else
        qDebug() << "✗ Нет интернет-соединения\n";

    if (result.erddap_available)
        qDebug() << "✓ ERDDAP сервер доступен\n";
    else
        qDebug() << "✗ ERDDAP сервер недоступен: " << result.erddap_status;

    if (!result.dataset_status.empty())
        qDebug() << "  Статус датасета: " << result.dataset_status;

    ConsoleUtils::WaitForEnter();
}

void EMODnetInterface::DownloadBathymetry()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ЗАГРУЗКА БАТИМЕТРИИ С ERDDAP");
    qDebug() << "\nОбласть: " << current_bbox_;
    ConsoleUtils::PrintSeparator();

    std::string save_dir = ConsoleUtils::GetStringInput("Введите путь для сохранения файла");
    if (save_dir.empty())
    {
        qDebug() << "Путь не введен, загрузка отменена.\n";
        return;
    }

    try
    {
        fs::create_directories(save_dir);
    }
    catch (const std::exception& e)
    {
        qWarning() << "Ошибка создания директории: " << e.what();
        return;
    }

    if (!ConsoleUtils::GetYesNoInput("Начать загрузку батиметрии (DTM 2024)?"))
    {
        return;
    }

    qDebug() << "\nНачало загрузки батиметрии...\n";
    qDebug() << "Это может занять некоторое время в зависимости от размера области.\n";
    auto result = downloader_->DownloadBathymetryCSV("bathymetry_dtm_2024", save_dir, current_bbox_);

    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("РЕЗУЛЬТАТ ЗАГРУЗКИ БАТИМЕТРИИ");

    if (result.success)
    {
        qDebug() << "\n✓ Загрузка завершена успешно!\n\n";
        qDebug() << "Dataset: " << result.dataset_id << "\n";
        qDebug() << "Размер файла: " << EMODnetDownloader::FormatFileSize(result.file_size) << "\n";
        qDebug() << "Файл: " << result.file_path << "\n";
    }
    else
    {
        qDebug() << "\n✗ Ошибка загрузки!\n\n";
        qDebug() << "Ошибка: " << result.error_message << "\n\n";
        qDebug() << "Возможные причины:\n";
        qDebug() << "- Нет интернет-соединения\n";
        qDebug() << "- Сервер ERDDAP временно недоступен\n";
        qDebug() << "- В указанной области нет данных\n";
        qDebug() << "- Область слишком большая или маленькая\n";
    }
}

void EMODnetInterface::ShowDataMenu()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("АНАЛИЗ ЗАГРУЖЕННЫХ ДАННЫХ");
    ConsoleUtils::PrintSeparator();
    qDebug() << "1. Просмотреть список загруженных файлов\n";
    qDebug() << "2. Тестирование алгоритма поиска пути\n";
    qDebug() << "3. Назад\n";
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
    while (!back)
    {
        ConsoleUtils::ClearScreen();
        ConsoleUtils::PrintHeader("НАСТРОЙКИ ПРОГРАММЫ");
        ConsoleUtils::PrintSeparator();
        qDebug() << "1. Настройки таймаута\n";
        qDebug() << "2. Настройки повторных попыток\n";
        qDebug() << "3. Показать текущие настройки\n";
        qDebug() << "4. Назад\n";
        ConsoleUtils::PrintSeparator();

        int choice = ConsoleUtils::GetIntegerInput("Выберите действие", 1, 4);
        switch (choice)
        {
        case 1:
            ChangeTimeoutSettings();
            break;
        case 2:
            ChangeRetrySettings();
            break;
        case 3:
            ShowCurrentSettings();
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

void EMODnetInterface::ShowDownloadedFiles()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ЗАГРУЖЕННЫЕ ФАЙЛЫ");

    std::string dir_path = ConsoleUtils::GetStringInput("Введите путь к директории с файлами");
    if (dir_path.empty())
    {
        qDebug() << "Путь не введен.\n";
        ConsoleUtils::WaitForEnter();
        return;
    }

    try
    {
        std::filesystem::path dir(dir_path);
        if (!std::filesystem::exists(dir))
        {
            qDebug() << "Директория не существует: " << dir_path;
            ConsoleUtils::WaitForEnter();
            return;
        }

        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(dir))
        {
            if (entry.is_regular_file())
            {
                files.push_back(entry.path());
            }
        }

        if (files.empty())
        {
            qDebug() << "\nВ директории нет файлов.\n";
        }
        else
        {
            qDebug() << "\nНайдено " << files.size() << " файлов:\n";
            ConsoleUtils::PrintSeparator();
            for (size_t i = 0; i < files.size(); ++i)
            {
                qDebug() << i + 1 << ". " << files[i].filename().string();
                try
                {
                    auto file_size = std::filesystem::file_size(files[i]);
                    qDebug() << "   Размер: " << ConsoleUtils::FormatFileSize(file_size);
                }
                catch (...)
                {
                    qDebug() << "   Размер: неизвестен\n";
                }
                qDebug() << "   Путь: ";
            }
        }
    }
    catch (const std::exception& e)
    {
        qDebug() << "\nОшибка при чтении директории: " << e.what();
    }
    ConsoleUtils::WaitForEnter();
}

void EMODnetInterface::TestPathFinding()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ТЕСТИРОВАНИЕ АЛГОРИТМА ДЕЙКСТРЫ");

    std::string data_dir = ConsoleUtils::GetStringInput("Введите путь к директории с CSV-файлами");
    if (data_dir.empty())
    {
        qDebug() << "Путь не введен.\n";
        ConsoleUtils::WaitForEnter();
        return;
    }

    try
    {
        if (!fs::exists(data_dir) || !fs::is_directory(data_dir))
        {
            qDebug() << "Указанная директория не существует или не является папкой.\n";
            ConsoleUtils::WaitForEnter();
            return;
        }

        std::vector<std::string> csv_files;
        for (const auto& entry : fs::directory_iterator(data_dir))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".csv")
            {
                csv_files.push_back(entry.path().string());
            }
        }

        if (csv_files.empty())
        {
            qDebug() << "В директории нет CSV файлов.\n";
            ConsoleUtils::WaitForEnter();
            return;
        }

        qDebug() << "\nВыберите режим работы:\n";
        qDebug() << "1. Анализ по батиметрии (использовать существующий файл глубин)\n";
        qDebug() << "2. Анализ с учётом ветра (выбрать файл ветра и автоматически загрузить батиметрию)\n";
        int mode = ConsoleUtils::GetIntegerInput("Режим", 1, 2);
        std::shared_ptr<BathymetryGrid> grid;
        std::vector<WindPoint> wind_data;
        double w1 = 0.0, w2 = 0.0, w3 = 0.0, w4 = 0.0;
        if (mode == 1)
        {
            std::cout << "\nДоступные CSV файлы (батиметрия):\n";
            for (size_t i = 0; i < csv_files.size(); ++i)
            {
                std::cout << "  " << i + 1 << ". " << fs::path(csv_files[i]).filename().string() << std::endl;
            }
            int bath_choice = ConsoleUtils::GetIntegerInput("Выберите файл батиметрии", 1, static_cast<int>(csv_files.size()));
            std::string bath_file = csv_files[bath_choice - 1];
            qDebug() << "Выбран файл: " << fs::path(bath_file).filename().string();

            qDebug() << "\nЗагрузка данных из файла...\n";
            grid = EMODnetDataAdapter::LoadFromCSV(bath_file);
            if (!grid)
            {
                qDebug() << "Не удалось загрузить данные из файла.\n";
                ConsoleUtils::WaitForEnter();
                return;
            }

            qDebug() << "\nВведите весовые коэффициенты для многокритериальной функции:\n";
            w1 = ConsoleUtils::GetDoubleInput("w1 (вес расстояния)", 0.0, 100.0);
            w2 = ConsoleUtils::GetDoubleInput("w2 (вес перепада глубин)", 0.0, 100.0);
            w3 = ConsoleUtils::GetDoubleInput("w3 (вес опасности узла)", 0.0, 100.0);
        }
        else 
        {
            qDebug() << "\nДоступные CSV файлы (ветер):\n";
            for (size_t i = 0; i < csv_files.size(); ++i)
            {
                std::cout << "  " << i + 1 << ". " << fs::path(csv_files[i]).filename().string();
            }
            int wind_choice = ConsoleUtils::GetIntegerInput("Выберите файл с данными ветра", 1, static_cast<int>(csv_files.size()));
            std::string wind_file = csv_files[wind_choice - 1];
            qDebug() << "Выбран файл ветра: " << fs::path(wind_file).filename().string();

            qDebug() << "\nЗагрузка данных ветра...\n";
            wind_data = WindDataReader::LoadWindData(wind_file);
            if (wind_data.empty())
            {
                std::cout << "Не удалось загрузить данные ветра.\n";
                ConsoleUtils::WaitForEnter();
                return;
            }

            double min_lat = 90.0, max_lat = -90.0;
            double min_lon = 180.0, max_lon = -180.0;
            for (const auto& wp : wind_data)
            {
                if (wp.latitude < min_lat) min_lat = wp.latitude;
                if (wp.latitude > max_lat) max_lat = wp.latitude;
                if (wp.longitude < min_lon) min_lon = wp.longitude;
                if (wp.longitude > max_lon) max_lon = wp.longitude;
            }

            double padding = 0.1;
            min_lat = std::max(min_lat - padding, -90.0);
            max_lat = std::min(max_lat + padding, 90.0);
            min_lon = std::max(min_lon - padding, -180.0);
            max_lon = std::min(max_lon + padding, 180.0);
            qDebug() << "\nОбласть, покрытая данными ветра:\n";
            qDebug() << "  Широта: " << min_lat << "° – " << max_lat << "°";
            qDebug() << "  Долгота: " << min_lon << "° – " << max_lon << "°";
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(6)
                << min_lon << "," << min_lat << "," << max_lon << "," << max_lat;
            std::string bbox_str = oss.str();
            qDebug() << "BBOX для загрузки: " << bbox_str;
            std::string error;
            if (!downloader_->ValidateBoundingBox(bbox_str, error))
            {
                qDebug() << "Ошибка BBOX: " << error;
                ConsoleUtils::WaitForEnter();
                return;
            }
            std::string safe_bbox = bbox_str;
            std::replace(safe_bbox.begin(), safe_bbox.end(), ',', '_');
            std::replace(safe_bbox.begin(), safe_bbox.end(), '.', 'd');
            std::string bath_file = data_dir + "/bathymetry_dtm_2024_" + safe_bbox + ".csv";

            bool bath_exists = fs::exists(bath_file);
            if (bath_exists)
            {
                qDebug() << "\nФайл батиметрии для этой области уже существует: "
                    << fs::path(bath_file).filename().string();
                qDebug() << "Загружаем существующий файл...\n";
                grid = EMODnetDataAdapter::LoadFromCSV(bath_file);
            }
            else
            {
                qDebug() << "\nФайл батиметрии для этой области не найден.\n";
                if (ConsoleUtils::GetYesNoInput("Скачать батиметрию для этой области с EMODnet?"))
                {
                    qDebug() << "\nНачинаем загрузку батиметрии...\n";
                    auto result = downloader_->DownloadBathymetryCSV("bathymetry_dtm_2024", data_dir, bbox_str);
                    if (result.success && fs::exists(result.file_path))
                    {
                        qDebug() << "Загрузка завершена успешно.\n";
                        grid = EMODnetDataAdapter::LoadFromCSV(result.file_path);
                    }
                    else
                    {
                        qDebug() << "Ошибка загрузки: " << result.error_message ;
                        ConsoleUtils::WaitForEnter();
                        return;
                    }
                }
                else
                {
                    qDebug() << "Загрузка отменена. Тестирование прекращено.\n";
                    ConsoleUtils::WaitForEnter();
                    return;
                }
            }

            if (!grid)
            {
                qDebug() << "Не удалось загрузить данные батиметрии.\n";
                ConsoleUtils::WaitForEnter();
                return;
            }
            qDebug() << "\nВведите весовые коэффициенты для многокритериальной функции:\n";
            w1 = ConsoleUtils::GetDoubleInput("w1 (вес расстояния)", 0.0, 100.0);
            w2 = ConsoleUtils::GetDoubleInput("w2 (вес перепада глубин)", 0.0, 100.0);
            w3 = ConsoleUtils::GetDoubleInput("w3 (вес опасности узла)", 0.0, 100.0);
            w4 = ConsoleUtils::GetDoubleInput("w4 (вес ветра)", 0.0, 100.0);
        }
        double min_lat = grid->GetMinLatitude();
        double max_lat = grid->GetMaxLatitude();
        double min_lon = grid->GetMinLongitude();
        double max_lon = grid->GetMaxLongitude();
        qDebug() << "\nДиапазон координат в данных:";
        qDebug() << "  Широта: " << min_lat << "° до " << max_lat << "°";
        qDebug() << "  Долгота: " << min_lon << "° до " << max_lon << "°";

        size_t water_points = 0;
        size_t total_points = grid->GetLatitudeCount() * grid->GetLongitudeCount();
        for (size_t i = 0; i < grid->GetLatitudeCount(); ++i)
        {
            for (size_t j = 0; j < grid->GetLongitudeCount(); ++j)
            {
                double depth = grid->GetDepthAtIndices(static_cast<int>(i), static_cast<int>(j));
                if (depth < 0) water_points++;
            }
        }

        if (water_points == 0)
        {
            qDebug() << "\nВНИМАНИЕ: В данных нет водных точек.\n";
            ConsoleUtils::WaitForEnter();
            return;
        }
        qDebug() << "  Водные точки: " << water_points << "/" << total_points
            << " (" << (water_points * 100.0 / total_points) << "%)";

        ConsoleUtils::PrintSeparator();
        qDebug() << "\nВыберите способ задания точек:";
        qDebug() << "1. Автоматический (выбрать из середины области)";
        qDebug() << "2. Ручной ввод координат";
        int mode_choice = ConsoleUtils::GetIntegerInput("Выбор [1-2]", 1, 2);
        double start_lat, start_lon, end_lat, end_lon;

        if (mode_choice == 1)
        {
            qDebug() << "\nПоиск хороших точек для маршрута...";
            std::vector<std::pair<double, double>> good_points;
            for (size_t i = 0; i < grid->GetLatitudeCount(); ++i)
            {
                for (size_t j = 0; j < grid->GetLongitudeCount(); ++j)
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
                qDebug() << "Недостаточно глубоких точек. Переключение на ручной ввод.\n";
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

                qDebug() << "Выбраны точки:";
                qDebug() << "  Старт: " << start_lat << "°, " << start_lon << "°";
                qDebug() << "  Финиш: " << end_lat << "°, " << end_lon << "°";
            }
        }

        if (mode_choice == 2)
        {
            qDebug() << "\nВведите координаты стартовой точки:\n";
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
                        qDebug() << "Координаты вне диапазона данных! Попробуйте снова.\n";
                    }
                }
                catch (...)
                {
                    qDebug() << "Ошибка ввода. Введите числа.\n";
                }
            }

            qDebug() << "\nВведите координаты конечной точки:\n";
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
                        qDebug() << "Координаты вне диапазона данных! Попробуйте снова.\n";
                    }
                }
                catch (...)
                {
                    std::cout << "Ошибка ввода. Введите числа.\n";
                }
            }
        }

        if (start_lat == end_lat && start_lon == end_lon)
        {
            qDebug() << "Ошибка: начальная и конечная точки совпадают!\n";
            ConsoleUtils::WaitForEnter();
            return;
        }

        ConsoleUtils::PrintSeparator();
        qDebug() << "\nВыберите режим поиска пути:\n";
        qDebug() << "1. По всей загруженной области\n";
        qDebug() << "2. В прямоугольнике между точками (с возможностью расширения)\n";
        int search_mode = ConsoleUtils::GetIntegerInput("Выберите режим", 1, 2);
        double expand_ratio = 1.2;
        if (search_mode == 2)
        {
            expand_ratio = ConsoleUtils::GetIntegerInput("Коэффициент расширения (в %)", 100, 500) / 100.0;
        }
        DijkstraPathFinder path_finder(*grid);
        path_finder.SetDistanceWeight(w1);
        path_finder.SetDepthWeight(w2);
        path_finder.SetSafetyWeight(w3);
        path_finder.SetWindWeight(w4);
        if (mode == 2 && !wind_data.empty())
        {
            path_finder.SetWindData(wind_data);
        }
        DijkstraPathFinder::PathResult path_result;
        if (search_mode == 1)
        {
            path_result = path_finder.FindPath(start_lat, start_lon, end_lat, end_lon);
        }
        else
        {
            path_result = path_finder.FindPathInBoundingBox(start_lat, start_lon, end_lat, end_lon, expand_ratio);
        }
        if (path_result.path_found)
        {
            qDebug() << "\nПуть найден!\n";
            qDebug() << "  Длина пути: " << path_result.total_distance << " м\n";
            qDebug() << "  Стоимость пути: " << path_result.total_cost << "\n";
            qDebug() << "  Количество точек в пути: " << path_result.coordinates.size() << "\n";
            std::string result_file = data_dir + "/path_result.txt";
            std::ofstream out_file(result_file);
            if (out_file.is_open())
            {
                out_file << "Результаты поиска пути\n";
                out_file << "==========================\n";
                out_file << "Дата и время: " << ConsoleUtils::GetCurrentDateTime() << "\n";
                out_file << "Начальная точка: " << start_lat << ", " << start_lon << "\n";
                out_file << "Конечная точка: " << end_lat << ", " << end_lon << "\n";
                out_file << "Длина пути: " << path_result.total_distance << " м\n";
                out_file << "Стоимость: " << path_result.total_cost << "\n";
                out_file << "Весовые коэффициенты: w1=" << w1 << ", w2=" << w2 << ", w3=" << w3;
                if (mode == 2) out_file << ", w4=" << w4;
                out_file << "\n";
                out_file << "Режим поиска: " << (search_mode == 1 ? "вся область" : "прямоугольник") << "\n";
                if (search_mode == 2) out_file << "Коэффициент расширения: " << expand_ratio << "\n";
                out_file << "Количество точек в пути: " << path_result.coordinates.size() << "\n";
                out_file << "Точки пути:\n";
                for (size_t i = 0; i < path_result.coordinates.size(); ++i)
                {
                    const auto& coord = path_result.coordinates[i];
                    out_file << i + 1 << ". " << coord.first << ", " << coord.second;
                    try
                    {
                        double depth = grid->GetDepthAt(coord.first, coord.second);
                        out_file << " (глубина: " << depth << " м)";
                    }
                    catch (...) {}
                    out_file << "\n";
                }
                out_file.close();
                qDebug() << "  Результаты сохранены в: " << result_file;
            }
        }
        else
        {
            qDebug() << "\nПуть не найден!\n";
            qDebug() << "  Возможные причины:\n";
            qDebug() << "  - Нет проходимого маршрута между точками\n";
            qDebug() << "  - Точки находятся на суше или изолированы\n";
        }

        ConsoleUtils::WaitForEnter();
    }
    catch (const std::exception& e)
    {
        qWarning() << "\nОшибка при тестировании поиска пути: " << e.what();
        ConsoleUtils::WaitForEnter();
    }
}

void EMODnetInterface::ChangeTimeoutSettings()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("НАСТРОЙКИ ТАЙМАУТА");
    int current_timeout = downloader_->GetTimeout();
    qDebug() << "\nТекущий таймаут: " << current_timeout << " мс\n";
    ConsoleUtils::PrintSeparator();
    int new_timeout = ConsoleUtils::GetIntegerInput("Введите новый таймаут (мс)", 1000, 360000);
    downloader_->SetTimeout(new_timeout);
    qDebug() << "\nТаймаут установлен: " << new_timeout << " мс\n";
}

void EMODnetInterface::ChangeRetrySettings()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("НАСТРОЙКИ ПОВТОРНЫХ ПОПЫТОК");
    int current_retries = downloader_->GetMaxRetries();
    qDebug() << "\nТекущее количество попыток: " << current_retries;
    ConsoleUtils::PrintSeparator();
    int new_retries = ConsoleUtils::GetIntegerInput("Введите новое количество попыток", 1, 10);
    downloader_->SetMaxRetries(new_retries);
    qDebug() << "\n✓ Количество попыток установлено: " << new_retries;
}

void EMODnetInterface::ShowCurrentSettings()
{
    ConsoleUtils::ClearScreen();
    ConsoleUtils::PrintHeader("ТЕКУЩИЕ НАСТРОЙКИ");
    qDebug() << "\nОсновные настройки:\n";
    ConsoleUtils::PrintSeparator();
    qDebug() << "Текущий BBOX: " << current_bbox_;
    qDebug() << "Таймаут соединения: " << downloader_->GetTimeout() << " мс";
    qDebug() << "Максимальное количество попыток: " << downloader_->GetMaxRetries();
    qDebug() << "Режим подробного вывода: " << (downloader_->IsVerbose() ? "Включен" : "Выключен");
    ConsoleUtils::WaitForEnter();
}