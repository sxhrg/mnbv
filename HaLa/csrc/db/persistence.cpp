#include "persistence.hpp"
#include "leveldb_store.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <openssl/sha.h>

namespace hala {
namespace db {

CheckpointManager::CheckpointManager(const std::string& checkpoint_dir)
    : checkpoint_dir_(checkpoint_dir) {

    // 创建检查点目录
    std::filesystem::create_directories(checkpoint_dir_);

    // 初始化元数据存储
    metadata_store_ = std::make_unique<LevelDBStore>();
    metadata_store_->open(checkpoint_dir_ + "/metadata");
}

CheckpointManager::~CheckpointManager() {
    if (metadata_store_) {
        metadata_store_->close();
    }
}

std::string CheckpointManager::create_checkpoint(const std::vector<uint8_t>& data,
                                                 CheckpointType type) {
    std::string checkpoint_id = generate_checkpoint_id();
    std::string checkpoint_path = get_checkpoint_path(checkpoint_id);

    // 写入检查点数据
    std::ofstream file(checkpoint_path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Failed to create checkpoint file");
    }

    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();

    // 创建元数据
    CheckpointMetadata metadata;
    metadata.id = checkpoint_id;
    metadata.type = type;
    metadata.timestamp = std::chrono::system_clock::now();
    metadata.data_size = data.size();
    metadata.checksum = compute_checksum(data);

    // 保存元数据
    SerializationBuffer buffer;
    metadata.serialize(buffer);
    metadata_store_->put(get_metadata_key(checkpoint_id), buffer.data());

    return checkpoint_id;
}

std::vector<uint8_t> CheckpointManager::restore_checkpoint(const std::string& checkpoint_id) {
    std::string checkpoint_path = get_checkpoint_path(checkpoint_id);

    std::ifstream file(checkpoint_path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Checkpoint not found");
    }

    file.seekg(0, std::ios::end);
    size_t size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> data(size);
    file.read(reinterpret_cast<char*>(data.data()), size);

    // 验证校验和
    auto metadata_data = metadata_store_->get_bytes(get_metadata_key(checkpoint_id));
    if (metadata_data) {
        SerializationBuffer buffer(*metadata_data);
        CheckpointMetadata metadata;
        metadata.deserialize(buffer);

        std::string checksum = compute_checksum(data);
        if (checksum != metadata.checksum) {
            throw std::runtime_error("Checkpoint checksum mismatch");
        }
    }

    return data;
}

std::vector<CheckpointMetadata> CheckpointManager::list_checkpoints() const {
    std::vector<CheckpointMetadata> checkpoints;

    metadata_store_->iterate([&](const std::string& key, const std::string& value) {
        if (key.find("checkpoint:") == 0) {
            std::vector<uint8_t> data(value.begin(), value.end());
            SerializationBuffer buffer(data);
            CheckpointMetadata metadata;
            metadata.deserialize(buffer);
            checkpoints.push_back(metadata);
        }
        return true;
    });

    // 按时间戳排序
    std::sort(checkpoints.begin(), checkpoints.end(),
             [](const CheckpointMetadata& a, const CheckpointMetadata& b) {
                 return a.timestamp > b.timestamp;
             });

    return checkpoints;
}

bool CheckpointManager::delete_checkpoint(const std::string& checkpoint_id) {
    std::string checkpoint_path = get_checkpoint_path(checkpoint_id);

    // 删除文件
    std::filesystem::remove(checkpoint_path);

    // 删除元数据
    return metadata_store_->del(get_metadata_key(checkpoint_id));
}

void CheckpointManager::cleanup_old_checkpoints(size_t keep_count) {
    auto checkpoints = list_checkpoints();

    if (checkpoints.size() <= keep_count) {
        return;
    }

    // 删除旧的检查点
    for (size_t i = keep_count; i < checkpoints.size(); ++i) {
        delete_checkpoint(checkpoints[i].id);
    }
}

bool CheckpointManager::verify_checkpoint(const std::string& checkpoint_id) {
    try {
        auto data = restore_checkpoint(checkpoint_id);
        return true;
    } catch (...) {
        return false;
    }
}

std::string CheckpointManager::merge_checkpoints(const std::vector<std::string>& checkpoint_ids) {
    if (checkpoint_ids.empty()) {
        throw std::runtime_error("No checkpoints to merge");
    }

    // 加载第一个检查点作为基础
    std::vector<uint8_t> merged_data = restore_checkpoint(checkpoint_ids[0]);

    // 应用后续的增量检查点
    for (size_t i = 1; i < checkpoint_ids.size(); ++i) {
        auto delta = restore_checkpoint(checkpoint_ids[i]);
        merged_data = DeltaSerializer::apply_delta(merged_data, delta);
    }

    // 创建新的完整检查点
    return create_checkpoint(merged_data, CheckpointType::FULL);
}

std::string CheckpointManager::generate_checkpoint_id() const {
    auto now = std::chrono::system_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();

    std::ostringstream oss;
    oss << "cp_" << timestamp;
    return oss.str();
}

std::string CheckpointManager::compute_checksum(const std::vector<uint8_t>& data) const {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(data.data(), data.size(), hash);

    std::ostringstream oss;
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
        oss << std::hex << std::setw(2) << std::setfill('0')
            << static_cast<int>(hash[i]);
    }

