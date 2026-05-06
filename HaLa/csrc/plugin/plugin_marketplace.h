#ifndef HALA_PLUGIN_MARKETPLACE_H
#define HALA_PLUGIN_MARKETPLACE_H

#include "plugin_api.h"
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>

namespace hala {
namespace plugin {

// Plugin package information
struct PluginPackage {
    std::string id;
    std::string name;
    std::string description;
    std::string author;
    std::string license;
    HaLaVersion version;
    std::string download_url;
    std::string homepage;
    std::string repository;
    size_t download_count;
    float rating;
    std::vector<std::string> tags;
    std::vector<std::string> screenshots;
    std::string changelog;
    size_t package_size;
    std::string checksum;
    std::vector<HaLaPluginDependency> dependencies;
};

// Plugin installation status
enum class InstallStatus {
    NotInstalled,
    Downloading,
    Installing,
    Installed,
    UpdateAvailable,
    Failed
};

// Plugin installation info
struct PluginInstallInfo {
    std::string plugin_id;
    std::string install_path;
    HaLaVersion installed_version;
    InstallStatus status;
    std::string error_message;
    time_t install_time;
    time_t last_update_time;
};

// Download progress callback
using DownloadProgressCallback = std::function<void(size_t downloaded, size_t total)>;

// Installation progress callback
using InstallProgressCallback = std::function<void(const std::string& status, int progress)>;

// Plugin marketplace interface
class PluginMarketplace {
public:
    virtual ~PluginMarketplace() = default;

    // Search and browse
    virtual std::vector<PluginPackage> searchPlugins(const std::string& query) = 0;
    virtual std::vector<PluginPackage> listPlugins(int page = 0, int page_size = 20) = 0;
    virtual std::vector<PluginPackage> getPluginsByCategory(const std::string& category) = 0;
    virtual std::vector<PluginPackage> getPluginsByTag(const std::string& tag) = 0;
    virtual PluginPackage getPluginInfo(const std::string& plugin_id) = 0;

    // Installation
    virtual bool installPlugin(const std::string& plugin_id,
                              InstallProgressCallback progress_callback = nullptr) = 0;
    virtual bool uninstallPlugin(const std::string& plugin_id) = 0;
    virtual bool updatePlugin(const std::string& plugin_id,
                             InstallProgressCallback progress_callback = nullptr) = 0;

    // Updates
    virtual std::vector<std::string> checkForUpdates() = 0;
    virtual bool updateAllPlugins(InstallProgressCallback progress_callback = nullptr) = 0;

    // Installation info
    virtual std::vector<PluginInstallInfo> getInstalledPlugins() = 0;
    virtual PluginInstallInfo getInstallInfo(const std::string& plugin_id) = 0;
    virtual bool isInstalled(const std::string& plugin_id) = 0;

    // Configuration
    virtual void setMarketplaceUrl(const std::string& url) = 0;
    virtual void setInstallDirectory(const std::string& path) = 0;
    virtual void setCacheDirectory(const std::string& path) = 0;
};

// Local plugin marketplace implementation
class LocalPluginMarketplace : public PluginMarketplace {
public:
    LocalPluginMarketplace();
    explicit LocalPluginMarketplace(const std::string& marketplace_url);
    ~LocalPluginMarketplace() override;

    // Search and browse
    std::vector<PluginPackage> searchPlugins(const std::string& query) override;
    std::vector<PluginPackage> listPlugins(int page = 0, int page_size = 20) override;
    std::vector<PluginPackage> getPluginsByCategory(const std::string& category) override;
    std::vector<PluginPackage> getPluginsByTag(const std::string& tag) override;
    PluginPackage getPluginInfo(const std::string& plugin_id) override;

    // Installation
    bool installPlugin(const std::string& plugin_id,
                      InstallProgressCallback progress_callback = nullptr) override;
    bool uninstallPlugin(const std::string& plugin_id) override;
    bool updatePlugin(const std::string& plugin_id,
                     InstallProgressCallback progress_callback = nullptr) override;

    // Updates
    std::vector<std::string> checkForUpdates() override;
    bool updateAllPlugins(InstallProgressCallback progress_callback = nullptr) override;

    // Installation info
    std::vector<PluginInstallInfo> getInstalledPlugins() override;
    PluginInstallInfo getInstallInfo(const std::string& plugin_id) override;
    bool isInstalled(const std::string& plugin_id) override;

    // Configuration
    void setMarketplaceUrl(const std::string& url) override;
    void setInstallDirectory(const std::string& path) override;
    void setCacheDirectory(const std::string& path) override;

    // Additional methods
    bool verifyPackage(const std::string& package_path, const std::string& checksum);
    bool extractPackage(const std::string& package_path, const std::string& dest_path);

private:
    std::string marketplace_url_;
    std::string install_directory_;
    std::string cache_directory_;
    std::map<std::string, PluginInstallInfo> installed_plugins_;

    bool downloadFile(const std::string& url, const std::string& dest_path,
                     DownloadProgressCallback progress_callback);
    bool saveInstallInfo(const PluginInstallInfo& info);
    bool loadInstalledPlugins();
    std::string getPluginInstallPath(const std::string& plugin_id);
};

// Plugin package builder
class PluginPackageBuilder {
public:
    PluginPackageBuilder();

    // Set package information
    PluginPackageBuilder& setName(const std::string& name);
    PluginPackageBuilder& setDescription(const std::string& description);
    PluginPackageBuilder& setAuthor(const std::string& author);
    PluginPackageBuilder& setLicense(const std::string& license);
    PluginPackageBuilder& setVersion(const HaLaVersion& version);
    PluginPackageBuilder& setHomepage(const std::string& homepage);
    PluginPackageBuilder& setRepository(const std::string& repository);
    PluginPackageBuilder& addTag(const std::string& tag);
    PluginPackageBuilder& addDependency(const HaLaPluginDependency& dependency);

    // Add files
    PluginPackageBuilder& addFile(const std::string& source_path, const std::string& dest_path);
    PluginPackageBuilder& addDirectory(const std::string& source_path, const std::string& dest_path);

    // Build package
    bool build(const std::string& output_path);

private:
    PluginPackage package_;
    std::vector<std::pair<std::string, std::string>> files_;
};

// Plugin update checker
class PluginUpdateChecker {
public:
    PluginUpdateChecker(PluginMarketplace* marketplace);

    // Check for updates
    struct UpdateInfo {
        std::string plugin_id;
        HaLaVersion current_version;
        HaLaVersion latest_version;
        std::string changelog;
        bool critical;
    };

    std::vector<UpdateInfo> checkForUpdates(const std::vector<std::string>& plugin_ids);
    UpdateInfo checkPluginUpdate(const std::string& plugin_id, const HaLaVersion& current_version);

    // Auto-update configuration
    void setAutoUpdateEnabled(bool enabled);
    bool isAutoUpdateEnabled() const { return auto_update_enabled_; }

    void setCheckInterval(int hours);
    int getCheckInterval() const { return check_interval_hours_; }

private:
    PluginMarketplace* marketplace_;
    bool auto_update_enabled_;
    int check_interval_hours_;
};

} // namespace plugin
} // namespace hala

#endif // HALA_PLUGIN_MARKETPLACE_H
