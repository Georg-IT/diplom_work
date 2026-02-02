#ifndef EMODNET_INTERFACE_H
#define EMODNET_INTERFACE_H
#include <string>
class EMODnetInterface
{
public:
    EMODnetInterface();
    ~EMODnetInterface();
    void Run();
private:
    void ShowDownloadMenu();
    void ShowDataMenu();
    void ShowSettingsMenu();
    void DownloadWithCustomBoundingBox();
    void DownloadWithStandardBoundingBox();
    void TestConnection();
    void DownloadBathymetry();
    void ShowDownloadedFiles();
    void TestPathFinding();
    void ChangeOutputDirectory();
    void ChangeTimeoutSettings();
    void ChangeRetrySettings();
    void ShowCurrentSettings();
    std::string current_bbox_;
    std::string output_dir_;
    class EMODnetDownloader* downloader_;
};
#endif 