#include "hola/expr/editor_model.h"
#include <cctype>
#include <algorithm>
#include <unordered_set>

namespace hola::expr {

// Built-in function names for syntax highlighting and auto-complete
static const std::unordered_set<std::string>& builtin_functions() {
    static const std::unordered_set<std::string> funcs = {
        "sin", "cos", "tan", "asin", "acos", "atan", "abs", "sqrt", "pow",
        "min", "max", "clamp", "floor", "ceil", "round", "log", "exp",
        "sinh", "cosh", "tanh", "log2", "log10", "fmod", "lerp",
        "smoothstep", "step", "sign", "fract", "degrees", "radians",
        "length", "length3", "distance", "dot2", "noise", "random"
    };
    return funcs;
}

static const std::unordered_set<std::string>& builtin_constants() {
    static const std::unordered_set<std::string> consts = {
        "pi", "PI", "e", "E"
    };
    return consts;
}

static const std::unordered_set<std::string>& builtin_keywords() {
    static const std::unordered_set<std::string> kws = {
        "time", "frame", "fps", "duration", "value", "speed"
    };
    return kws;
}

void ExprEditorModel::set_text(std::string text) {
    bool was_valid = valid_;
    text_ = std::move(text);
    redo_stack_.clear();
    recompile();
    on_text_changed.emit();
    if (valid_ != was_valid) {
        on_validity_changed.emit(valid_);
    }
}

std::vector<SyntaxToken> ExprEditorModel::tokenize() const {
    std::vector<SyntaxToken> tokens;
    i32 pos = 0;
    i32 len = static_cast<i32>(text_.size());

    while (pos < len) {
        char c = text_[static_cast<size_t>(pos)];

        // Whitespace
        if (std::isspace(static_cast<unsigned char>(c))) {
            i32 start = pos;
            while (pos < len && std::isspace(static_cast<unsigned char>(text_[static_cast<size_t>(pos)])))
                ++pos;
            tokens.push_back({SyntaxToken::Type::Whitespace, start, pos - start});
            continue;
        }

        // Numbers
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '.' && pos + 1 < len && std::isdigit(static_cast<unsigned char>(text_[static_cast<size_t>(pos + 1)])))) {
            i32 start = pos;
            while (pos < len && std::isdigit(static_cast<unsigned char>(text_[static_cast<size_t>(pos)])))
                ++pos;
            if (pos < len && text_[static_cast<size_t>(pos)] == '.') {
                ++pos;
                while (pos < len && std::isdigit(static_cast<unsigned char>(text_[static_cast<size_t>(pos)])))
                    ++pos;
            }
            if (pos < len && (text_[static_cast<size_t>(pos)] == 'e' || text_[static_cast<size_t>(pos)] == 'E')) {
                ++pos;
                if (pos < len && (text_[static_cast<size_t>(pos)] == '+' || text_[static_cast<size_t>(pos)] == '-'))
                    ++pos;
                while (pos < len && std::isdigit(static_cast<unsigned char>(text_[static_cast<size_t>(pos)])))
                    ++pos;
            }
            tokens.push_back({SyntaxToken::Type::Number, start, pos - start});
            continue;
        }

        // Identifiers (functions, variables, keywords, constants)
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            i32 start = pos;
            while (pos < len && (std::isalnum(static_cast<unsigned char>(text_[static_cast<size_t>(pos)])) || text_[static_cast<size_t>(pos)] == '_'))
                ++pos;
            std::string ident = text_.substr(static_cast<size_t>(start), static_cast<size_t>(pos - start));

            // Check if followed by '(' => function
            i32 check = pos;
            while (check < len && std::isspace(static_cast<unsigned char>(text_[static_cast<size_t>(check)])))
                ++check;
            bool is_call = (check < len && text_[static_cast<size_t>(check)] == '(');

            if (is_call && builtin_functions().count(ident)) {
                tokens.push_back({SyntaxToken::Type::Function, start, pos - start});
            } else if (builtin_constants().count(ident)) {
                tokens.push_back({SyntaxToken::Type::Keyword, start, pos - start});
            } else if (builtin_keywords().count(ident)) {
                tokens.push_back({SyntaxToken::Type::Keyword, start, pos - start});
            } else {
                tokens.push_back({SyntaxToken::Type::Variable, start, pos - start});
            }
            continue;
        }

        // Operators
        if (c == '+' || c == '-' || c == '*' || c == '/' || c == '%' || c == '^' ||
            c == '=' || c == '!' || c == '<' || c == '>' || c == '&' || c == '|' ||
            c == '?' || c == ':' || c == '(' || c == ')' || c == ',' || c == ';') {
            i32 start = pos;
            // Two-char operators
            if (pos + 1 < len) {
                char c2 = text_[static_cast<size_t>(pos + 1)];
                if ((c == '=' && c2 == '=') || (c == '!' && c2 == '=') ||
                    (c == '<' && c2 == '=') || (c == '>' && c2 == '=') ||
                    (c == '&' && c2 == '&') || (c == '|' && c2 == '|')) {
                    pos += 2;
                    tokens.push_back({SyntaxToken::Type::Operator, start, 2});
                    continue;
                }
            }
            ++pos;
            tokens.push_back({SyntaxToken::Type::Operator, start, 1});
            continue;
        }

        // Unknown character => error token
        tokens.push_back({SyntaxToken::Type::Error, pos, 1});
        ++pos;
    }

    return tokens;
}

