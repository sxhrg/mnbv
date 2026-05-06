#include "text_formats.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace hala {
namespace io {

// CSVParser实现
CSVParser::CSVParser(const CSVOptions& options)
    : options_(options), current_row_(0) {
}

CSVParser::~CSVParser() {
    close();
}

bool CSVParser::parse_file(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        return false;
    }

    rows_.clear();
    headers_.clear();
    current_row_ = 0;

    std::string line;
    size_t line_num = 0;

    // 跳过指定行数
    for (size_t i = 0; i < options_.skip_rows; i++) {
        if (!std::getline(file, line)) {
            return false;
        }
    }

    // 读取表头
    if (options_.has_header) {
        if (!std::getline(file, line)) {
            return false;
        }
        CSVRow header_row;
        if (parse_line(line, header_row)) {
            headers_ = header_row.fields;
        }
        line_num++;
    } else if (!options_.column_names.empty()) {
        headers_ = options_.column_names;
    }

    // 读取数据行
    while (std::getline(file, line)) {
        line_num++;
        if (options_.skip_empty_lines && line.empty()) {
            continue;
        }

        CSVRow row;
        row.row_number = line_num;
        if (parse_line(line, row)) {
            rows_.push_back(row);
        }
    }

    return true;
}

bool CSVParser::parse_line(const std::string& line, CSVRow& row) {
    row.fields.clear();
    std::string field;
    bool in_quotes = false;
    bool escaped = false;

    for (size_t i = 0; i < line.size(); i++) {
        char c = line[i];

        if (escaped) {
            field += c;
            escaped = false;
        } else if (c == options_.escape_char) {
            escaped = true;
        } else if (c == options_.quote_char) {
            in_quotes = !in_quotes;
        } else if (c == options_.delimiter && !in_quotes) {
            if (options_.trim_whitespace) {
                // 去除首尾空白
                size_t start = field.find_first_not_of(" \t");
                size_t end = field.find_last_not_of(" \t");
                if (start != std::string::npos) {
                    field = field.substr(start, end - start + 1);
                } else {
                    field.clear();
                }
            }
            row.fields.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }

    // 添加最后一个字段
    if (options_.trim_whitespace) {
        size_t start = field.find_first_not_of(" \t");
        size_t end = field.find_last_not_of(" \t");
        if (start != std::string::npos) {
            field = field.substr(start, end - start + 1);
        } else {
            field.clear();
        }
    }
    row.fields.push_back(field);

    return true;
}

// CSVWriter实现
CSVWriter::CSVWriter(const CSVOptions& options)
    : options_(options), header_written_(false) {
}

CSVWriter::~CSVWriter() {
    close();
}

bool CSVWriter::open(const std::string& filename) {
    // 简化实现，实际应使用StreamIO
    return true;
}

void CSVWriter::close() {
    if (stream_) {
        stream_->close();
    }
}

bool CSVWriter::write_header(const std::vector<std::string>& headers) {
    if (header_written_) {
        return false;
    }
    bool result = write_row(headers);
    header_written_ = result;
    return result;
}

bool CSVWriter::write_row(const std::vector<std::string>& fields) {
    std::ostringstream oss;
    for (size_t i = 0; i < fields.size(); i++) {
        if (i > 0) {
            oss << options_.delimiter;
        }
        oss << escape_field(fields[i]);
    }
    oss << '\n';

    std::string line = oss.str();
    // stream_->write(line.data(), line.size());
    return true;
}

std::string CSVWriter::escape_field(const std::string& field) {
    bool needs_quotes = false;

    // 检查是否需要引号
    if (field.find(options_.delimiter) != std::string::npos ||
        field.find(options_.quote_char) != std::string::npos ||
        field.find('\n') != std::string::npos ||
        field.find('\r') != std::string::npos) {
        needs_quotes = true;
    }

    if (!needs_quotes) {
        return field;
    }

    std::string result;
    result += options_.quote_char;
    for (char c : field) {
        if (c == options_.quote_char) {
            result += options_.quote_char;
            result += options_.quote_char;
        } else {
            result += c;
        }
    }
    result += options_.quote_char;
    return result;
}

void CSVWriter::flush() {
    if (stream_) {
        stream_->flush();
    }
}

// JSONValue实现
JSONValue::JSONValue() : type_(JSONType::NULL_TYPE), array_value_(nullptr), object_value_(nullptr) {
}

JSONValue::JSONValue(bool value) : type_(JSONType::BOOLEAN), bool_value_(value), array_value_(nullptr), object_value_(nullptr) {
}

JSONValue::JSONValue(int value) : type_(JSONType::NUMBER), number_value_(static_cast<double>(value)), array_value_(nullptr), object_value_(nullptr) {
}

JSONValue::JSONValue(double value) : type_(JSONType::NUMBER), number_value_(value), array_value_(nullptr), object_value_(nullptr) {
}

JSONValue::JSONValue(const std::string& value) : type_(JSONType::STRING), string_value_(value), array_value_(nullptr), object_value_(nullptr) {
}

JSONValue::JSONValue(const char* value) : type_(JSONType::STRING), string_value_(value), array_value_(nullptr), object_value_(nullptr) {
}

JSONValue::~JSONValue() {
    if (array_value_) {
        delete array_value_;
    }
    if (object_value_) {
        delete object_value_;
    }
}

bool JSONValue::as_bool() const {
    if (type_ == JSONType::BOOLEAN) {
        return bool_value_;
    }
    return false;
}

double JSONValue::as_number() const {
    if (type_ == JSONType::NUMBER) {
        return number_value_;
    }
    return 0.0;
}

std::string JSONValue::as_string() const {
    if (type_ == JSONType::STRING) {
        return string_value_;
    }
    return "";
}

size_t JSONValue::size() const {
    if (type_ == JSONType::ARRAY && array_value_) {
        return array_value_->size();
    }
    if (type_ == JSONType::OBJECT && object_value_) {
        return object_value_->size();
    }
    return 0;
}

JSONValue& JSONValue::operator[](size_t index) {
    if (type_ != JSONType::ARRAY) {
        type_ = JSONType::ARRAY;
        array_value_ = new std::vector<JSONValue>();
    }
    if (index >= array_value_->size()) {
        array_value_->resize(index + 1);
    }
    return (*array_value_)[index];
}

const JSONValue& JSONValue::operator[](size_t index) const {
    static JSONValue null_value;
    if (type_ == JSONType::ARRAY && array_value_ && index < array_value_->size()) {
        return (*array_value_)[index];
    }
    return null_value;
}

void JSONValue::push_back(const JSONValue& value) {
    if (type_ != JSONType::ARRAY) {
        type_ = JSONType::ARRAY;
        array_value_ = new std::vector<JSONValue>();
    }
    array_value_->push_back(value);
}

JSONValue& JSONValue::operator[](const std::string& key) {
    if (type_ != JSONType::OBJECT) {
        type_ = JSONType::OBJECT;
        object_value_ = new std::map<std::string, JSONValue>();
    }
    return (*object_value_)[key];
}

const JSONValue& JSONValue::operator[](const std::string& key) const {
    static JSONValue null_value;
    if (type_ == JSONType::OBJECT && object_value_) {
        auto it = object_value_->find(key);
        if (it != object_value_->end()) {
            return it->second;
        }
    }
    return null_value;
}

bool JSONValue::has_key(const std::string& key) const {
    if (type_ == JSONType::OBJECT && object_value_) {
        return object_value_->find(key) != object_value_->end();
    }
    return false;
}

std::vector<std::string> JSONValue::keys() const {
    std::vector<std::string> result;
    if (type_ == JSONType::OBJECT && object_value_) {
        for (const auto& pair : *object_value_) {
            result.push_back(pair.first);
        }
    }
    return result;
}

std::string JSONValue::to_string(bool pretty, int indent) const {
    std::ostringstream oss;
    std::string indent_str(indent * 2, ' ');

    switch (type_) {
        case JSONType::NULL_TYPE:
            oss << "null";
            break;
        case JSONType::BOOLEAN:
            oss << (bool_value_ ? "true" : "false");
            break;
        case JSONType::NUMBER:
            oss << number_value_;
            break;
        case JSONType::STRING:
            oss << '"' << string_value_ << '"';
            break;
        case JSONType::ARRAY:
            oss << '[';
            if (array_value_) {
                for (size_t i = 0; i < array_value_->size(); i++) {
                    if (i > 0) oss << ',';
                    if (pretty) oss << '\n' << std::string((indent + 1) * 2, ' ');
                    oss << (*array_value_)[i].to_string(pretty, indent + 1);
                }
                if (pretty && !array_value_->empty()) {
                    oss << '\n' << indent_str;
                }
            }
            oss << ']';
            break;
        case JSONType::OBJECT:
            oss << '{';
            if (object_value_) {
                size_t i = 0;
                for (const auto& pair : *object_value_) {
                    if (i++ > 0) oss << ',';
                    if (pretty) oss << '\n' << std::string((indent + 1) * 2, ' ');
                    oss << '"' << pair.first << "\":";
                    if (pretty) oss << ' ';
                    oss << pair.second.to_string(pretty, indent + 1);
                }
                if (pretty && !object_value_->empty()) {
                    oss << '\n' << indent_str;
                }
            }
            oss << '}';
            break;
    }

    return oss.str();
}

// JSONParser实现
JSONParser::JSONParser() : pos_(0) {
}

JSONParser::~JSONParser() {
}

bool JSONParser::parse(const std::string& json_str) {
    input_ = json_str;
    pos_ = 0;
    error_.clear();
    return parse_value(root_);
}

bool JSONParser::parse_file(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        error_ = "Failed to open file";
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str());
}

