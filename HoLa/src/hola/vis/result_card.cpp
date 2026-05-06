// hola/vis/result_card.cpp - 结果说明卡实现
#include "hola/vis/result_card.h"

#include "hola/vis/result_card.h"
#include "hola/core/json_reader.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <numeric>
#include <sstream>

namespace hola::vis {

// ---- ResultCard 方法 ----

void ResultCard::add_tag(std::string_view tag) {
    std::string t(tag);
    for (auto& existing : tags) {
        if (existing == t) return;
    }
    tags.push_back(std::move(t));
}

void ResultCard::add_note(std::string_view note) {
    notes.emplace_back(note);
}

void ResultCard::set_parameter(std::string_view key, std::string_view value) {
    parameters[std::string(key)] = std::string(value);
}

std::optional<std::string> ResultCard::get_parameter(std::string_view key) const {
    auto it = parameters.find(std::string(key));
    if (it != parameters.end()) return it->second;
    return std::nullopt;
}

void ResultCard::record_export(std::string_view format, std::string_view path,
                               i32 width, i32 height, i32 dpi) {
    ExportRecord rec;
    rec.format = std::string(format);
    rec.path   = std::string(path);
    rec.width  = width;
    rec.height = height;
    rec.dpi    = dpi;

    // 生成时间戳
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    std::ostringstream oss;
    oss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ");
    rec.timestamp = oss.str();

    export_history.push_back(std::move(rec));
}

void ResultCard::update_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    std::ostringstream oss;
    oss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ");
    modified_at = oss.str();
    if (created_at.empty()) {
        created_at = modified_at;
    }
}

// 简易 JSON 序列化（不依赖外部 JSON 库）
static void json_escape(std::ostringstream& os, std::string_view s) {
    os << '"';
    for (char c : s) {
        switch (c) {
            case '"':  os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\n': os << "\\n";  break;
            case '\r': os << "\\r";  break;
            case '\t': os << "\\t";  break;
            default:   os << c;      break;
        }
    }
    os << '"';
}

static void json_kv(std::ostringstream& os, std::string_view key,
                     std::string_view val, bool comma = true) {
    if (comma) os << ",";
    json_escape(os, key);
    os << ":";
    json_escape(os, val);
}

static void json_kv_num(std::ostringstream& os, std::string_view key,
                        f64 val, bool comma = true) {
    if (comma) os << ",";
    json_escape(os, key);
    os << ":" << val;
}

static void json_kv_int(std::ostringstream& os, std::string_view key,
                        i64 val, bool comma = true) {
    if (comma) os << ",";
    json_escape(os, key);
    os << ":" << val;
}