std::vector<Suggestion> ExprEditorModel::auto_complete(i32 cursor_pos) const {
    std::vector<Suggestion> suggestions;

    // Extract the partial identifier at cursor position
    i32 start = cursor_pos;
    while (start > 0 && (std::isalnum(static_cast<unsigned char>(text_[static_cast<size_t>(start - 1)])) || text_[static_cast<size_t>(start - 1)] == '_'))
        --start;

    if (start >= cursor_pos) {
        // No partial identifier, suggest everything
        for (auto& f : builtin_functions()) {
            suggestions.push_back({f, "Built-in function", Suggestion::Kind::Function});
        }
        for (auto& c : builtin_constants()) {
            suggestions.push_back({c, "Constant", Suggestion::Kind::Constant});
        }
        for (auto& k : builtin_keywords()) {
            suggestions.push_back({k, "Context variable", Suggestion::Kind::Variable});
        }
    } else {
        std::string prefix = text_.substr(static_cast<size_t>(start), static_cast<size_t>(cursor_pos - start));

        // Match functions
        for (auto& f : builtin_functions()) {
            if (f.size() >= prefix.size() && f.substr(0, prefix.size()) == prefix) {
                suggestions.push_back({f, "Built-in function", Suggestion::Kind::Function});
            }
        }
        // Match constants
        for (auto& c : builtin_constants()) {
            if (c.size() >= prefix.size() && c.substr(0, prefix.size()) == prefix) {
                suggestions.push_back({c, "Constant", Suggestion::Kind::Constant});
            }
        }
        // Match keywords
        for (auto& k : builtin_keywords()) {
            if (k.size() >= prefix.size() && k.substr(0, prefix.size()) == prefix) {
                suggestions.push_back({k, "Context variable", Suggestion::Kind::Variable});
            }
        }
        // Match user variables
        for (auto& [name, val] : variables_) {
            if (name.size() >= prefix.size() && name.substr(0, prefix.size()) == prefix) {
                suggestions.push_back({name, "User variable", Suggestion::Kind::Variable});
            }
        }
        // Match presets
        auto& lib = ExprPresetLibrary::instance();
        for (auto* p : lib.all()) {
            if (p->name.size() >= prefix.size() && p->name.substr(0, prefix.size()) == prefix) {
                suggestions.push_back({p->name, p->description, Suggestion::Kind::Preset});
            }
        }
    }

    std::sort(suggestions.begin(), suggestions.end(),
        [](const Suggestion& a, const Suggestion& b) { return a.text < b.text; });

    return suggestions;
}

bool ExprEditorModel::is_valid() const {
    return valid_;
}

std::string ExprEditorModel::error_message() const {
    return error_msg_;
}

i32 ExprEditorModel::error_position() const {
    return error_pos_;
}

Result<f64> ExprEditorModel::evaluate() {
    if (!compiled_) {
        return Status::failed_precondition("No valid expression compiled", "expr");
    }
    for (auto& [name, val] : variables_) {
        compiled_->set_variable(name, val);
    }
    return compiled_->evaluate();
}

void ExprEditorModel::set_variable(std::string name, f64 value) {
    variables_[std::move(name)] = value;
}

void ExprEditorModel::clear_variables() {
    variables_.clear();
}

const std::unordered_map<std::string, f64>& ExprEditorModel::variables() const {
    return variables_;
}

void ExprEditorModel::push_undo() {
    undo_stack_.push_back(text_);
    redo_stack_.clear();
}

bool ExprEditorModel::can_undo() const {
    return !undo_stack_.empty();
}

bool ExprEditorModel::can_redo() const {
    return !redo_stack_.empty();
}

void ExprEditorModel::undo() {
    if (undo_stack_.empty()) return;
    redo_stack_.push_back(text_);
    text_ = undo_stack_.back();
    undo_stack_.pop_back();
    recompile();
    on_text_changed.emit();
}

void ExprEditorModel::redo() {
    if (redo_stack_.empty()) return;
    undo_stack_.push_back(text_);
    text_ = redo_stack_.back();
    redo_stack_.pop_back();
    recompile();
    on_text_changed.emit();
}

void ExprEditorModel::recompile() {
    if (text_.empty()) {
        compiled_.reset();
        valid_ = false;
        error_msg_ = "Empty expression";
        error_pos_ = 0;
        return;
    }

    auto result = Expression::parse(text_);
    if (result.ok()) {
        compiled_ = std::make_unique<Expression>(std::move(result.value()));
        valid_ = true;
        error_msg_.clear();
        error_pos_ = -1;
    } else {
        compiled_.reset();
        valid_ = false;
        error_msg_ = result.error().message();
        error_pos_ = -1;
    }
}

} // namespace hola::expr
