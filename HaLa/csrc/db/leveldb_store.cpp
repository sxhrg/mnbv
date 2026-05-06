#include "leveldb_store.hpp"
#include <stdexcept>

namespace hala {
namespace db {

LevelDBStore::LevelDBStore()
    : db_(nullptr), filter_policy_(nullptr) {
    options_.create_if_missing = true;
}

LevelDBStore::~LevelDBStore() {
    close();
}

bool LevelDBStore::open(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (db_) {
        close();
    }

    leveldb::Status status = leveldb::DB::Open(options_, path, &db_);
    return status.ok();
}

void LevelDBStore::close() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (db_) {
        delete db_;
        db_ = nullptr;
    }

    if (filter_policy_) {
        delete filter_policy_;
        filter_policy_ = nullptr;
    }

    cache_.reset();
}

bool LevelDBStore::is_open() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return db_ != nullptr;
}

bool LevelDBStore::put(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return false;
    }

    leveldb::WriteOptions write_options;
    leveldb::Status status = db_->Put(write_options, key, value);
    return status.ok();
}

bool LevelDBStore::put(const std::string& key, const std::vector<uint8_t>& value) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return false;
    }

    leveldb::WriteOptions write_options;
    leveldb::Slice value_slice(reinterpret_cast<const char*>(value.data()), value.size());
    leveldb::Status status = db_->Put(write_options, key, value_slice);
    return status.ok();
}

std::optional<std::string> LevelDBStore::get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return std::nullopt;
    }

    std::string value;
    leveldb::ReadOptions read_options;
    leveldb::Status status = db_->Get(read_options, key, &value);

    if (status.ok()) {
        return value;
    }

    return std::nullopt;
}

std::optional<std::vector<uint8_t>> LevelDBStore::get_bytes(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return std::nullopt;
    }

    std::string value;
    leveldb::ReadOptions read_options;
    leveldb::Status status = db_->Get(read_options, key, &value);

    if (status.ok()) {
        return std::vector<uint8_t>(value.begin(), value.end());
    }

    return std::nullopt;
}

bool LevelDBStore::del(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return false;
    }

    leveldb::WriteOptions write_options;
    leveldb::Status status = db_->Delete(write_options, key);
    return status.ok();
}

bool LevelDBStore::exists(const std::string& key) {
    return get(key).has_value();
}

bool LevelDBStore::put_batch(const std::vector<std::pair<std::string, std::string>>& items) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return false;
    }

    leveldb::WriteBatch batch;
    for (const auto& [key, value] : items) {
        batch.Put(key, value);
    }

    leveldb::WriteOptions write_options;
    leveldb::Status status = db_->Write(write_options, &batch);
    return status.ok();
}

bool LevelDBStore::del_batch(const std::vector<std::string>& keys) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return false;
    }

    leveldb::WriteBatch batch;
    for (const auto& key : keys) {
        batch.Delete(key);
    }

    leveldb::WriteOptions write_options;
    leveldb::Status status = db_->Write(write_options, &batch);
    return status.ok();
}

void LevelDBStore::iterate(IteratorCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return;
    }

    leveldb::ReadOptions read_options;
    leveldb::Iterator* it = db_->NewIterator(read_options);

    for (it->SeekToFirst(); it->Valid(); it->Next()) {
        std::string key = it->key().ToString();
        std::string value = it->value().ToString();

        if (!callback(key, value)) {
            break;
        }
    }

    delete it;
}

void LevelDBStore::iterate_prefix(const std::string& prefix, IteratorCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return;
    }

    leveldb::ReadOptions read_options;
    leveldb::Iterator* it = db_->NewIterator(read_options);

    for (it->Seek(prefix); it->Valid(); it->Next()) {
        std::string key = it->key().ToString();

        if (key.compare(0, prefix.size(), prefix) != 0) {
            break;
        }

        std::string value = it->value().ToString();
        if (!callback(key, value)) {
            break;
        }
    }

    delete it;
}

