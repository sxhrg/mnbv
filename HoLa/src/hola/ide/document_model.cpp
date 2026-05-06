// hola/ide/document_model.cpp - document model implementation
#include "hola/ide/document_model.h"
#include "hola/core/logger.h"

#include <chrono>
#include <sstream>
#include <algorithm>

namespace hola::ide {

static i64 now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

// ---- constructors ----

DocumentModel::DocumentModel() {
    id_ = DocumentId::generate();
    created_at_us_ = modified_at_us_ = now_us();
    // start with one empty line
    lines_.push_back(TextLine{"", 1});
}

DocumentModel::DocumentModel(DocumentType type, std::string path)
    : DocumentModel()
{
    type_      = type;
    file_path_ = std::move(path);
}

// ---- helpers ----

void DocumentModel::bump_version() {
    ++version_;
    modified_at_us_ = now_us();
}

// ---- line access ----

u32 DocumentModel::line_count() const {
    return static_cast<u32>(lines_.size());
}

const TextLine& DocumentModel::line_at(u32 index) const {
    return lines_.at(index);
}

// ---- line-level mutation ----

Result<void> DocumentModel::insert_line(u32 index, std::string content) {
    if (readonly_)
        return Status::failed_precondition("document is read-only");
    if (index > static_cast<u32>(lines_.size()))
        return Status::invalid_argument("insert_line: index out of range");

    lines_.insert(lines_.begin() + index, TextLine{std::move(content), 0});
    // renumber
    for (u32 i = 0; i < static_cast<u32>(lines_.size()); ++i)
        lines_[i].line_number = i + 1;
    bump_version();
    return {};
}

Result<void> DocumentModel::remove_line(u32 index) {
    if (readonly_)
        return Status::failed_precondition("document is read-only");
    if (index >= static_cast<u32>(lines_.size()))
        return Status::invalid_argument("remove_line: index out of range");

    lines_.erase(lines_.begin() + index);
    if (lines_.empty())
        lines_.push_back(TextLine{"", 1});
    for (u32 i = 0; i < static_cast<u32>(lines_.size()); ++i)
        lines_[i].line_number = i + 1;
    bump_version();
    return {};
}

Result<void> DocumentModel::replace_line(u32 index, std::string content) {
    if (readonly_)
        return Status::failed_precondition("document is read-only");
    if (index >= static_cast<u32>(lines_.size()))
        return Status::invalid_argument("replace_line: index out of range");

    lines_[index].content = std::move(content);
    bump_version();
    return {};
}

// ---- insert_text ----

Result<void> DocumentModel::insert_text(u32 line, u32 col, std::string text) {
    if (readonly_)
        return Status::failed_precondition("document is read-only");
    if (line >= static_cast<u32>(lines_.size()))
        return Status::invalid_argument("insert_text: line out of range");

    std::string& cur = lines_[line].content;
    if (col > static_cast<u32>(cur.size()))
        col = static_cast<u32>(cur.size());

    // Check if text contains newlines
    if (text.find('\n') == std::string::npos &&
        text.find('\r') == std::string::npos) {
        // Simple single-line insert
        cur.insert(col, text);
        bump_version();
        return {};
    }

    // Split text into segments by newline
    std::vector<std::string> segments;
    std::string seg;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            segments.push_back(seg);
            seg.clear();
            if (i + 1 < text.size() && text[i + 1] == '\n')
                ++i;
        } else if (text[i] == '\n') {
            segments.push_back(seg);
            seg.clear();
        } else {
            seg += text[i];
        }
    }
    segments.push_back(seg);

    // prefix = cur[0..col), suffix = cur[col..)
    std::string prefix = cur.substr(0, col);
    std::string suffix = cur.substr(col);

    // First segment appends to prefix
    lines_[line].content = prefix + segments[0];

    // Middle segments become new lines
    for (size_t s = 1; s + 1 < segments.size(); ++s) {
        lines_.insert(lines_.begin() + line + static_cast<u32>(s),
                      TextLine{segments[s], 0});
    }

    // Last segment prepends to suffix
    u32 last_line = line + static_cast<u32>(segments.size()) - 1;
    if (segments.size() > 1) {
        lines_.insert(lines_.begin() + last_line,
                      TextLine{segments.back() + suffix, 0});
        // remove original suffix from first line (already set above)
    } else {
        lines_[line].content = prefix + segments[0] + suffix;
    }

    // renumber
    for (u32 i = 0; i < static_cast<u32>(lines_.size()); ++i)
        lines_[i].line_number = i + 1;
    bump_version();
    return {};
}

// ---- delete_range ----

Result<void> DocumentModel::delete_range(u32 start_line, u32 start_col,
                                          u32 end_line,   u32 end_col) {
    if (readonly_)
        return Status::failed_precondition("document is read-only");

    u32 n = static_cast<u32>(lines_.size());
    if (start_line >= n || end_line >= n)
        return Status::invalid_argument("delete_range: line out of range");
    if (start_line > end_line ||
        (start_line == end_line && start_col > end_col))
        return Status::invalid_argument("delete_range: invalid range");

    if (start_line == end_line) {
        std::string& s = lines_[start_line].content;
        u32 len = static_cast<u32>(s.size());
        start_col = std::min(start_col, len);
        end_col   = std::min(end_col,   len);
        s.erase(start_col, end_col - start_col);
    } else {
        std::string& sl = lines_[start_line].content;
        std::string& el = lines_[end_line].content;

        u32 sl_len = static_cast<u32>(sl.size());
        u32 el_len = static_cast<u32>(el.size());
        start_col = std::min(start_col, sl_len);
        end_col   = std::min(end_col,   el_len);

        std::string merged = sl.substr(0, start_col) + el.substr(end_col);
        lines_[start_line].content = std::move(merged);

        // remove lines (start_line+1 .. end_line) inclusive
        lines_.erase(lines_.begin() + start_line + 1,
                     lines_.begin() + end_line + 1);
    }

    if (lines_.empty())
        lines_.push_back(TextLine{"", 1});
    for (u32 i = 0; i < static_cast<u32>(lines_.size()); ++i)
        lines_[i].line_number = i + 1;
    bump_version();
    return {};
}

