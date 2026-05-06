#pragma once

#include "io_base.hpp"
#include <sstream>
#include <iomanip>

namespace hala {
namespace io {

// CSV解析选项
struct CSVOptions {
    char delimiter = ',';
    char quote_char = '"';
    char escape_char = '\\';
    bool has_header = true;
    bool skip_empty_lines = true;
    bool trim_whitespace = true;
    size_t skip_rows = 0;
    std::vector<std::string> column_names;
};

// CSV行数据
struct CSVRow {
    std::vector<std::string> fields;
    size_t row_number;

    std::string get(size_t index) const {
        return index < fields.size() ? fields[index] : "";
    }

    template<typename T>
    T get_as(size_t index) const;
};

// 高性能CSV解析器
class CSVParser {
public:
    explicit CSVParser(const CSVOptions& options = CSVOptions());
    ~CSVParser();

    // 解析整个文件
    bool parse_file(const std::string& filename);

    // 流式解析
    bool open(const std::string& filename);
    bool read_row(CSVRow& row);
    void close();

    // 获取结果
    const std::vector<CSVRow>& get_rows() const { return rows_; }
    const std::vector<std::string>& get_headers() const { return headers_; }
    size_t num_rows() const { return rows_.size(); }
    size_t num_columns() const { return headers_.size(); }

    // 按列获取数据
    template<typename T>
    std::vector<T> get_column(size_t index) const;

    template<typename T>
    std::vector<T> get_column(const std::string& name) const;

private:
    CSVOptions options_;
    std::vector<std::string> headers_;
    std::vector<CSVRow> rows_;
    std::unique_ptr<StreamIO> stream_;
    size_t current_row_;

    bool parse_line(const std::string& line, CSVRow& row);
};

// CSV写入器
class CSVWriter {
public:
    explicit CSVWriter(const CSVOptions& options = CSVOptions());
    ~CSVWriter();

    bool open(const std::string& filename);
    void close();

    // 写入表头
    bool write_header(const std::vector<std::string>& headers);

    // 写入行
    bool write_row(const std::vector<std::string>& fields);

    template<typename T>
    bool write_row(const std::vector<T>& fields);

    // 批量写入
    bool write_rows(const std::vector<std::vector<std::string>>& rows);

    void flush();

private:
    CSVOptions options_;
    std::unique_ptr<StreamIO> stream_;
    bool header_written_;

    std::string escape_field(const std::string& field);
};

// JSON值类型
enum class JSONType {
    NULL_TYPE,
    BOOLEAN,
    NUMBER,
    STRING,
    ARRAY,
    OBJECT
};

// JSON值
class JSONValue {
public:
    JSONValue();
    explicit JSONValue(bool value);
    explicit JSONValue(int value);
    explicit JSONValue(double value);
    explicit JSONValue(const std::string& value);
    explicit JSONValue(const char* value);
    ~JSONValue();

    JSONType type() const { return type_; }

    bool is_null() const { return type_ == JSONType::NULL_TYPE; }
    bool is_bool() const { return type_ == JSONType::BOOLEAN; }
    bool is_number() const { return type_ == JSONType::NUMBER; }
    bool is_string() const { return type_ == JSONType::STRING; }
    bool is_array() const { return type_ == JSONType::ARRAY; }
    bool is_object() const { return type_ == JSONType::OBJECT; }

    bool as_bool() const;
    double as_number() const;
    std::string as_string() const;

    // 数组操作
    size_t size() const;
    JSONValue& operator[](size_t index);
    const JSONValue& operator[](size_t index) const;
    void push_back(const JSONValue& value);

    // 对象操作
    JSONValue& operator[](const std::string& key);
    const JSONValue& operator[](const std::string& key) const;
    bool has_key(const std::string& key) const;
    std::vector<std::string> keys() const;

    std::string to_string(bool pretty = false, int indent = 0) const;

private:
    JSONType type_;
    union {
        bool bool_value_;
        double number_value_;
    };
    std::string string_value_;
    std::vector<JSONValue>* array_value_;
    std::map<std::string, JSONValue>* object_value_;
};

// JSON解析器
class JSONParser {
public:
    JSONParser();
    ~JSONParser();

    bool parse(const std::string& json_str);
    bool parse_file(const std::string& filename);

    const JSONValue& root() const { return root_; }
    JSONValue& root() { return root_; }

    std::string get_error() const { return error_; }

private:
    JSONValue root_;
    std::string error_;
    size_t pos_;
    std::string input_;

    bool parse_value(JSONValue& value);
    bool parse_object(JSONValue& value);
    bool parse_array(JSONValue& value);
    bool parse_string(std::string& str);
    bool parse_number(double& num);
    void skip_whitespace();
};

// JSON写入器
class JSONWriter {
public:
    JSONWriter();
    ~JSONWriter();

    std::string write(const JSONValue& value, bool pretty = false);
    bool write_file(const std::string& filename, const JSONValue& value, bool pretty = true);

private:
    std::string write_value(const JSONValue& value, bool pretty, int indent);
};

// XML节点
class XMLNode {
public:
    XMLNode();
    explicit XMLNode(const std::string& name);
    ~XMLNode();

    std::string name() const { return name_; }
    void set_name(const std::string& name) { name_ = name; }

    std::string text() const { return text_; }
    void set_text(const std::string& text) { text_ = text; }

    // 属性操作
    std::string get_attribute(const std::string& name) const;
    void set_attribute(const std::string& name, const std::string& value);
    std::map<std::string, std::string> attributes() const { return attributes_; }

    // 子节点操作
    size_t num_children() const { return children_.size(); }
    XMLNode& child(size_t index) { return children_[index]; }
    const XMLNode& child(size_t index) const { return children_[index]; }
    void add_child(const XMLNode& node);

    std::vector<XMLNode> find_children(const std::string& name) const;
    XMLNode* find_child(const std::string& name);

    std::string to_string(int indent = 0) const;

private:
    std::string name_;
    std::string text_;
    std::map<std::string, std::string> attributes_;
    std::vector<XMLNode> children_;
};

// XML解析器
class XMLParser {
public:
    XMLParser();
    ~XMLParser();

    bool parse(const std::string& xml_str);
    bool parse_file(const std::string& filename);

    const XMLNode& root() const { return root_; }
    XMLNode& root() { return root_; }

    std::string get_error() const { return error_; }

private:
    XMLNode root_;
    std::string error_;
    size_t pos_;
    std::string input_;

    bool parse_node(XMLNode& node);
    bool parse_attributes(XMLNode& node);
    void skip_whitespace();
};

// YAML值（简化实现）
using YAMLValue = JSONValue;

// YAML解析器
class YAMLParser {
public:
    YAMLParser();
    ~YAMLParser();

    bool parse(const std::string& yaml_str);
    bool parse_file(const std::string& filename);

    const YAMLValue& root() const { return root_; }
    YAMLValue& root() { return root_; }

    std::string get_error() const { return error_; }

private:
    YAMLValue root_;
    std::string error_;
};

} // namespace io
} // namespace hala