void LevelDBStore::iterate_range(const std::string& start, const std::string& end,
                                IteratorCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return;
    }

    leveldb::ReadOptions read_options;
    leveldb::Iterator* it = db_->NewIterator(read_options);

    for (it->Seek(start); it->Valid(); it->Next()) {
        std::string key = it->key().ToString();

        if (key >= end) {
            break;
        }

        std::string value = it->value().ToString();
        if (!callback(key, value)) {
            break;
        }
    }

    delete it;
}

size_t LevelDBStore::size() const {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return 0;
    }

    size_t count = 0;
    leveldb::ReadOptions read_options;
    leveldb::Iterator* it = db_->NewIterator(read_options);

    for (it->SeekToFirst(); it->Valid(); it->Next()) {
        ++count;
    }

    delete it;
    return count;
}

std::string LevelDBStore::get_property(const std::string& property) const {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return "";
    }

    std::string value;
    db_->GetProperty(property, &value);
    return value;
}

void LevelDBStore::compact() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (db_) {
        db_->CompactRange(nullptr, nullptr);
    }
}

void LevelDBStore::flush() {
    // LevelDB自动管理刷新
}

void LevelDBStore::set_cache_size(size_t size_mb) {
    cache_ = std::shared_ptr<leveldb::Cache>(
        leveldb::NewLRUCache(size_mb * 1024 * 1024));
    options_.block_cache = cache_.get();
}

void LevelDBStore::set_write_buffer_size(size_t size_mb) {
    options_.write_buffer_size = size_mb * 1024 * 1024;
}

void LevelDBStore::set_max_open_files(int max_files) {
    options_.max_open_files = max_files;
}

void LevelDBStore::enable_compression(bool enable) {
    options_.compression = enable ? leveldb::kSnappyCompression : leveldb::kNoCompression;
}

void LevelDBStore::enable_bloom_filter(int bits_per_key) {
    if (filter_policy_) {
        delete filter_policy_;
    }
    filter_policy_ = leveldb::NewBloomFilterPolicy(bits_per_key);
    options_.filter_policy = filter_policy_;
}

std::unique_ptr<ISnapshot> LevelDBStore::create_snapshot() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return nullptr;
    }

    const leveldb::Snapshot* snapshot = db_->GetSnapshot();
    return std::make_unique<LevelDBSnapshot>(db_, snapshot);
}

void LevelDBStore::check_status(const leveldb::Status& status, const std::string& operation) {
    if (!status.ok()) {
        throw std::runtime_error(operation + " failed: " + status.ToString());
    }
}

// LevelDBSnapshot实现
LevelDBSnapshot::LevelDBSnapshot(leveldb::DB* db, const leveldb::Snapshot* snapshot)
    : db_(db), snapshot_(snapshot) {}

LevelDBSnapshot::~LevelDBSnapshot() {
    if (db_ && snapshot_) {
        db_->ReleaseSnapshot(snapshot_);
    }
}

std::optional<std::string> LevelDBSnapshot::get(const std::string& key) {
    if (!db_ || !snapshot_) {
        return std::nullopt;
    }

    std::string value;
    leveldb::ReadOptions read_options;
    read_options.snapshot = snapshot_;
    leveldb::Status status = db_->Get(read_options, key, &value);

    if (status.ok()) {
        return value;
    }

    return std::nullopt;
}

// WriteBatch实现
void WriteBatch::put(const std::string& key, const std::string& value) {
    puts_.emplace_back(key, value);
}

void WriteBatch::put(const std::string& key, const std::vector<uint8_t>& value) {
    std::string str_value(value.begin(), value.end());
    puts_.emplace_back(key, str_value);
}

void WriteBatch::del(const std::string& key) {
    deletes_.push_back(key);
}

void WriteBatch::clear() {
    puts_.clear();
    deletes_.clear();
}

} // namespace db
} // namespace hala
