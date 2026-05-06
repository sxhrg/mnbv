// hola/text/rich_text.h - Rich text with multiple styles
#pragma once

#include "hola/text/font.h"
#include "hola/text/layout.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <memory>

namespace hola::text {

// A run of text with a specific style
struct StyledRun {
    std::string text;
    TextStyle style;
    i32 start_index = 0;    // character index in the full text
    i32 length = 0;
};

// Rich text document with multiple styled runs
class RichText {
public:
    RichText() = default;
    explicit RichText(std::string_view plain_text, const TextStyle& default_style);

    // Add a styled run
    void add_run(std::string text, const TextStyle& style);

    // Set style for a character range
    void set_style(i32 start, i32 length, const TextStyle& style);

    // Get plain text
    std::string plain_text() const;

    // Get all runs
    const std::vector<StyledRun>& runs() const { return runs_; }

    // Layout the rich text
    TextLayout layout(f32 max_width = 0) const;

    // Parse simple markup: **bold**, *italic*, __underline__
    static RichText from_markup(std::string_view markup, const TextStyle& base_style);

    // Parse HTML-like tags: <b>bold</b>, <i>italic</i>, <color=#FF0000>red</color>, <size=24>big</size>
    static Result<RichText> from_html(std::string_view html, const TextStyle& base_style);

    i32 length() const;
    bool empty() const;
    void clear();

private:
    std::vector<StyledRun> runs_;
};

} // namespace hola::text