std::string ResultCard::to_json() const {
    std::ostringstream os;
    os << std::setprecision(10);
    os << "{";
    json_kv(os, "id", id, false);
    json_kv(os, "title", title);
    json_kv(os, "description", description);
    json_kv(os, "author", author);
    json_kv(os, "project", project);
    json_kv(os, "experiment", experiment);
    json_kv(os, "created_at", created_at);
    json_kv(os, "modified_at", modified_at);
    json_kv(os, "rendered_at", rendered_at);
    json_kv_int(os, "version", static_cast<i64>(version));
    json_kv(os, "category", category);
    json_kv_int(os, "quality", static_cast<i64>(quality));

    // tags
    os << ",\"tags\":[";
    for (size_t i = 0; i < tags.size(); ++i) {
        if (i > 0) os << ",";
        json_escape(os, tags[i]);
    }
    os << "]";

    // notes
    os << ",\"notes\":[";
    for (size_t i = 0; i < notes.size(); ++i) {
        if (i > 0) os << ",";
        json_escape(os, notes[i]);
    }
    os << "]";

    // parameters
    os << ",\"parameters\":{";
    bool first = true;
    for (auto& [k, v] : parameters) {
        json_kv(os, k, v, !first);
        first = false;
    }
    os << "}";

    // data_sources
    os << ",\"data_sources\":[";
    for (size_t i = 0; i < data_sources.size(); ++i) {
        if (i > 0) os << ",";
        auto& ds = data_sources[i];
        os << "{";
        json_kv(os, "name", ds.name, false);
        json_kv(os, "path", ds.path);
        json_kv(os, "format", ds.format);
        json_kv(os, "column_x", ds.column_x);
        json_kv(os, "column_y", ds.column_y);
        json_kv_int(os, "row_start", ds.row_start);
        json_kv_int(os, "row_end", ds.row_end);
        json_kv(os, "filter_expr", ds.filter_expr);
        json_kv(os, "timestamp", ds.timestamp);
        os << "}";
    }
    os << "]";

    // series_summaries
    os << ",\"series_summaries\":{";
    first = true;
    for (auto& [name, summary] : series_summaries) {
        if (!first) os << ",";
        json_escape(os, name);
        os << ":{";
        json_kv_num(os, "min", summary.min, false);
        json_kv_num(os, "max", summary.max);
        json_kv_num(os, "mean", summary.mean);
        json_kv_num(os, "median", summary.median);
        json_kv_num(os, "std_dev", summary.std_dev);
        json_kv_num(os, "variance", summary.variance);
        json_kv_num(os, "skewness", summary.skewness);
        json_kv_num(os, "kurtosis", summary.kurtosis);
        json_kv_num(os, "q1", summary.q1);
        json_kv_num(os, "q3", summary.q3);
        json_kv_int(os, "count", summary.count);
        json_kv_int(os, "nan_count", summary.nan_count);
        json_kv_int(os, "inf_count", summary.inf_count);
        os << "}";
        first = false;
    }
    os << "}";

    // render_metrics
    os << ",\"render_metrics\":{";
    json_kv_num(os, "layout_time_ms", render_metrics.layout_time_ms, false);
    json_kv_num(os, "render_time_ms", render_metrics.render_time_ms);
    json_kv_num(os, "total_time_ms", render_metrics.total_time_ms);
    json_kv_int(os, "primitives_count", render_metrics.primitives_count);
    json_kv_int(os, "vertices_count", render_metrics.vertices_count);
    json_kv_int(os, "memory_bytes", render_metrics.memory_bytes);
    json_kv_int(os, "frame_width", render_metrics.frame_width);
    json_kv_int(os, "frame_height", render_metrics.frame_height);
    json_kv_int(os, "gpu_accelerated", render_metrics.gpu_accelerated ? 1 : 0);
    json_kv(os, "backend_name", render_metrics.backend_name);
    os << "}";

    // export_history
    os << ",\"export_history\":[";
    for (size_t i = 0; i < export_history.size(); ++i) {
        if (i > 0) os << ",";
        auto& ex = export_history[i];
        os << "{";
        json_kv(os, "format", ex.format, false);
        json_kv(os, "path", ex.path);
        json_kv(os, "timestamp", ex.timestamp);
        json_kv_int(os, "width", ex.width);
        json_kv_int(os, "height", ex.height);
        json_kv_int(os, "dpi", ex.dpi);
        os << "}";
    }
    os << "]";

    os << "}";
    return os.str();
}

namespace {

using Token = JsonReader::Token;

static bool result_card_read_string(JsonReader& reader, std::string& out) {
    if (reader.next() != Token::String) {
        return false;
    }
    out = std::string(reader.string_value());
    return true;
}

static bool result_card_read_i64(JsonReader& reader, i64& out) {
    if (reader.next() != Token::Number) {
        return false;
    }
    out = reader.integer_value();
    return true;
}

static bool result_card_read_f64(JsonReader& reader, f64& out) {
    if (reader.next() != Token::Number) {
        return false;
    }
    out = reader.number_value();
    return true;
}

static bool result_card_parse_string_array(JsonReader& reader, std::vector<std::string>& out) {
    if (reader.next() != Token::ArrayBegin) {
        return false;
    }
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            return true;
        }
        if (token != Token::String) {
            return false;
        }
        out.emplace_back(reader.string_value());
    }
}

static bool result_card_parse_string_map(JsonReader& reader,
                                         std::unordered_map<std::string, std::string>& out) {
    if (reader.next() != Token::ObjectBegin) {
        return false;
    }
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            return true;
        }
        if (token != Token::Key) {
            return false;
        }
        const std::string key(reader.string_value());
        std::string value;
        if (!result_card_read_string(reader, value)) {
            return false;
        }
        out[key] = std::move(value);
    }
}