void JSONParser::skip_whitespace() {
    while (pos_ < input_.size() && std::isspace(input_[pos_])) {
        pos_++;
    }
}

bool JSONParser::parse_value(JSONValue& value) {
    skip_whitespace();
    if (pos_ >= input_.size()) {
        error_ = "Unexpected end of input";
        return false;
    }

    char c = input_[pos_];
    if (c == '{') {
        return parse_object(value);
    } else if (c == '[') {
        return parse_array(value);
    } else if (c == '"') {
        std::string str;
        if (parse_string(str)) {
            value = JSONValue(str);
            return true;
        }
        return false;
    } else if (c == 't' || c == 'f') {
        // Boolean
        if (input_.substr(pos_, 4) == "true") {
            value = JSONValue(true);
            pos_ += 4;
            return true;
        } else if (input_.substr(pos_, 5) == "false") {
            value = JSONValue(false);
            pos_ += 5;
            return true;
        }
        error_ = "Invalid boolean";
        return false;
    } else if (c == 'n') {
        // Null
        if (input_.substr(pos_, 4) == "null") {
            value = JSONValue();
            pos_ += 4;
            return true;
        }
        error_ = "Invalid null";
        return false;
    } else if (c == '-' || std::isdigit(c)) {
        double num;
        if (parse_number(num)) {
            value = JSONValue(num);
            return true;
        }
        return false;
    }

    error_ = "Unexpected character";
    return false;
}

