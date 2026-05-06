// hola/notebook/variable_snapshot.cpp - VariableInfo, VariableSnapshot 实现
#include "hola/notebook/variable_snapshot.h"
#include "hola/core/logger.h"

#include <chrono>
#include <algorithm>

namespace hola::notebook {

// ---------------------------------------------------------------------------
// 内部工具
// ---------------------------------------------------------------------------

static i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static bool skip_if_nested(JsonReader& r, JsonReader::Token tok) {
    if (tok == JsonReader::Token::ObjectBegin || tok == JsonReader::Token::ArrayBegin) {
        auto s = r.skip_value();
        return s.ok();
    }
    return true;
}

// ---------------------------------------------------------------------------
// VariableInfo - serialize
// ---------------------------------------------------------------------------

Status VariableInfo::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("name",       name);
    w.write("type",       static_cast<i64>(type));
    w.write("type_name",  type_name);
    w.write("shape_desc", shape_desc);
    w.write("size_bytes", static_cast<i64>(size_bytes));
    w.write("preview",    preview);
    w.write("is_large",   is_large);
    w.end_object();
    return {};
}

// ---------------------------------------------------------------------------
// VariableInfo - deserialize
// ---------------------------------------------------------------------------

Result<VariableInfo> VariableInfo::deserialize(JsonReader& r) {
    // 调用方已经调用了 r.next() 并得到 ObjectBegin
    VariableInfo info;

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok == JsonReader::Token::End || tok == JsonReader::Token::Error)
            return Status::parse_error("VariableInfo: unexpected end", "notebook");
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("VariableInfo: expected key", "notebook");

        std::string key(r.string_value());
        tok = r.next();

        if (key == "name") {
            if (tok == JsonReader::Token::String)
                info.name = std::string(r.string_value());
        } else if (key == "type") {
            if (tok == JsonReader::Token::Number)
                info.type = static_cast<VariableType>(r.integer_value());
        } else if (key == "type_name") {
            if (tok == JsonReader::Token::String)
                info.type_name = std::string(r.string_value());
        } else if (key == "shape_desc") {
            if (tok == JsonReader::Token::String)
                info.shape_desc = std::string(r.string_value());
        } else if (key == "size_bytes") {
            if (tok == JsonReader::Token::Number)
                info.size_bytes = static_cast<u64>(r.integer_value());
        } else if (key == "preview") {
            if (tok == JsonReader::Token::String)
                info.preview = std::string(r.string_value());
        } else if (key == "is_large") {
            if (tok == JsonReader::Token::Bool)
                info.is_large = r.bool_value();
        } else {
            skip_if_nested(r, tok);
        }
    }

    if (r.has_error())
        return Status::parse_error(r.error_message(), "notebook");

    return info;
}

// ---------------------------------------------------------------------------
// VariableSnapshot - 构造函数
// ---------------------------------------------------------------------------

VariableSnapshot::VariableSnapshot()
    : id_(SnapshotId::generate())
    , execution_count_(0)
    , timestamp_us_(now_us())
    , total_memory_bytes_(0)
{
}

VariableSnapshot::VariableSnapshot(CellId source_cell, u64 execution_count)
    : id_(SnapshotId::generate())
    , source_cell_(source_cell)
    , execution_count_(execution_count)
    , timestamp_us_(now_us())
    , total_memory_bytes_(0)
{
    HOLA_DEBUG("VariableSnapshot created id=%s cell=%s exec=%llu",
               id_.to_string().c_str(),
               source_cell_.to_string().c_str(),
               static_cast<unsigned long long>(execution_count_));
}

// ---------------------------------------------------------------------------
// VariableSnapshot - Mutators
// ---------------------------------------------------------------------------

void VariableSnapshot::add_variable(VariableInfo info) {
    total_memory_bytes_ += info.size_bytes;
    variables_.push_back(std::move(info));
}

const VariableInfo* VariableSnapshot::find_variable(const std::string& name) const {
    for (const auto& v : variables_) {
        if (v.name == name) return &v;
    }
    return nullptr;
}