static bool result_card_parse_data_source(JsonReader& reader, DataSource& out) {
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            return true;
        }
        if (token != Token::Key) {
            return false;
        }
        const std::string key(reader.string_value());
        if (key == "name") {
            if (!result_card_read_string(reader, out.name)) return false;
        } else if (key == "path") {
            if (!result_card_read_string(reader, out.path)) return false;
        } else if (key == "format") {
            if (!result_card_read_string(reader, out.format)) return false;
        } else if (key == "column_x") {
            if (!result_card_read_string(reader, out.column_x)) return false;
        } else if (key == "column_y") {
            if (!result_card_read_string(reader, out.column_y)) return false;
        } else if (key == "row_start") {
            if (!result_card_read_i64(reader, out.row_start)) return false;
        } else if (key == "row_end") {
            if (!result_card_read_i64(reader, out.row_end)) return false;
        } else if (key == "filter_expr") {
            if (!result_card_read_string(reader, out.filter_expr)) return false;
        } else if (key == "timestamp") {
            if (!result_card_read_string(reader, out.timestamp)) return false;
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return false;
        }
    }
}

static bool result_card_parse_summary(JsonReader& reader, DataSummary& out) {
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            return true;
        }
        if (token != Token::Key) {
            return false;
        }
        const std::string key(reader.string_value());
        if (key == "min") {
            if (!result_card_read_f64(reader, out.min)) return false;
        } else if (key == "max") {
            if (!result_card_read_f64(reader, out.max)) return false;
        } else if (key == "mean") {
            if (!result_card_read_f64(reader, out.mean)) return false;
        } else if (key == "median") {
            if (!result_card_read_f64(reader, out.median)) return false;
        } else if (key == "std_dev") {
            if (!result_card_read_f64(reader, out.std_dev)) return false;
        } else if (key == "variance") {
            if (!result_card_read_f64(reader, out.variance)) return false;
        } else if (key == "skewness") {
            if (!result_card_read_f64(reader, out.skewness)) return false;
        } else if (key == "kurtosis") {
            if (!result_card_read_f64(reader, out.kurtosis)) return false;
        } else if (key == "q1") {
            if (!result_card_read_f64(reader, out.q1)) return false;
        } else if (key == "q3") {
            if (!result_card_read_f64(reader, out.q3)) return false;
        } else if (key == "count") {
            if (!result_card_read_i64(reader, out.count)) return false;
        } else if (key == "nan_count") {
            if (!result_card_read_i64(reader, out.nan_count)) return false;
        } else if (key == "inf_count") {
            if (!result_card_read_i64(reader, out.inf_count)) return false;
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return false;
        }
    }
}

static bool result_card_parse_render_metrics(JsonReader& reader, RenderMetrics& out) {
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            return true;
        }
        if (token != Token::Key) {
            return false;
        }
        const std::string key(reader.string_value());
        if (key == "layout_time_ms") {
            if (!result_card_read_f64(reader, out.layout_time_ms)) return false;
        } else if (key == "render_time_ms") {
            if (!result_card_read_f64(reader, out.render_time_ms)) return false;
        } else if (key == "total_time_ms") {
            if (!result_card_read_f64(reader, out.total_time_ms)) return false;
        } else if (key == "primitives_count") {
            if (!result_card_read_i64(reader, out.primitives_count)) return false;
        } else if (key == "vertices_count") {
            if (!result_card_read_i64(reader, out.vertices_count)) return false;
        } else if (key == "memory_bytes") {
            if (!result_card_read_i64(reader, out.memory_bytes)) return false;
        } else if (key == "frame_width") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return false;
            out.frame_width = static_cast<i32>(value);
        } else if (key == "frame_height") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return false;
            out.frame_height = static_cast<i32>(value);
        } else if (key == "gpu_accelerated") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return false;
            out.gpu_accelerated = value != 0;
        } else if (key == "backend_name") {
            if (!result_card_read_string(reader, out.backend_name)) return false;
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return false;
        }
    }
}

static bool result_card_parse_export_record(JsonReader& reader, ResultCard::ExportRecord& out) {
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            return true;
        }
        if (token != Token::Key) {
            return false;
        }
        const std::string key(reader.string_value());
        if (key == "format") {
            if (!result_card_read_string(reader, out.format)) return false;
        } else if (key == "path") {
            if (!result_card_read_string(reader, out.path)) return false;
        } else if (key == "timestamp") {
            if (!result_card_read_string(reader, out.timestamp)) return false;
        } else if (key == "width") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return false;
            out.width = static_cast<i32>(value);
        } else if (key == "height") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return false;
            out.height = static_cast<i32>(value);
        } else if (key == "dpi") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return false;
            out.dpi = static_cast<i32>(value);
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return false;
        }
    }
}

} // namespace