// ---- full_text ----

std::string DocumentModel::full_text() const {
    std::string sep;
    switch (line_ending_) {
        case LineEnding::CRLF: sep = "\r\n"; break;
        case LineEnding::CR:   sep = "\r";   break;
        default:               sep = "\n";   break;
    }

    std::string result;
    for (size_t i = 0; i < lines_.size(); ++i) {
        result += lines_[i].content;
        if (i + 1 < lines_.size())
            result += sep;
    }
    return result;
}

Result<void> DocumentModel::set_full_text(std::string text) {
    if (readonly_)
        return Status::failed_precondition("document is read-only");

    lines_.clear();

    // Detect line ending
    bool has_crlf = (text.find("\r\n") != std::string::npos);
    bool has_cr   = (!has_crlf && text.find('\r') != std::string::npos);
    bool has_lf   = (text.find('\n') != std::string::npos);

    if (has_crlf)       line_ending_ = LineEnding::CRLF;
    else if (has_cr)    line_ending_ = LineEnding::CR;
    else if (has_lf)    line_ending_ = LineEnding::LF;
    // else keep existing

    // Split
    u32 line_num = 1;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            lines_.push_back(TextLine{text.substr(start, i - start), line_num++});
            if (i + 1 < text.size() && text[i + 1] == '\n')
                ++i;
            start = i + 1;
        } else if (text[i] == '\n') {
            lines_.push_back(TextLine{text.substr(start, i - start), line_num++});
            start = i + 1;
        }
    }
    // last segment (may be empty if text ends with newline)
    lines_.push_back(TextLine{text.substr(start), line_num});

    if (lines_.empty())
        lines_.push_back(TextLine{"", 1});

    bump_version();
    return {};
}

// ---- size_bytes ----

u64 DocumentModel::size_bytes() const {
    u64 total = 0;
    for (auto& l : lines_)
        total += l.content.size();
    // add separators
    if (lines_.size() > 1) {
        u64 sep_size = (line_ending_ == LineEnding::CRLF) ? 2 : 1;
        total += sep_size * (lines_.size() - 1);
    }
    return total;
}

void DocumentModel::mark_readonly(bool ro) {
    readonly_ = ro;
}

// ---- serialize ----

Status DocumentModel::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("id",            id_.to_string());
    w.write("type",          static_cast<i64>(type_));
    w.write("file_path",     file_path_);
    w.write("language",      language_);
    w.write("line_ending",   static_cast<i64>(line_ending_));
    w.write("encoding",      static_cast<i64>(encoding_));
    w.write("version",       static_cast<i64>(version_));
    w.write("readonly",      readonly_);
    w.write("created_at_us", created_at_us_);
    w.write("modified_at_us",modified_at_us_);

    w.key("lines");
    w.begin_array();
    for (auto& l : lines_)
        w.value_string(l.content);
    w.end_array();

    w.end_object();
    return {};
}

// ---- deserialize ----

Result<DocumentModel> DocumentModel::deserialize(hola::JsonReader& r) {
    using Token = hola::JsonReader::Token;

    if (r.next() != Token::ObjectBegin)
        return Status::parse_error("DocumentModel: expected '{'");

    DocumentModel m;
    m.lines_.clear();

    while (true) {
        Token t = r.next();
        if (t == Token::ObjectEnd) break;
        if (t != Token::Key)
            return Status::parse_error("DocumentModel: expected key");

        std::string key{r.string_value()};
        if (key == "id") {
            r.next();
            auto res = DocumentId::parse(r.string_value());
            if (!res) return res.error();
            m.id_ = res.value();
        } else if (key == "type") {
            r.next();
            m.type_ = static_cast<DocumentType>(r.integer_value());
        } else if (key == "file_path") {
            r.next();
            m.file_path_ = std::string{r.string_value()};
        } else if (key == "language") {
            r.next();
            m.language_ = std::string{r.string_value()};
        } else if (key == "line_ending") {
            r.next();
            m.line_ending_ = static_cast<LineEnding>(r.integer_value());
        } else if (key == "encoding") {
            r.next();
            m.encoding_ = static_cast<Encoding>(r.integer_value());
        } else if (key == "version") {
            r.next();
            m.version_ = static_cast<u64>(r.integer_value());
        } else if (key == "readonly") {
            r.next();
            m.readonly_ = r.bool_value();
        } else if (key == "created_at_us") {
            r.next();
            m.created_at_us_ = r.integer_value();
        } else if (key == "modified_at_us") {
            r.next();
            m.modified_at_us_ = r.integer_value();
        } else if (key == "lines") {
            if (r.next() != Token::ArrayBegin)
                return Status::parse_error("DocumentModel: expected '[' for lines");
            u32 ln = 1;
            while (true) {
                Token at = r.next();
                if (at == Token::ArrayEnd) break;
                if (at != Token::String)
                    return Status::parse_error("DocumentModel: expected string in lines");
                m.lines_.push_back(TextLine{std::string{r.string_value()}, ln++});
            }
        } else {
            r.skip_value();
        }
    }

    if (m.lines_.empty())
        m.lines_.push_back(TextLine{"", 1});

    return m;
}

} // namespace hola::ide