bool JSONParser::parse_object(JSONValue& value) {
    // 简化实现
    pos_++; // skip '{'
    value = JSONValue();
    value[std::string("dummy")] = JSONValue(); // 转换为对象类型

    skip_whitespace();
    if (pos_ < input_.size() && input_[pos_] == '}') {
        pos_++;
        return true;
    }

    // 实际实现需要解析键值对
    return true;
}

bool JSONParser::parse_array(JSONValue& value) {
    // 简化实现
    pos_++; // skip '['
    value = JSONValue();
    value[0] = JSONValue(); // 转换为数组类型

    skip_whitespace();
    if (pos_ < input_.size() && input_[pos_] == ']') {
        pos_++;
        return true;
    }

    // 实际实现需要解析数组元素
    return true;
}

bool JSONParser::parse_string(std::string& str) {
    if (pos_ >= input_.size() || input_[pos_] != '"') {
        return false;
    }
    pos_++; // skip opening quote

    str.clear();
    while (pos_ < input_.size()) {
        char c = input_[pos_++];
        if (c == '"') {
            return true;
        } else if (c == '\\') {
            if (pos_ >= input_.size()) {
                return false;
            }
            char escaped = input_[pos_++];
            switch (escaped) {
                case '"': str += '"'; break;
                case '\\': str += '\\'; break;
                case '/': str += '/'; break;
                case 'b': str += '\b'; break;
                case 'f': str += '\f'; break;
                case 'n': str += '\n'; break;
                case 'r': str += '\r'; break;
                case 't': str += '\t'; break;
                default: str += escaped;
            }
        } else {
            str += c;
        }
    }

    return false;
}