    return oss.str();
}

std::string CheckpointManager::get_checkpoint_path(const std::string& checkpoint_id) const {
    return checkpoint_dir_ + "/" + checkpoint_id + ".dat";
}

std::string CheckpointManager::get_metadata_key(const std::string& checkpoint_id) const {
    return "checkpoint:" + checkpoint_id;
}

// SnapshotManager实现
SnapshotManager::SnapshotManager(IDatabase& db)
    : db_(db), snapshot_dir_("snapshots") {
    std::filesystem::create_directories(snapshot_dir_);
}

std::string SnapshotManager::create_snapshot(const std::string& name) {
    auto now = std::chrono::system_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();

    std::string snapshot_id = name.empty() ?
        "snapshot_" + std::to_string(timestamp) : name;

    std::string snapshot_path = snapshot_dir_ + "/" + snapshot_id + ".db";

    // 使用SQLite的备份API
    if (auto* sqlite_db = dynamic_cast<SQLiteDatabase*>(&db_)) {
        sqlite_db->backup(snapshot_path);
    }

    return snapshot_id;
}

bool SnapshotManager::restore_snapshot(const std::string& snapshot_id) {
    std::string snapshot_path = snapshot_dir_ + "/" + snapshot_id + ".db";

    if (!std::filesystem::exists(snapshot_path)) {
        return false;
    }

    if (auto* sqlite_db = dynamic_cast<SQLiteDatabase*>(&db_)) {
        return sqlite_db->restore(snapshot_path);
    }

    return false;
}

std::vector<std::string> SnapshotManager::list_snapshots() const {
    std::vector<std::string> snapshots;

    for (const auto& entry : std::filesystem::directory_iterator(snapshot_dir_)) {
        if (entry.path().extension() == ".db") {
            snapshots.push_back(entry.path().stem().string());
        }
    }

    return snapshots;
}

bool SnapshotManager::delete_snapshot(const std::string& snapshot_id) {
    std::string snapshot_path = snapshot_dir_ + "/" + snapshot_id + ".db";
    return std::filesystem::remove(snapshot_path);
}

SnapshotManager::SnapshotDiff SnapshotManager::compare_snapshots(
    const std::string& snapshot1,
    const std::string& snapshot2) {

    SnapshotDiff diff;

    // 这里需要实现具体的比较逻辑
    // 可以通过查询两个快照的schema信息来比较

    return diff;
}

} // namespace db
} // namespace hala
