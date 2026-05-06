// hola/vis/result_card.h - 结果说明卡
// HaLa 方向12 专题01：二维科学绘图
// 对象总账冻结项：结果说明卡 (Result Description Card)
#pragma once

#include "hola/vis/vis_types.h"
#include "hola/vis/color.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <chrono>
#include <optional>

namespace hola::vis {

// ---- 数据摘要统计 ----
struct DataSummary {
    f64 min       = 0.0;
    f64 max       = 0.0;
    f64 mean      = 0.0;
    f64 median    = 0.0;
    f64 std_dev   = 0.0;
    f64 variance  = 0.0;
    f64 skewness  = 0.0;
    f64 kurtosis  = 0.0;
    f64 q1        = 0.0;   // 第一四分位数
    f64 q3        = 0.0;   // 第三四分位数
    i64 count     = 0;
    i64 nan_count = 0;
    i64 inf_count = 0;

    f64 iqr() const { return q3 - q1; }
    f64 range() const { return max - min; }
};

// ---- 渲染性能指标 ----
struct RenderMetrics {
    f64 layout_time_ms    = 0.0;  // 布局计算耗时
    f64 render_time_ms    = 0.0;  // 渲染耗时
    f64 total_time_ms     = 0.0;  // 总耗时
    i64 primitives_count  = 0;    // 图元数量
    i64 vertices_count    = 0;    // 顶点数量
    i64 memory_bytes      = 0;    // 内存占用
    i32 frame_width       = 0;
    i32 frame_height      = 0;
    bool gpu_accelerated  = false;
    std::string backend_name;
};

// ---- 数据来源描述 ----
struct DataSource {
    std::string name;
    std::string path;           // 文件路径或 URI
    std::string format;         // 数据格式 (csv, hdf5, etc.)
    std::string column_x;       // X 列名
    std::string column_y;       // Y 列名
    i64         row_start = 0;
    i64         row_end   = -1; // -1 = 全部
    std::string filter_expr;    // 过滤表达式
    std::string timestamp;      // 数据时间戳
};

// ---- 结果说明卡 ----
// 文档要求：正式冻结的四类对象之一
// 记录图表的完整元信息，用于复现、审计和报告
struct ResultCard {
    // ---- 标识 ----
    std::string id;             // 唯一标识符
    std::string title;          // 图表标题
    std::string description;    // 描述
    std::string author;
    std::string project;        // 所属项目
    std::string experiment;     // 所属实验

    // ---- 时间戳 ----
    std::string created_at;     // ISO 8601 格式
    std::string modified_at;
    std::string rendered_at;
    u64 version = 1;

    // ---- 数据来源 ----
    std::vector<DataSource> data_sources;

    // ---- 数据摘要 ----
    std::unordered_map<std::string, DataSummary> series_summaries;

    // ---- 渲染信息 ----
    RenderMetrics render_metrics;

    // ---- 标签与分类 ----
    std::vector<std::string> tags;
    std::string category;

    // ---- 参数快照 ----
    // 记录生成此图表时的关键参数，用于复现
    std::unordered_map<std::string, std::string> parameters;

    // ---- 注释 ----
    std::vector<std::string> notes;

    // ---- 导出记录 ----
    struct ExportRecord {
        std::string format;     // png, svg, pdf, etc.
        std::string path;
        std::string timestamp;
        i32 width  = 0;
        i32 height = 0;
        i32 dpi    = 150;
    };
    std::vector<ExportRecord> export_history;

    // ---- 质量标记 ----
    enum class QualityLevel : i32 {
        Draft = 0,
        Review,
        Publication,
        Archived
    };
    QualityLevel quality = QualityLevel::Draft;

    // ---- 方法 ----
    void add_tag(std::string_view tag);
    void add_note(std::string_view note);
    void set_parameter(std::string_view key, std::string_view value);
    std::optional<std::string> get_parameter(std::string_view key) const;
    void record_export(std::string_view format, std::string_view path,
                       i32 width, i32 height, i32 dpi);
    void update_timestamp();

    // 序列化为 JSON 字符串（用于持久化和报告嵌入）
    std::string to_json() const;

    // 从 JSON 字符串反序列化
    static ResultCard from_json(std::string_view json);

    // 生成人类可读的摘要文本
    std::string summary_text() const;
};

// ---- 数据摘要计算器 ----
class DataSummaryCalculator {
public:
    // 从原始数据计算摘要统计
    static DataSummary compute(const f64* data, size_t count);

    // 增量更新（流式计算）
    void push(f64 value);
    void push_batch(const f64* data, size_t count);
    DataSummary finalize() const;
    void reset();

private:
    // Welford 在线算法状态
    i64 n_       = 0;
    f64 mean_    = 0.0;
    f64 m2_      = 0.0;  // 方差累积
    f64 m3_      = 0.0;  // 偏度累积
    f64 m4_      = 0.0;  // 峰度累积
    f64 min_     = std::numeric_limits<f64>::max();
    f64 max_     = std::numeric_limits<f64>::lowest();
    i64 nan_cnt_ = 0;
    i64 inf_cnt_ = 0;
    std::vector<f64> values_;  // 用于计算中位数和四分位数
};

} // namespace hola::vis