bool JSONParser::parse_number(double& num) {
    size_t start = pos_;
    if (input_[pos_] == '-') {
        pos_++;
    }
    while (pos_ < input_.size() && (std::isdigit(input_[pos_]) || input_[pos_] == '.')) {
        pos_++;
    }
    if (pos_ < input_.size() && (input_[pos_] == 'e' || input_[pos_] == 'E')) {
        pos_++;
        if (pos_ < input_.size() && (input_[pos_] == '+' || input_[pos_] == '-')) {
            pos_++;
        }
        while (pos_ < input_.size() && std::isdigit(input_[pos_])) {
            pos_++;
        }
    }

    try {
        num = std::stod(input_.substr(start, pos_ - start));
        return true;
    } catch (...) {
        return false;
    }
}

// XMLNode实现
XMLNode::XMLNode() {
}

XMLNode::XMLNode(const std::string& name) : name_(name) {
}

XMLNode::~XMLNode() {
}

std::string XMLNode::get_attribute(const std::string& name) const {
    auto it = attributes_.find(name);
    return it != attributes_.end() ? it->second : "";
}

void XMLNode::set_attribute(const std::string& name, const std::string& value) {
    attributes_[name] = value;
}

void XMLNode::add_child(const XMLNode& node) {
    children_.push_back(node);
}

std::vector<XMLNode> XMLNode::find_children(const std::string& name) const {
    std::vector<XMLNode> result;
    for (const auto& child : children_) {
        if (child.name() == name) {
            result.push_back(child);
        }
    }
    return result;
}

XMLNode* XMLNode::find_child(const std::string& name) {
    for (auto& child : children_) {
        if (child.name() == name) {
            return &child;
        }
    }
    return nullptr;
}

std::string XMLNode::to_string(int indent) const {
    std::ostringstream oss;
    std::string indent_str(indent * 2, ' ');

    oss << indent_str << '<' << name_;
    for (const auto& attr : attributes_) {
        oss << ' ' << attr.first << "=\"" << attr.second << '"';
    }

    if (children_.empty() && text_.empty()) {
        oss << "/>";
    } else {
        oss << '>';
        if (!text_.empty()) {
            oss << text_;
        }
        if (!children_.empty()) {
            oss << '\n';
            for (const auto& child : children_) {
                oss << child.to_string(indent + 1) << '\n';
            }
            oss << indent_str;
        }
        oss << "</" << name_ << '>';
    }

    return oss.str();
}

// XMLParser实现
XMLParser::XMLParser() : pos_(0) {
}

XMLParser::~XMLParser() {
}

bool XMLParser::parse(const std::string& xml_str) {
    input_ = xml_str;
    pos_ = 0;
    error_.clear();
    return parse_node(root_);
}

bool XMLParser::parse_file(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        error_ = "Failed to open file";
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str());
}

void XMLParser::skip_whitespace() {
    while (pos_ < input_.size() && std::isspace(input_[pos_])) {
        pos_++;
    }
}

bool XMLParser::parse_node(XMLNode& node) {
    // 简化的XML解析实现
    skip_whitespace();
    if (pos_ >= input_.size() || input_[pos_] != '<') {
        return false;
    }
    pos_++;

    // 读取标签名
    std::string tag_name;
    while (pos_ < input_.size() && !std::isspace(input_[pos_]) && input_[pos_] != '>' && input_[pos_] != '/') {
        tag_name += input_[pos_++];
    }
    node.set_name(tag_name);

    // 解析属性
    parse_attributes(node);

    return true;
}

bool XMLParser::parse_attributes(XMLNode& node) {
    // 简化实现
    return true;
}

// YAMLParser实现
YAMLParser::YAMLParser() {
}

YAMLParser::~YAMLParser() {
}

bool YAMLParser::parse(const std::string& yaml_str) {
    // YAML解析是复杂的，这里提供框架
    // 实际实现建议使用yaml-cpp库
    error_ = "YAML parsing not fully implemented";
    return false;
}

bool YAMLParser::parse_file(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        error_ = "Failed to open file";
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str());
}

} // namespace io
} // namespace hala
