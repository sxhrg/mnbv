#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hola::ml {

struct DatasetEntry {
    std::string path;
    std::string label;
    i64 size_bytes = 0;
    std::string checksum;
};

class DatasetManifest {
public:
    Status add(DatasetEntry entry);
    Status remove(std::string_view path);
    const DatasetEntry* find(std::string_view path) const;
    std::span<const DatasetEntry> entries() const;
    std::vector<const DatasetEntry*> filter_by_label(std::string_view label) const;
    i64 total_size_bytes() const;
    i32 count() const;
    Status save_json(std::string_view path) const;
    Status load_json(std::string_view path);
    void clear();

private:
    std::vector<DatasetEntry> entries_;
};

} // namespace hola::ml
