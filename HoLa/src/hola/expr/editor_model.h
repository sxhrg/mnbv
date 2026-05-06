#pragma once
#include "hola/expr/expression.h"
#include "hola/expr/presets.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

namespace hola::expr {

// Syntax highlighting token
struct SyntaxToken {
    enum class Type { Number, Operator, Function, Variable, Keyword, String, Comment, Error, Whitespace } type;
    i32 start = 0;
    i32 length = 0;
};

// Auto-complete suggestion
struct Suggestion {
    std::string text;
    std::string description;
    enum class Kind { Function, Variable, Constant, Preset } kind;
};

// Expression editor data model (for UI integration)
class ExprEditorModel {
public:
    ExprEditorModel() = default;

    // Text editing
    void set_text(std::string text);
    const std::string& text() const { return text_; }

    // Syntax highlighting
    std::vector<SyntaxToken> tokenize() const;

    // Auto-complete at cursor position
    std::vector<Suggestion> auto_complete(i32 cursor_pos) const;

    // Validation (real-time as user types)
    bool is_valid() const;
    std::string error_message() const;
    i32 error_position() const;

    // Evaluate with current variable bindings
    Result<f64> evaluate();

    // Variable bindings
    void set_variable(std::string name, f64 value);
    void clear_variables();
    const std::unordered_map<std::string, f64>& variables() const;

    // History (undo/redo for text editing)
    void push_undo();
    bool can_undo() const;
    bool can_redo() const;
    void undo();
    void redo();

    // Signals
    Signal<> on_text_changed;
    Signal<bool> on_validity_changed;

private:
    std::string text_;
    std::unique_ptr<Expression> compiled_;
    bool valid_ = true;
    std::string error_msg_;
    i32 error_pos_ = -1;
    std::unordered_map<std::string, f64> variables_;

    // Undo history
    std::vector<std::string> undo_stack_;
    std::vector<std::string> redo_stack_;

    void recompile();
};

} // namespace hola::expr