ResultCard ResultCard::from_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return {};
    }

    ResultCard card;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return {};
        }
        const std::string key(reader.string_value());
        if (key == "id") {
            if (!result_card_read_string(reader, card.id)) return {};
        } else if (key == "title") {
            if (!result_card_read_string(reader, card.title)) return {};
        } else if (key == "description") {
            if (!result_card_read_string(reader, card.description)) return {};
        } else if (key == "author") {
            if (!result_card_read_string(reader, card.author)) return {};
        } else if (key == "project") {
            if (!result_card_read_string(reader, card.project)) return {};
        } else if (key == "experiment") {
            if (!result_card_read_string(reader, card.experiment)) return {};
        } else if (key == "created_at") {
            if (!result_card_read_string(reader, card.created_at)) return {};
        } else if (key == "modified_at") {
            if (!result_card_read_string(reader, card.modified_at)) return {};
        } else if (key == "rendered_at") {
            if (!result_card_read_string(reader, card.rendered_at)) return {};
        } else if (key == "version") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return {};
            card.version = static_cast<u64>(value);
        } else if (key == "category") {
            if (!result_card_read_string(reader, card.category)) return {};
        } else if (key == "quality") {
            i64 value = 0;
            if (!result_card_read_i64(reader, value)) return {};
            card.quality = static_cast<QualityLevel>(value);
        } else if (key == "tags") {
            if (!result_card_parse_string_array(reader, card.tags)) return {};
        } else if (key == "notes") {
            if (!result_card_parse_string_array(reader, card.notes)) return {};
        } else if (key == "parameters") {
            if (!result_card_parse_string_map(reader, card.parameters)) return {};
        } else if (key == "data_sources") {
            if (reader.next() != Token::ArrayBegin) return {};
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) break;
                if (item != Token::ObjectBegin) return {};
                DataSource source;
                if (!result_card_parse_data_source(reader, source)) return {};
                card.data_sources.push_back(std::move(source));
            }
        } else if (key == "series_summaries") {
            if (reader.next() != Token::ObjectBegin) return {};
            while (true) {
                const auto item = reader.next();
                if (item == Token::ObjectEnd) break;
                if (item != Token::Key) return {};
                const std::string name(reader.string_value());
                if (reader.next() != Token::ObjectBegin) return {};
                DataSummary summary;
                if (!result_card_parse_summary(reader, summary)) return {};
                card.series_summaries[name] = summary;
            }
        } else if (key == "render_metrics") {
            if (reader.next() != Token::ObjectBegin) return {};
            if (!result_card_parse_render_metrics(reader, card.render_metrics)) return {};
        } else if (key == "export_history") {
            if (reader.next() != Token::ArrayBegin) return {};
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) break;
                if (item != Token::ObjectBegin) return {};
                ExportRecord record;
                if (!result_card_parse_export_record(reader, record)) return {};
                card.export_history.push_back(std::move(record));
            }
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return {};
        }
    }
    return card;
}

std::string ResultCard::summary_text() const {
    std::ostringstream os;
    os << "=== Result Card ===\n";
    if (!title.empty())       os << "Title: " << title << "\n";
    if (!id.empty())          os << "ID: " << id << "\n";
    if (!author.empty())      os << "Author: " << author << "\n";
    if (!project.empty())     os << "Project: " << project << "\n";
    if (!experiment.empty())  os << "Experiment: " << experiment << "\n";
    if (!created_at.empty())  os << "Created: " << created_at << "\n";
    if (!modified_at.empty()) os << "Modified: " << modified_at << "\n";
    os << "Version: " << version << "\n";

    if (!data_sources.empty()) {
        os << "Data Sources: " << data_sources.size() << "\n";
        for (auto& ds : data_sources) {
            os << "  - " << ds.name;
            if (!ds.path.empty()) os << " (" << ds.path << ")";
            os << "\n";
        }
    }

    if (!series_summaries.empty()) {
        os << "Series Summaries:\n";
        for (auto& [name, s] : series_summaries) {
            os << "  " << name << ": n=" << s.count
               << " min=" << s.min << " max=" << s.max
               << " mean=" << s.mean << " std=" << s.std_dev << "\n";
        }
    }

    if (render_metrics.total_time_ms > 0) {
        os << "Render: " << render_metrics.total_time_ms << "ms"
           << " (" << render_metrics.frame_width << "x"
           << render_metrics.frame_height << ")\n";
    }

    if (!tags.empty()) {
        os << "Tags:";
        for (auto& t : tags) os << " [" << t << "]";
        os << "\n";
    }

    return os.str();
}

