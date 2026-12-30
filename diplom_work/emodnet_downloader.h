#ifndef EMODNET_DOWNLOADER_H
#define EMODNET_DOWNLOADER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include <memory>
#include <utility>
#include <set>
#include <ctime>
#include <functional>
#include <curl/curl.h>
#include <QtCore/QObject>

class EMODnetDownloader : public QObject
{
    Q_OBJECT
public:
    EMODnetDownloader();
    explicit EMODnetDownloader(const std::string& bbox);
    ~EMODnetDownloader();

    struct BathymetryData
    {
        std::vector<double> latitudes;
        std::vector<double> longitudes;
        std::vector<std::vector<double>> depths;
        double lat_step = 0.0;
        double lon_step = 0.0;
        double min_depth = 0.0;
        double max_depth = 0.0;
        size_t lat_count = 0;
        size_t lon_count = 0;
        BathymetryData() = default;
        BathymetryData(const BathymetryData&) = default;
        BathymetryData& operator=(const BathymetryData&) = default;
    };

    struct DownloadResult
    {
        std::string dataset_id;
        bool success = false;
        std::string error_message;
        size_t file_size = 0;
        std::string file_path;
        int downloaded_parts = 0;
        int total_parts = 0;
        DownloadResult() = default;
    };

    struct DatasetInfo
    {
        std::string id;
        std::string title;
        std::string description;
        std::string variable_name;
        double min_lat = -90.0;
        double max_lat = 90.0;
        double min_lon = -180.0;
        double max_lon = 180.0;
        double lat_resolution = 1.0 / 1200.0;
        double lon_resolution = 1.0 / 1200.0;
        std::string erddap_url;
        std::string wfs_url;
        std::string wfs_layer;
        DatasetInfo() = default;
    };

    struct ConnectionTestResult
    {
        bool internet_available = false;
        bool erddap_available = false;
        std::string erddap_status;
        std::string dataset_status;
        std::string error_message;
        long http_code = 0;
        size_t response_size = 0;
        ConnectionTestResult() = default;
    };

    DownloadResult DownloadBathymetryCSV(const std::string& dataset_id,
        const std::string& output_dir,
        const std::string& bbox = "");

    ConnectionTestResult TestConnection(const std::string& erddap_url = "https://erddap.emodnet.eu/erddap/");
    bool QuickTestConnection(const std::string& erddap_url = "https://erddap.emodnet.eu/erddap/");
    bool ValidateBoundingBox(const std::string& bbox, std::string& error);
    bool IsBoundingBoxOverWater(const std::string& bbox);

    void SetBoundingBox(const std::string& bbox);
    void SetVerbose(bool verbose);
    void SetTimeout(int timeout_ms);
    void SetMaxRetries(int retries);

    std::string GetCurrentBoundingBox() const { return current_bbox_; }
    int GetTimeout() const { return timeout_ms_; }
    int GetMaxRetries() const { return max_retries_; }
    bool IsVerbose() const { return verbose_; }
    std::string GetERDDAPBaseURL() const { return erddap_base_url_; }

    static std::string FormatFileSize(size_t bytes);
    static bool ParseBoundingBox(const std::string& bbox,
        double& min_lon, double& min_lat,
        double& max_lon, double& max_lat);
signals:
    void progress(int percent, const QString& status);
private:
    bool DownloadWithCURL(const std::string& url, const std::string& output_file);
    std::string BuildERDDAPURL(const std::string& dataset_id,
        const std::string& format,
        const std::string& variable_name,
        const std::string& bbox,
        int stride = 1) const;

    void InitializeDatasets();

    struct CacheEntry
    {
        std::string bbox;
        std::string dataset_id;
        std::string file_path;
        size_t file_size;
        time_t timestamp;
    };

    static constexpr size_t MAX_CACHE_SIZE = 10;
    std::vector<CacheEntry> download_cache_;
    std::string current_bbox_;
    bool verbose_ = true;
    int timeout_ms_ = 1800000;
    int max_retries_ = 5;
    int connection_timeout_ms_ = 300000;
    int low_speed_limit_ = 10240;
    int low_speed_time_ = 600;
    bool test_mode_ = false;
    std::string erddap_base_url_ = "https://erddap.emodnet.eu/erddap/";
    std::string default_dataset_ = "bathymetry_dtm_2024";
    std::map<std::string, DatasetInfo> available_datasets_;
};

#endif