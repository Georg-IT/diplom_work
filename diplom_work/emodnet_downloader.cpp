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
#include <filesystem>
#include <thread>
#include <chrono>
#include <regex>
#include <limits>
#include <memory>
#include <curl/curl.h>

#include "emodnet_downloader.h"
#include "console_utils.h"

namespace fs = std::filesystem;

static size_t WriteFileCallback(void* contents, size_t size, size_t nmemb, void* userp)
{
    size_t realsize = size * nmemb;
    FILE* fp = static_cast<FILE*>(userp);
    return fwrite(contents, size, nmemb, fp);
}

static size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp)
{
    size_t realsize = size * nmemb;
    std::string* buffer = static_cast<std::string*>(userp);
    buffer->append(static_cast<char*>(contents), realsize);
    return realsize;
}

namespace
{
    std::vector<std::string> SplitString(const std::string& str, char delimiter)
    {
        std::vector<std::string> tokens;
        std::stringstream ss(str);
        std::string token;
        while (std::getline(ss, token, delimiter))
        {
            tokens.push_back(token);
        }
        return tokens;
    }

    double ParseDouble(const std::string& str)
    {
        try
        {
            return std::stod(str);
        }
        catch (...)
        {
            return std::numeric_limits<double>::quiet_NaN();
        }
    }
}

EMODnetDownloader::EMODnetDownloader()
    : current_bbox_("-5,50,5,55"), verbose_(true),
    timeout_ms_(1800000), max_retries_(5)
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    InitializeDatasets();
}

EMODnetDownloader::EMODnetDownloader(const std::string& bbox): verbose_(true), timeout_ms_(1800000), max_retries_(5)
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    std::string error;
    if (ValidateBoundingBox(bbox, error))
    {
        current_bbox_ = bbox;
    }
    else
    {
        current_bbox_ = "-5,50,5,55";
        if (verbose_)
        {
            std::cerr << "Предупреждение: невалидный BBOX. Используется стандартный: " << current_bbox_ << std::endl;
        }
    }
    InitializeDatasets();
}

EMODnetDownloader::~EMODnetDownloader()
{
    curl_global_cleanup();
}

EMODnetDownloader::DownloadResult EMODnetDownloader::DownloadBathymetryCSV(const std::string& dataset_id,const std::string& output_dir,const std::string& bbox)
{
    DownloadResult result;
    result.dataset_id = dataset_id;
    std::string use_bbox = bbox.empty() ? current_bbox_ : bbox;
    std::string bbox_error;

    if (!ValidateBoundingBox(use_bbox, bbox_error))
    {
        result.success = false;
        result.error_message = "Невалидный BBOX: " + bbox_error;
        return result;
    }

    try
    {
        fs::create_directories(output_dir);
    }
    catch (const std::exception& e)
    {
        result.success = false;
        result.error_message = "Ошибка создания директории: " + std::string(e.what());
        return result;
    }

    std::string safe_bbox = use_bbox;
    std::replace(safe_bbox.begin(), safe_bbox.end(), ',', '_');
    std::replace(safe_bbox.begin(), safe_bbox.end(), '.', 'd');
    std::string output_file = output_dir + "/" + dataset_id + "_" + safe_bbox + ".csv";
    result.file_path = output_file;

    std::string url = BuildERDDAPURL(dataset_id, "csv",
        available_datasets_[dataset_id].variable_name,
        use_bbox, 1);

    if (url.empty())
    {
        result.success = false;
        result.error_message = "Ошибка формирования URL";
        return result;
    }

    if (verbose_)
    {
        std::cout << "Загрузка данных в формате CSV..." << std::endl;
        std::cout << "  Dataset: " << dataset_id << std::endl;
        std::cout << "  Область: " << use_bbox << std::endl;
        std::cout << "  URL: " << url << std::endl;
        std::cout << "  Файл: " << output_file << std::endl;
    }

    bool success = DownloadWithCURL(url, output_file);

    if (success)
    {
        try
        {
            if (fs::exists(output_file) && fs::file_size(output_file) > 0)
            {
                result.file_size = fs::file_size(output_file);
                result.success = true;
                result.error_message = "Успешно";
                if (verbose_)
                {
                    std::cout << "\n✓ Загрузка завершена" << std::endl;
                    std::cout << "  Размер файла: " << FormatFileSize(result.file_size) << std::endl;
                }
            }
            else
            {
                result.success = false;
                result.error_message = "Файл создан, но пустой или не существует";
            }
        }
        catch (const std::exception& e)
        {
            result.success = false;
            result.error_message = "Ошибка проверки файла: " + std::string(e.what());
        }
    }
    else
    {
        result.success = false;
        result.error_message = "Не удалось загрузить файл";
    }

    return result;
}