// ---- DataSummaryCalculator ----

DataSummary DataSummaryCalculator::compute(const f64* data, size_t count) {
    DataSummaryCalculator calc;
    calc.push_batch(data, count);
    return calc.finalize();
}

void DataSummaryCalculator::push(f64 value) {
    if (std::isnan(value)) { nan_cnt_++; return; }
    if (std::isinf(value)) { inf_cnt_++; return; }

    values_.push_back(value);
    n_++;

    if (value < min_) min_ = value;
    if (value > max_) max_ = value;

    // Welford 在线算法
    f64 delta = value - mean_;
    mean_ += delta / static_cast<f64>(n_);
    f64 delta2 = value - mean_;
    m2_ += delta * delta2;

    // 高阶矩（简化版）
    if (n_ >= 2) {
        f64 n = static_cast<f64>(n_);
        f64 term1 = delta / n;
        m3_ += term1 * (term1 * delta * (n - 1.0) * (n - 2.0) - 3.0 * m2_ / n);
        m4_ += term1 * (term1 * term1 * delta * (n - 1.0) * (n * n - 3.0 * n + 3.0)
                + 6.0 * m2_ * term1 * term1 - 4.0 * m3_ / n);
    }
}

void DataSummaryCalculator::push_batch(const f64* data, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        push(data[i]);
    }
}

DataSummary DataSummaryCalculator::finalize() const {
    DataSummary s;
    s.count     = n_;
    s.nan_count = nan_cnt_;
    s.inf_count = inf_cnt_;

    if (n_ == 0) return s;

    s.min  = min_;
    s.max  = max_;
    s.mean = mean_;

    if (n_ >= 2) {
        s.variance = m2_ / static_cast<f64>(n_ - 1);
        s.std_dev  = std::sqrt(s.variance);
    }

    if (n_ >= 3 && s.std_dev > 1e-15) {
        s.skewness = (m3_ / static_cast<f64>(n_)) /
                     (s.std_dev * s.std_dev * s.std_dev);
    }

    if (n_ >= 4 && s.variance > 1e-15) {
        s.kurtosis = (m4_ / static_cast<f64>(n_)) /
                     (s.variance * s.variance) - 3.0;
    }

    // 中位数和四分位数需要排序
    if (!values_.empty()) {
        std::vector<f64> sorted = values_;
        std::sort(sorted.begin(), sorted.end());
        size_t n = sorted.size();

        // 中位数
        if (n % 2 == 0) {
            s.median = (sorted[n / 2 - 1] + sorted[n / 2]) * 0.5;
        } else {
            s.median = sorted[n / 2];
        }

        // Q1: 下四分位数
        size_t q1_idx = n / 4;
        if (n % 4 == 0) {
            s.q1 = (sorted[q1_idx - 1] + sorted[q1_idx]) * 0.5;
        } else {
            s.q1 = sorted[q1_idx];
        }

        // Q3: 上四分位数
        size_t q3_idx = (3 * n) / 4;
        if ((3 * n) % 4 == 0) {
            s.q3 = (sorted[q3_idx - 1] + sorted[q3_idx]) * 0.5;
        } else {
            s.q3 = sorted[q3_idx];
        }
    }

    return s;
}

void DataSummaryCalculator::reset() {
    n_ = 0;
    mean_ = 0.0;
    m2_ = m3_ = m4_ = 0.0;
    min_ = std::numeric_limits<f64>::max();
    max_ = std::numeric_limits<f64>::lowest();
    nan_cnt_ = inf_cnt_ = 0;
    values_.clear();
}

} // namespace hola::vis
