#include "plugin_marketplace.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <ctime>
#include <filesystem>

namespace fs = std::filesystem;

namespace hala {
namespace plugin {

// LocalPluginMarketplace implementation
LocalPluginMarketplace::LocalPluginMarketplace()
    : marketplace_url_("https://plugins.hala.org")
    , install_directory_("./plugins")
    , cache_directory_("./cache/plugins")
{
    loadInstalledPlugins();
}

LocalPluginMarketplace::LocalPluginMarketplace(const std::string& marketplace_url)
    : marketplace_url_(marketplace_url)
    , install_directory_("./plugins")
    , cache_directory_("./cache/plugins")
{
    loadInstalledPlugins();
}

LocalPluginMarketplace::~LocalPluginMarketplace() = default;

std::vector<PluginPackage> LocalPluginMarketplace::searchPlugins(const std::string& query) {
    // TODO: Implement actual marketplace search
    std::vector<PluginPackage> results;
    return results;
}

std::vector<PluginPackage> LocalPluginMarketplace::listPlugins(int page, int page_size) {
    // TODO: Implement actual marketplace listing
    std::vector<PluginPackage> results;
    return results;
}

std::vector<PluginPackage> LocalPluginMarketplace::getPluginsByCategory(const std::string& category) {
    // TODO: Implement category filtering
    std::vector<PluginPackage> results;
    return results;
}

std::vector<PluginPackage> LocalPluginMarketplace::getPluginsByTag(const std::string& tag) {
    // TODO: Implement tag filtering
    std::vector<PluginPackage> results;
    return results;
}

PluginPackage LocalPluginMarketplace::getPluginInfo(const std::string& plugin_id) {
    // TODO: Implement plugin info retrieval
    PluginPackage package;
    package.id = plugin_id;
    return package;
}

bool LocalPluginMarketplace::installPlugin(const std::string& plugin_id,
                                          InstallProgressCallback progress_callback) {
    // Get plugin info
    PluginPackage package = getPluginInfo(plugin_id);
    if (package.id.empty()) {
        return false;
    }

    // Check if already installed
    if (isInstalled(plugin_id)) {
        return false;
    }

    // Create install directory
    std::string install_path = getPluginInstallPath(plugin_id);
    try {
        fs::create_directories(install_path);
    } catch (const std::exception&) {
        return false;
    }

    // Download package
    if (progress_callback) {
        progress_callback("Downloading plugin...", 10);
    }

    std::string cache_path = cache_directory_ + "/" + plugin_id + ".zip";
    if (!downloadFile(package.download_url, cache_path, nullptr)) {
        return false;
    }

    // Verify package
    if (progress_callback) {
        progress_callback("Verifying package...", 50);
    }

    if (!verifyPackage(cache_path, package.checksum)) {
        fs::remove(cache_path);
        return false;
    }

    // Extract package
    if (progress_callback) {
        progress_callback("Installing plugin...", 70);
    }

    if (!extractPackage(cache_path, install_path)) {
        fs::remove(cache_path);
        fs::remove_all(install_path);
        return false;
    }

    // Save installation info
    PluginInstallInfo info;
    info.plugin_id = plugin_id;
    info.install_path = install_path;
    info.installed_version = package.version;
    info.status = InstallStatus::Installed;
    info.install_time = std::time(nullptr);
    info.last_update_time = info.install_time;

    saveInstallInfo(info);
    installed_plugins_[plugin_id] = info;

    if (progress_callback) {
        progress_callback("Installation complete", 100);
    }

    // Clean up cache
    fs::remove(cache_path);

    return true;
}

bool LocalPluginMarketplace::uninstallPlugin(const std::string& plugin_id) {
    if (!isInstalled(plugin_id)) {
        return false;
    }

    std::string install_path = getPluginInstallPath(plugin_id);
    try {
        fs::remove_all(install_path);
    } catch (const std::exception&) {
        return false;
    }

    installed_plugins_.erase(plugin_id);
    return true;
}

bool LocalPluginMarketplace::updatePlugin(const std::string& plugin_id,
                                         InstallProgressCallback progress_callback) {
    if (!isInstalled(plugin_id)) {
        return false;
    }

    // Uninstall old version
    if (!uninstallPlugin(plugin_id)) {
        return false;
    }

    // Install new version
    return installPlugin(plugin_id, progress_callback);
}

std::vector<std::string> LocalPluginMarketplace::checkForUpdates() {
    std::vector<std::string> updates;

    for (const auto& pair : installed_plugins_) {
        PluginPackage package = getPluginInfo(pair.first);
        if (VersionChecker::compare(package.version, pair.second.installed_version) > 0) {
            updates.push_back(pair.first);
        }
    }

    return updates;
}

bool LocalPluginMarketplace::updateAllPlugins(InstallProgressCallback progress_callback) {
    auto updates = checkForUpdates();
    bool all_success = true;

    for (size_t i = 0; i < updates.size(); ++i) {
        if (progress_callback) {
            int progress = static_cast<int>((i * 100) / updates.size());
            progress_callback("Updating " + updates[i], progress);
        }

        if (!updatePlugin(updates[i], nullptr)) {
            all_success = false;
        }
    }

    return all_success;
}

std::vector<PluginInstallInfo> LocalPluginMarketplace::getInstalledPlugins() {
    std::vector<PluginInstallInfo> plugins;
    for (const auto& pair : installed_plugins_) {
        plugins.push_back(pair.second);
    }
    return plugins;
}

PluginInstallInfo LocalPluginMarketplace::getInstallInfo(const std::string& plugin_id) {
    auto it = installed_plugins_.find(plugin_id);
    if (it != installed_plugins_.end()) {
        return it->second;
    }
    return PluginInstallInfo();
}

bool LocalPluginMarketplace::isInstalled(const std::string& plugin_id) {
    return installed_plugins_.find(plugin_id) != installed_plugins_.end();
}

void LocalPluginMarketplace::setMarketplaceUrl(const std::string& url) {
    marketplace_url_ = url;
}

void LocalPluginMarketplace::setInstallDirectory(const std::string& path) {
    install_directory_ = path;
}

void LocalPluginMarketplace::setCacheDirectory(const std::string& path) {
    cache_directory_ = path;
}

bool LocalPluginMarketplace::verifyPackage(const std::string& package_path,
                                          const std::string& checksum) {
    // TODO: Implement checksum verification
    return true;
}

bool LocalPluginMarketplace::extractPackage(const std::string& package_path,
                                           const std::string& dest_path) {
    // TODO: Implement package extraction (ZIP)
    return true;
}

bool LocalPluginMarketplace::downloadFile(const std::string& url,
                                         const std::string& dest_path,
                                         DownloadProgressCallback progress_callback) {
    // TODO: Implement file download
    return true;
}

bool LocalPluginMarketplace::saveInstallInfo(const PluginInstallInfo& info) {
    // TODO: Implement installation info persistence
    return true;
}

bool LocalPluginMarketplace::loadInstalledPlugins() {
    // TODO: Implement loading installed plugins from disk
    return true;
}

std::string LocalPluginMarketplace::getPluginInstallPath(const std::string& plugin_id) {
    return install_directory_ + "/" + plugin_id;
}

// PluginPackageBuilder implementation
PluginPackageBuilder::PluginPackageBuilder() {
    package_.version = {1, 0, 0};
}

PluginPackageBuilder& PluginPackageBuilder::setName(const std::string& name) {
    package_.name = name;
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::setDescription(const std::string& description) {
    package_.description = description;
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::setAuthor(const std::string& author) {
    package_.author = author;
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::setLicense(const std::string& license) {
    package_.license = license;
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::setVersion(const HaLaVersion& version) {
    package_.version = version;
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::setHomepage(const std::string& homepage) {
    package_.homepage = homepage;
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::setRepository(const std::string& repository) {
    package_.repository = repository;
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::addTag(const std::string& tag) {
    package_.tags.push_back(tag);
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::addDependency(const HaLaPluginDependency& dependency) {
    package_.dependencies.push_back(dependency);
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::addFile(const std::string& source_path,
                                                    const std::string& dest_path) {
    files_.push_back({source_path, dest_path});
    return *this;
}

PluginPackageBuilder& PluginPackageBuilder::addDirectory(const std::string& source_path,
                                                         const std::string& dest_path) {
    // TODO: Recursively add all files in directory
    return *this;
}

bool PluginPackageBuilder::build(const std::string& output_path) {
    // TODO: Implement package building (create ZIP with manifest)
    return true;
}

// PluginUpdateChecker implementation
PluginUpdateChecker::PluginUpdateChecker(PluginMarketplace* marketplace)
    : marketplace_(marketplace)
    , auto_update_enabled_(false)
    , check_interval_hours_(24)
{
}

std::vector<PluginUpdateChecker::UpdateInfo> PluginUpdateChecker::checkForUpdates(
    const std::vector<std::string>& plugin_ids)
{
    std::vector<UpdateInfo> updates;

    for (const auto& plugin_id : plugin_ids) {
        auto install_info = marketplace_->getInstallInfo(plugin_id);
        if (install_info.plugin_id.empty()) {
            continue;
        }

        auto update_info = checkPluginUpdate(plugin_id, install_info.installed_version);
        if (VersionChecker::compare(update_info.latest_version, update_info.current_version) > 0) {
            updates.push_back(update_info);
        }
    }

    return updates;
}

PluginUpdateChecker::UpdateInfo PluginUpdateChecker::checkPluginUpdate(
    const std::string& plugin_id,
    const HaLaVersion& current_version)
{
    UpdateInfo info;
    info.plugin_id = plugin_id;
    info.current_version = current_version;
    info.critical = false;

    auto package = marketplace_->getPluginInfo(plugin_id);
    info.latest_version = package.version;
    info.changelog = package.changelog;

    return info;
}

void PluginUpdateChecker::setAutoUpdateEnabled(bool enabled) {
    auto_update_enabled_ = enabled;
}

void PluginUpdateChecker::setCheckInterval(int hours) {
    check_interval_hours_ = hours;
}

} // namespace plugin
} // namespace hala