bool VariableSnapshot::remove_variable(const std::string& name) {
    auto it = std::find_if(variables_.begin(), variables_.end(),
                           [&name](const VariableInfo& v) { return v.name == name; });
    if (it == variables_.end()) return false;
    total_memory_bytes_ -= it->size_bytes;
    variables_.erase(it);
    return true;
}

// ---------------------------------------------------------------------------
// VariableSnapshot - serialize
// ---------------------------------------------------------------------------

Status VariableSnapshot::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id",                  id_.to_string());
    w.write("source_cell",         source_cell_.to_string());
    w.write("execution_count",     static_cast<i64>(execution_count_));
    w.write("timestamp_us",        timestamp_us_);
    w.write("total_memory_bytes",  static_cast<i64>(total_memory_bytes_));

    w.key("variables");
    w.begin_array();
    for (const auto& v : variables_) {
        w.begin_object();
        w.write("name",       v.name);
        w.write("type",       static_cast<i64>(v.type));
        w.write("type_name",  v.type_name);
        w.write("shape_desc", v.shape_desc);
        w.write("size_bytes", static_cast<i64>(v.size_bytes));
        w.write("preview",    v.preview);
        w.write("is_large",   v.is_large);
        w.end_object();
    }
    w.end_array();

    w.end_object();
    return {};
}

// ---------------------------------------------------------------------------
// VariableSnapshot - deserialize
// ---------------------------------------------------------------------------

Result<VariableSnapshot> VariableSnapshot::deserialize(JsonReader& r) {
    // 调用方已经调用了 r.next() 并得到 ObjectBegin
    std::string id_str;
    std::string source_cell_str;
    u64         execution_count    = 0;
    i64         timestamp_us       = 0;
    u64         total_memory_bytes = 0;
    std::vector<VariableInfo> variables;

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok == JsonReader::Token::End || tok == JsonReader::Token::Error)
            return Status::parse_error("VariableSnapshot: unexpected end", "notebook");
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("VariableSnapshot: expected key", "notebook");

        std::string key(r.string_value());
        tok = r.next();

        if (key == "id") {
            if (tok == JsonReader::Token::String)
                id_str = std::string(r.string_value());
        } else if (key == "source_cell") {
            if (tok == JsonReader::Token::String)
                source_cell_str = std::string(r.string_value());
        } else if (key == "execution_count") {
            if (tok == JsonReader::Token::Number)
                execution_count = static_cast<u64>(r.integer_value());
        } else if (key == "timestamp_us") {
            if (tok == JsonReader::Token::Number)
                timestamp_us = r.integer_value();
        } else if (key == "total_memory_bytes") {
            if (tok == JsonReader::Token::Number)
                total_memory_bytes = static_cast<u64>(r.integer_value());
        } else if (key == "variables") {
            if (tok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("VariableSnapshot: variables must be array", "notebook");
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("VariableSnapshot: variable item must be object", "notebook");
                auto res = VariableInfo::deserialize(r);
                if (!res.ok()) return res.error();
                variables.push_back(std::move(res.value()));
            }
        } else {
            skip_if_nested(r, tok);
        }
    }

    if (r.has_error())
        return Status::parse_error(r.error_message(), "notebook");

    // 构造并填充
    VariableSnapshot snap;

    if (!id_str.empty()) {
        auto id_res = SnapshotId::parse(id_str);
        if (id_res.ok()) snap.id_ = id_res.value();
    }

    if (!source_cell_str.empty()) {
        auto cell_res = CellId::parse(source_cell_str);
        if (cell_res.ok()) snap.source_cell_ = cell_res.value();
    }

    snap.execution_count_    = execution_count;
    snap.timestamp_us_       = timestamp_us != 0 ? timestamp_us : snap.timestamp_us_;
    snap.total_memory_bytes_ = total_memory_bytes;
    snap.variables_          = std::move(variables);

    return snap;
}

} // namespace hola::notebook