EMODnetDownloader::ConnectionTestResult EMODnetDownloader::TestConnection(const std::string& erddap_url)
{
    ConnectionTestResult result;
    result.erddap_available = false;
    result.internet_available = false;

    if (verbose_)
    {
        std::cout << "Тестирование соединения с EMODnet ERDDAP..." << std::endl;
    }

    CURL* curl = curl_easy_init();
    if (!curl)
    {
        result.erddap_status = "Не удалось инициализировать CURL";
        return result;
    }

    std::string test_url = "https://8.8.8.8";
    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, test_url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    CURLcode res = curl_easy_perform(curl);
    if (res == CURLE_OK)
    {
        result.internet_available = true;
        if (verbose_)
        {
            std::cout << "Интернет-соединение доступно" << std::endl;
        }
    }
    else
    {
        result.erddap_status = "Нет интернет-соединения: " + std::string(curl_easy_strerror(res));
        if (verbose_)
        {
            std::cout << "Нет интернет-соединения" << std::endl;
        }
        curl_easy_cleanup(curl);
        return result;
    }

    std::string erddap_test_url = erddap_url + "info/index.html";
    response.clear();
    curl_easy_setopt(curl, CURLOPT_URL, erddap_test_url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_NOBODY, 0L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    res = curl_easy_perform(curl);
    if (res == CURLE_OK)
    {
        long http_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        result.http_code = http_code;
        result.response_size = response.size();

        if (http_code == 200)
        {
            result.erddap_available = true;
            result.erddap_status = "Доступен (HTTP 200)";
            if (verbose_)
            {
                std::cout << "ERDDAP сервер доступен" << std::endl;
            }
        }
        else
        {
            result.erddap_status = "Сервер отвечает, но HTTP код: " + std::to_string(http_code);
            if (verbose_)
            {
                std::cout << "ERDDAP сервер отвечает с кодом: " << http_code << std::endl;
            }
        }
    }
    else
    {
        result.erddap_status = "Недоступен: " + std::string(curl_easy_strerror(res));
        if (verbose_)
        {
            std::cout << "ERDDAP сервер недоступен" << std::endl;
        }
    }

    if (result.erddap_available)
    {
        std::string dataset_url = erddap_url + "info/bathymetry_dtm_2024/index.html";
        response.clear();
        curl_easy_setopt(curl, CURLOPT_URL, dataset_url.c_str());
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
        res = curl_easy_perform(curl);

        if (res == CURLE_OK)
        {
            long http_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
            if (http_code == 200)
            {
                result.dataset_status = "Датасет bathymetry_dtm_2024 доступен";
                if (verbose_)
                {
                    std::cout << "Датасет батиметрии доступен" << std::endl;
                }
            }
            else
            {
                result.dataset_status = "Датасет недоступен (HTTP " + std::to_string(http_code) + ")";
                if (verbose_)
                {
                    std::cout << "Датасет батиметрии недоступен" << std::endl;
                }
            }
        }
    }

    curl_easy_cleanup(curl);
    return result;
}

bool EMODnetDownloader::QuickTestConnection(const std::string& erddap_url)
{
    if (verbose_)
    {
        std::cout << "Быстрая проверка соединения..." << std::endl;
    }
    auto result = TestConnection(erddap_url);
    return result.internet_available && result.erddap_available;
}

bool EMODnetDownloader::ValidateBoundingBox(const std::string& bbox, std::string& error)
{
    if (bbox.empty())
    {
        error = "BBOX не может быть пустым";
        return false;
    }

    auto parts = SplitString(bbox, ',');
    if (parts.size() != 4)
    {
        error = "BBOX должен содержать 4 значения (min_lon,min_lat,max_lon,max_lat)";
        return false;
    }

    try
    {
        double min_lon = std::stod(parts[0]);
        double min_lat = std::stod(parts[1]);
        double max_lon = std::stod(parts[2]);
        double max_lat = std::stod(parts[3]);

        if (min_lon < -180.0 || min_lon > 180.0 || max_lon < -180.0 || max_lon > 180.0)
        {
            error = "Долгота должна быть в диапазоне [-180, 180]";
            return false;
        }

        if (min_lat < -90.0 || min_lat > 90.0 || max_lat < -90.0 || max_lat > 90.0)
        {
            error = "Широта должна быть в диапазоне [-90, 90]";
            return false;
        }

        if (min_lon >= max_lon)
        {
            error = "min_lon должен быть меньше max_lon";
            return false;
        }

        if (min_lat >= max_lat)
        {
            error = "min_lat должен быть меньше max_lat";
            return false;
        }

        double width = max_lon - min_lon;
        double height = max_lat - min_lat;

        if (width > 50.0 || height > 50.0)
        {
            error = "Область слишком большая (максимум 50x50 градусов)";
            return false;
        }

        if (width < 0.01 || height < 0.01)
        {
            error = "Область слишком маленькая (минимум 0.01x0.01 градусов)";
            return false;
        }

        return true;
    }
    catch (const std::exception& e)
    {
        error = "Ошибка разбора чисел: " + std::string(e.what());
        return false;
    }
}

bool EMODnetDownloader::IsBoundingBoxOverWater(const std::string& bbox)
{
    if (verbose_)
    {
        std::cout << "Проверка, находится ли область над водой: " << bbox << std::endl;
    }

    double min_lon, min_lat, max_lon, max_lat;
    if (!ParseBoundingBox(bbox, min_lon, min_lat, max_lon, max_lat))
    {
        if (verbose_)
        {
            std::cerr << "Неверный формат BBOX" << std::endl;
        }
        return false;
    }
    bool is_water = false;

    if (min_lon >= -5.0 && max_lon <= 10.0 && min_lat >= 50.0 && max_lat <= 62.0)
    {
        if (verbose_)
        {
            std::cout << "Область в Северном море (вероятно вода)" << std::endl;
        }
        is_water = true;
    }
    else if (min_lon >= 9.0 && max_lon <= 30.0 && min_lat >= 53.0 && max_lat <= 66.0)
    {
        if (verbose_)
        {
            std::cout << "Область в Балтийском море (вероятно вода)" << std::endl;
        }
        is_water = true;
    }
    else if (min_lon >= -6.0 && max_lon <= 36.0 && min_lat >= 30.0 && max_lat <= 46.0)
    {
        if (verbose_)
        {
            std::cout << "Область в Средиземном море (вероятно вода)" << std::endl;
        }
        is_water = true;
    }
    else
    {
        double center_lon = (min_lon + max_lon) / 2.0;
        double center_lat = (min_lat + max_lat) / 2.0;

        if (center_lon >= -40.0 && center_lon <= 20.0 && center_lat >= 30.0 && center_lat <= 70.0)
        {
            is_water = true;
        }
        else if (center_lon >= 28.0 && center_lon <= 42.0 && center_lat >= 41.0 && center_lat <= 48.0)
        {
            is_water = true;
        }

        if (is_water && verbose_)
        {
            std::cout << "Область вероятно над водой" << std::endl;
        }
        else if (verbose_)
        {
            std::cout << "Область может содержать сушу" << std::endl;
        }
    }

    return is_water;
}

void EMODnetDownloader::SetBoundingBox(const std::string& bbox)
{
    current_bbox_ = bbox;
}

void EMODnetDownloader::SetVerbose(bool verbose)
{
    verbose_ = verbose;
}

void EMODnetDownloader::SetTimeout(int timeout_ms)
{
    timeout_ms_ = timeout_ms;
}

void EMODnetDownloader::SetMaxRetries(int retries)
{
    max_retries_ = retries;
}

std::string EMODnetDownloader::FormatFileSize(size_t bytes)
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

bool EMODnetDownloader::ParseBoundingBox(const std::string& bbox,
    double& min_lon, double& min_lat,
    double& max_lon, double& max_lat)
{
    auto parts = SplitString(bbox, ',');
    if (parts.size() != 4)
    {
        return false;
    }

    try
    {
        min_lon = std::stod(parts[0]);
        min_lat = std::stod(parts[1]);
        max_lon = std::stod(parts[2]);
        max_lat = std::stod(parts[3]);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool EMODnetDownloader::DownloadWithCURL(const std::string& url, const std::string& output_file)
{
    CURL* curl = curl_easy_init();
    if (!curl)
    {
        if (verbose_)
        {
            std::cerr << "Ошибка инициализации cURL" << std::endl;
        }
        return false;
    }

    int attempts = 0;
    bool success = false;
    CURLcode res = CURLE_OK;

    while (attempts < max_retries_ && !success)
    {
        if (verbose_ && attempts > 0)
        {
            std::cout << "  Попытка " << (attempts + 1) << "/" << max_retries_ << std::endl;
        }

        FILE* fp = nullptr;
#ifdef _WIN32
        errno_t err = fopen_s(&fp, output_file.c_str(), "wb");
        if (err != 0) fp = nullptr;
#else
        fp = fopen(output_file.c_str(), "wb");
#endif

        if (!fp)
        {
            if (verbose_)
            {
                std::cerr << "Ошибка открытия файла: " << output_file << std::endl;
            }
            curl_easy_cleanup(curl);
            return false;
        }

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteFileCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "EMODnet-Bathymetry-Downloader/2.0");
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeout_ms_);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, connection_timeout_ms_);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 10L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

        res = curl_easy_perform(curl);
        fclose(fp);

        if (res == CURLE_OK)
        {
            success = true;
        }
        else
        {
            attempts++;
            if (attempts < max_retries_)
            {
                int delay_seconds = 5 * attempts;
                std::this_thread::sleep_for(std::chrono::seconds(delay_seconds));
                try
                {
                    fs::remove(output_file);
                }
                catch (...)
                {
                }
            }
        }
    }

    if (!success)
    {
        if (verbose_)
        {
            std::cerr << "Ошибка cURL после " << attempts << " попыток: " << curl_easy_strerror(res) << std::endl;
        }

        try
        {
            fs::remove(output_file);
        }
        catch (...)
        {
        }

        curl_easy_cleanup(curl);
        return false;
    }

    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    double downloaded_size = 0;
    curl_easy_getinfo(curl, CURLINFO_SIZE_DOWNLOAD, &downloaded_size);
    curl_easy_cleanup(curl);

    if (http_code != 200)
    {
        if (verbose_)
        {
            std::cerr << "HTTP ошибка: " << http_code << std::endl;
            if (http_code == 403) std::cerr << "Доступ запрещен" << std::endl;
            if (http_code == 404) std::cerr << "Файл не найден" << std::endl;
            if (http_code == 500) std::cerr << "Внутренняя ошибка сервера" << std::endl;
            if (http_code == 503) std::cerr << "Сервис временно недоступен" << std::endl;
        }

        try
        {
            fs::remove(output_file);
        }
        catch (...)
        {
        }

        return false;
    }

    if (verbose_ && downloaded_size > 0)
    {
        std::cout << "\n  Скачано: " << FormatFileSize(static_cast<size_t>(downloaded_size)) << std::endl;
    }

    return true;
}

