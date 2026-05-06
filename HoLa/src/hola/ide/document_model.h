// hola/ide/document_model.h - document model table (frozen object)
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <string>
#include <vector>

namespace hola::ide {

// ---- ID types ----
struct DocumentIdTag {};
using DocumentId = hola::TypedId<DocumentIdTag>;

// ---- Enums ----
enum class DocumentType : i32 {
    PlainText = 0,
    Script,
    Notebook,
    RichText,
    Config,
    Binary
};

enum class LineEnding : i32 {
    LF = 0,
    CRLF,
    CR
};

enum class Encoding : i32 {
    UTF8 = 0,
    UTF16LE,
    UTF16BE,
    ASCII,
    Latin1
};

// ---- TextLine ----
struct TextLine {
    std::string content;   // without line terminator
    u32 line_number = 0;   // 1-based
};

// ---- DocumentModel ----
class DocumentModel {
public:
    DocumentModel();
    DocumentModel(DocumentType type, std::string path = {});

    // Accessors
    DocumentId        id()           const { return id_; }
    DocumentType      type()         const { return type_; }
    const std::string& file_path()   const { return file_path_; }
    const std::string& language()    const { return language_; }
    LineEnding        line_ending()  const { return line_ending_; }
    Encoding          encoding()     const { return encoding_; }
    u64               version()      const { return version_; }
    bool              is_readonly()  const { return readonly_; }
    i64               created_at_us()  const { return created_at_us_; }
    i64               modified_at_us() const { return modified_at_us_; }

    void set_language(std::string lang) { language_ = std::move(lang); }
    void set_encoding(Encoding enc)     { encoding_ = enc; }
    void set_file_path(std::string path) { file_path_ = std::move(path); }

    // Line access
    u32 line_count() const;
    const TextLine& line_at(u32 index) const;   // 0-based

    // Mutation
    Result<void> insert_line(u32 index, std::string content);
    Result<void> remove_line(u32 index);
    Result<void> replace_line(u32 index, std::string content);

    // Text-level mutation
    Result<void> insert_text(u32 line, u32 col, std::string text);
    Result<void> delete_range(u32 start_line, u32 start_col,
                              u32 end_line,   u32 end_col);

    // Bulk text
    std::string  full_text() const;
    Result<void> set_full_text(std::string text);

    u64  size_bytes() const;
    void mark_readonly(bool ro);

    // Serialization
    Status serialize(hola::JsonWriter& w) const;
    static Result<DocumentModel> deserialize(hola::JsonReader& r);

private:
    void bump_version();

    DocumentId        id_;
    DocumentType      type_        = DocumentType::PlainText;
    std::string       file_path_;
    std::string       language_;
    LineEnding        line_ending_ = LineEnding::LF;
    Encoding          encoding_    = Encoding::UTF8;
    std::vector<TextLine> lines_;
    i64               created_at_us_  = 0;
    i64               modified_at_us_ = 0;
    u64               version_        = 0;
    bool              readonly_       = false;
};

} // namespace hola::ide