std::string EMODnetDownloader::BuildERDDAPURL(const std::string& dataset_id,
    const std::string& format,
    const std::string& variable_name,
    const std::string& bbox,
    int stride) const
{
    double min_lon, min_lat, max_lon, max_lat;
    if (!ParseBoundingBox(bbox, min_lon, min_lat, max_lon, max_lat))
    {
        return "";
    }

    std::ostringstream url;
    url << erddap_base_url_ << "griddap/" << dataset_id << "." << format
        << "?" << variable_name
        << "[(" << min_lat << "):" << stride << ":(" << max_lat << ")]"
        << "[(" << min_lon << "):" << stride << ":(" << max_lon << ")]";

    return url.str();
}

void EMODnetDownloader::InitializeDatasets()
{
    DatasetInfo dtm_2024;
    dtm_2024.id = "bathymetry_dtm_2024";
    dtm_2024.title = "EMODnet Digital Bathymetry (DTM 2024)";
    dtm_2024.description = "Full European Digital Terrain Model 2024";
    dtm_2024.variable_name = "elevation";
    dtm_2024.min_lat = -90.0;
    dtm_2024.max_lat = 90.0;
    dtm_2024.min_lon = -180.0;
    dtm_2024.max_lon = 180.0;
    dtm_2024.lat_resolution = 1.0 / 1200.0;
    dtm_2024.lon_resolution = 1.0 / 1200.0;

    available_datasets_["bathymetry_dtm_2024"] = dtm_2024;

    DatasetInfo dtm_2020;
    dtm_2020.id = "emodnet_bathy_2020_full";
    dtm_2020.title = "EMODnet Digital Bathymetry (DTM 2020)";
    dtm_2020.description = "Full European Digital Terrain Model 2020";
    dtm_2020.variable_name = "elevation";
    dtm_2020.min_lat = -90.0;
    dtm_2020.max_lat = 90.0;
    dtm_2020.min_lon = -180.0;
    dtm_2020.max_lon = 180.0;
    dtm_2020.lat_resolution = 1.0 / 1200.0;
    dtm_2020.lon_resolution = 1.0 / 1200.0;

    available_datasets_["emodnet_bathy_2020_full"] = dtm_2020;
}