#include "hola/automation/script_engine.h"

#include "hola/automation/script_api.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <utility>

namespace hola::automation {

namespace {

constexpr std::string_view kScriptEngineDomain = "automation.script_engine";

class EnvironmentScope {
public:
    EnvironmentScope(Interpreter& interpreter, std::shared_ptr<Environment> next_env)
        : interpreter_(interpreter)
        , previous_(interpreter.environment()) {
        interpreter_.set_environment(std::move(next_env));
    }

    ~EnvironmentScope() {
        interpreter_.set_environment(previous_);
    }

private:
    Interpreter& interpreter_;
    std::shared_ptr<Environment> previous_;
};

bool is_identifier_start(char ch) {
    return std::isalpha(static_cast<unsigned char>(ch)) != 0 || ch == '_';
}

bool is_identifier_part(char ch) {
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_';
}

std::string format_number(f64 value) {
    if (!std::isfinite(value)) {
        if (std::isnan(value)) {
            return "nan";
        }
        return value > 0.0 ? "inf" : "-inf";
    }

    if (std::fabs(value - std::round(value)) <= 1e-9 &&
        std::fabs(value) <= static_cast<f64>(std::numeric_limits<i64>::max())) {
        return std::to_string(static_cast<i64>(std::llround(value)));
    }

    std::ostringstream out;
    out.precision(15);
    out << value;
    return out.str();
}

bool value_equals(const Value& lhs, const Value& rhs) {
    if (lhs.index() != rhs.index()) {
        if ((value_is_number(lhs) || value_is_bool(lhs)) &&
            (value_is_number(rhs) || value_is_bool(rhs))) {
            return std::fabs(value_to_number(lhs) - value_to_number(rhs)) <= 1e-9;
        }
        return false;
    }

    if (value_is_nil(lhs)) {
        return true;
    }
    if (auto* lhs_bool = std::get_if<bool>(&lhs)) {
        return *lhs_bool == std::get<bool>(rhs);
    }
    if (auto* lhs_number = std::get_if<f64>(&lhs)) {
        return std::fabs(*lhs_number - std::get<f64>(rhs)) <= 1e-9;
    }
    if (auto* lhs_string = std::get_if<std::string>(&lhs)) {
        return *lhs_string == std::get<std::string>(rhs);
    }
    if (auto* lhs_array = std::get_if<std::shared_ptr<ScriptArray>>(&lhs)) {
        auto rhs_array = std::get<std::shared_ptr<ScriptArray>>(rhs);
        if (*lhs_array == rhs_array) {
            return true;
        }
        if (!*lhs_array || !rhs_array) {
            return false;
        }
        if ((*lhs_array)->elements.size() != rhs_array->elements.size()) {
            return false;
        }
        for (size_t index = 0; index < (*lhs_array)->elements.size(); ++index) {
            if (!value_equals((*lhs_array)->elements[index], rhs_array->elements[index])) {
                return false;
            }
        }
        return true;
    }
    return false;
}

ScriptValue value_to_script_value(const Value& value) {
    if (auto* boolean = std::get_if<bool>(&value)) {
        return ScriptValue{*boolean};
    }
    if (auto* number = std::get_if<f64>(&value)) {
        const f64 rounded = std::round(*number);
        if (std::fabs(*number - rounded) <= 1e-9 &&
            std::fabs(rounded) <= static_cast<f64>(std::numeric_limits<i64>::max())) {
            return ScriptValue{static_cast<i64>(std::llround(*number))};
        }
        return ScriptValue{*number};
    }
    if (auto* string = std::get_if<std::string>(&value)) {
        return ScriptValue{*string};
    }
    return ScriptValue{};
}

Value script_value_to_value(const ScriptValue& value) {
    if (auto* boolean = std::get_if<bool>(&value)) {
        return Value{*boolean};
    }
    if (auto* integer = std::get_if<i64>(&value)) {
        return Value{static_cast<f64>(*integer)};
    }
    if (auto* number = std::get_if<f64>(&value)) {
        return Value{*number};
    }
    if (auto* string = std::get_if<std::string>(&value)) {
        return Value{*string};
    }
    return Value{};
}

std::string token_debug_text(const Token& token) {
    if (!token.string_value.empty() &&
        (token.type == TokenType::String || token.type == TokenType::Error)) {
        return token.string_value;
    }
    return std::string(token.text);
}

std::string type_name(const Value& value) {
    if (value_is_nil(value)) {
        return "nil";
    }
    if (value_is_bool(value)) {
        return "bool";
    }
    if (value_is_number(value)) {
        return "number";
    }
    if (value_is_string(value)) {
        return "string";
    }
    if (value_is_array(value)) {
        return "array";
    }
    return "unknown";
}

} // namespace

bool value_is_nil(const Value& v) {
    return std::holds_alternative<std::monostate>(v);
}

bool value_is_bool(const Value& v) {
    return std::holds_alternative<bool>(v);
}

bool value_is_number(const Value& v) {
    return std::holds_alternative<f64>(v);
}

bool value_is_string(const Value& v) {
    return std::holds_alternative<std::string>(v);
}

bool value_is_array(const Value& v) {
    return std::holds_alternative<std::shared_ptr<ScriptArray>>(v);
}

bool value_to_bool(const Value& v) {
    if (auto* boolean = std::get_if<bool>(&v)) {
        return *boolean;
    }
    if (auto* number = std::get_if<f64>(&v)) {
        return std::fabs(*number) > 1e-12;
    }
    if (auto* string = std::get_if<std::string>(&v)) {
        return !string->empty() && *string != "false" && *string != "0";
    }
    if (auto* array = std::get_if<std::shared_ptr<ScriptArray>>(&v)) {
        return *array != nullptr && !(*array)->elements.empty();
    }
    return false;
}

f64 value_to_number(const Value& v) {
    if (auto* number = std::get_if<f64>(&v)) {
        return *number;
    }
    if (auto* boolean = std::get_if<bool>(&v)) {
        return *boolean ? 1.0 : 0.0;
    }
    if (auto* string = std::get_if<std::string>(&v)) {
        try {
            return std::stod(*string);
        } catch (...) {
            return 0.0;
        }
    }
    if (auto* array = std::get_if<std::shared_ptr<ScriptArray>>(&v)) {
        return *array == nullptr ? 0.0 : static_cast<f64>((*array)->elements.size());
    }
    return 0.0;
}

std::string value_to_string(const Value& v) {
    if (auto* string = std::get_if<std::string>(&v)) {
        return *string;
    }
    return value_repr(v);
}

std::shared_ptr<ScriptArray> value_to_array(const Value& v) {
    if (auto* array = std::get_if<std::shared_ptr<ScriptArray>>(&v)) {
        return *array;
    }
    return {};
}

bool value_truthy(const Value& v) {
    return value_to_bool(v);
}

std::string value_repr(const Value& v) {
    if (value_is_nil(v)) {
        return "nil";
    }
    if (auto* boolean = std::get_if<bool>(&v)) {
        return *boolean ? "true" : "false";
    }
    if (auto* number = std::get_if<f64>(&v)) {
        return format_number(*number);
    }
    if (auto* string = std::get_if<std::string>(&v)) {
        return *string;
    }
    if (auto* array = std::get_if<std::shared_ptr<ScriptArray>>(&v)) {
        if (*array == nullptr) {
            return "[]";
        }
        std::string repr = "[";
        for (size_t index = 0; index < (*array)->elements.size(); ++index) {
            if (index > 0) {
                repr += ", ";
            }
            repr += value_repr((*array)->elements[index]);
        }
        repr += "]";
        return repr;
    }
    return "nil";
}

Lexer::Lexer(std::string_view source)
    : source_(source) {}

bool Lexer::at_end() const {
    return pos_ >= source_.size();
}

Token Lexer::peek_token() {
    if (!has_peeked_) {
        peeked_ = next_token();
        has_peeked_ = true;
    }
    return peeked_;
}

Token Lexer::next_token() {
    if (has_peeked_) {
        has_peeked_ = false;
        return peeked_;
    }

    skip_whitespace_and_comments();
    if (at_end()) {
        return make_token(TokenType::Eof, 0);
    }

    const char current = source_[pos_];
    if (std::isdigit(static_cast<unsigned char>(current)) != 0) {
        return read_number();
    }
    if (current == '\"' || current == '\'') {
        return read_string(current);
    }
    if (is_identifier_start(current)) {
        return read_identifier();
    }

    switch (current) {
        case '+':
            return make_token(TokenType::Plus);
        case '-':
            return make_token(TokenType::Minus);
        case '*':
            return make_token(TokenType::Star);
        case '/':
            return make_token(TokenType::Slash);
        case '%':
            return make_token(TokenType::Percent);
        case '(':
            return make_token(TokenType::LParen);
        case ')':
            return make_token(TokenType::RParen);
        case '[':
            return make_token(TokenType::LBracket);
        case ']':
            return make_token(TokenType::RBracket);
        case '{':
            return make_token(TokenType::LBrace);
        case '}':
            return make_token(TokenType::RBrace);
        case ',':
            return make_token(TokenType::Comma);
        case ';':
            return make_token(TokenType::Semicolon);
        case '.':
            return make_token(TokenType::Dot);
        case '=':
            if (pos_ + 1 < source_.size() && source_[pos_ + 1] == '=') {
                return make_token(TokenType::EqEq, 2);
            }
            return make_token(TokenType::Eq);
        case '!':
            if (pos_ + 1 < source_.size() && source_[pos_ + 1] == '=') {
                return make_token(TokenType::BangEq, 2);
            }
            return make_token(TokenType::Not);
        case '<':
            if (pos_ + 1 < source_.size() && source_[pos_ + 1] == '=') {
                return make_token(TokenType::LtEq, 2);
            }
            return make_token(TokenType::Lt);
        case '>':
            if (pos_ + 1 < source_.size() && source_[pos_ + 1] == '=') {
                return make_token(TokenType::GtEq, 2);
            }
            return make_token(TokenType::Gt);
        default:
            return error_token("unexpected character");
    }
}

void Lexer::skip_whitespace_and_comments() {
    while (!at_end()) {
        const char current = source_[pos_];
        if (current == ' ' || current == '\r' || current == '\t') {
            ++pos_;
            ++col_;
            continue;
        }
        if (current == '\n') {
            ++pos_;
            ++line_;
            col_ = 1;
            continue;
        }
        if (current == '/' && pos_ + 1 < source_.size() && source_[pos_ + 1] == '/') {
            pos_ += 2;
            col_ += 2;
            while (!at_end() && source_[pos_] != '\n') {
                ++pos_;
                ++col_;
            }
            continue;
        }
        break;
    }
}

Token Lexer::make_token(TokenType type, i32 len) {
    Token token;
    token.type = type;
    token.line = line_;
    token.col = col_;
    token.text = source_.substr(pos_, static_cast<size_t>(len));
    pos_ += static_cast<size_t>(len);
    col_ += len;
    return token;
}

Token Lexer::read_number() {
    const size_t start = pos_;
    const i32 start_col = col_;
    bool has_decimal = false;

    while (!at_end()) {
        const char current = source_[pos_];
        if (std::isdigit(static_cast<unsigned char>(current)) != 0) {
            ++pos_;
            ++col_;
            continue;
        }
        if (current == '.' && !has_decimal && pos_ + 1 < source_.size() &&
            std::isdigit(static_cast<unsigned char>(source_[pos_ + 1])) != 0) {
            has_decimal = true;
            ++pos_;
            ++col_;
            continue;
        }
        break;
    }

    Token token;
    token.type = TokenType::Number;
    token.line = line_;
    token.col = start_col;
    token.text = source_.substr(start, pos_ - start);
    token.number_value = std::strtod(std::string(token.text).c_str(), nullptr);
    return token;
}

Token Lexer::read_string(char quote) {
    const i32 start_col = col_;
    ++pos_;
    ++col_;

    std::string value;
    while (!at_end()) {
        const char current = source_[pos_];
        if (current == quote) {
            ++pos_;
            ++col_;

            Token token;
            token.type = TokenType::String;
            token.line = line_;
            token.col = start_col;
            token.string_value = std::move(value);
            return token;
        }

        if (current == '\\') {
            if (pos_ + 1 >= source_.size()) {
                return error_token("unterminated escape sequence");
            }
            const char escaped = source_[pos_ + 1];
            switch (escaped) {
                case 'n':
                    value.push_back('\n');
                    break;
                case 'r':
                    value.push_back('\r');
                    break;
                case 't':
                    value.push_back('\t');
                    break;
                case '\\':
                    value.push_back('\\');
                    break;
                case '\'':
                    value.push_back('\'');
                    break;
                case '\"':
                    value.push_back('\"');
                    break;
                default:
                    value.push_back(escaped);
                    break;
            }
            pos_ += 2;
            col_ += 2;
            continue;
        }

        if (current == '\n') {
            ++line_;
            col_ = 1;
            ++pos_;
            value.push_back('\n');
            continue;
        }

        value.push_back(current);
        ++pos_;
        ++col_;
    }

    return error_token("unterminated string literal");
}

Token Lexer::read_identifier() {
    const size_t start = pos_;
    const i32 start_col = col_;
    while (!at_end() && is_identifier_part(source_[pos_])) {
        ++pos_;
        ++col_;
    }

    const std::string_view text = source_.substr(start, pos_ - start);
    Token token;
    token.text = text;
    token.line = line_;
    token.col = start_col;

    if (text == "var") token.type = TokenType::Var;
    else if (text == "if") token.type = TokenType::If;
    else if (text == "else") token.type = TokenType::Else;
    else if (text == "while") token.type = TokenType::While;
    else if (text == "for") token.type = TokenType::For;
    else if (text == "fn") token.type = TokenType::Fn;
    else if (text == "return") token.type = TokenType::Return;
    else if (text == "and") token.type = TokenType::And;
    else if (text == "or") token.type = TokenType::Or;
    else if (text == "not") token.type = TokenType::Not;
    else if (text == "true") token.type = TokenType::True;
    else if (text == "false") token.type = TokenType::False;
    else if (text == "nil") token.type = TokenType::Nil;
    else token.type = TokenType::Identifier;
    return token;
}

Token Lexer::error_token(std::string msg) {
    Token token;
    token.type = TokenType::Error;
    token.line = line_;
    token.col = col_;
    token.string_value = std::move(msg);
    return token;
}

Parser::Parser(std::string_view source)
    : lexer_(source) {}

Result<std::vector<AstPtr>> Parser::parse_program() {
    std::vector<AstPtr> program;
    while (!check(TokenType::Eof)) {
        auto statement = parse_statement();
        if (!statement.ok()) {
            return statement.error();
        }
        program.push_back(std::move(statement).value());
    }
    return program;
}

Result<AstPtr> Parser::parse_expression() {
    return parse_assignment();
}

Result<AstPtr> Parser::parse_statement() {
    if (match(TokenType::Var)) {
        return parse_var_decl();
    }
    if (match(TokenType::If)) {
        return parse_if_stmt();
    }
    if (match(TokenType::While)) {
        return parse_while_stmt();
    }
    if (match(TokenType::Fn)) {
        return parse_fn_def();
    }
    if (match(TokenType::Return)) {
        return parse_return_stmt();
    }
    if (match(TokenType::LBrace)) {
        return parse_block();
    }
    return parse_expr_stmt();
}

Result<AstPtr> Parser::parse_var_decl() {
    auto name_token = expect(TokenType::Identifier, "expected variable name after 'var'");
    if (!name_token.ok()) {
        return name_token.error();
    }

    AstPtr initializer;
    if (match(TokenType::Eq)) {
        auto expression = parse_expression();
        if (!expression.ok()) {
            return expression.error();
        }
        initializer = std::move(expression).value();
    }

    auto semicolon = expect(TokenType::Semicolon, "expected ';' after variable declaration");
    if (!semicolon.ok()) {
        return semicolon.error();
    }

    return AstPtr{std::make_unique<VarDeclNode>(std::string(name_token.value().text),
                                                std::move(initializer))};
}

Result<AstPtr> Parser::parse_if_stmt() {
    auto left_paren = expect(TokenType::LParen, "expected '(' after 'if'");
    if (!left_paren.ok()) {
        return left_paren.error();
    }

    auto condition = parse_expression();
    if (!condition.ok()) {
        return condition.error();
    }

    auto right_paren = expect(TokenType::RParen, "expected ')' after if condition");
    if (!right_paren.ok()) {
        return right_paren.error();
    }

    auto then_branch = parse_statement();
    if (!then_branch.ok()) {
        return then_branch.error();
    }

    AstPtr else_branch;
    if (match(TokenType::Else)) {
        auto else_statement = parse_statement();
        if (!else_statement.ok()) {
            return else_statement.error();
        }
        else_branch = std::move(else_statement).value();
    }

    return AstPtr{std::make_unique<IfStmtNode>(std::move(condition).value(),
                                               std::move(then_branch).value(),
                                               std::move(else_branch))};
}

Result<AstPtr> Parser::parse_while_stmt() {
    auto left_paren = expect(TokenType::LParen, "expected '(' after 'while'");
    if (!left_paren.ok()) {
        return left_paren.error();
    }

    auto condition = parse_expression();
    if (!condition.ok()) {
        return condition.error();
    }

    auto right_paren = expect(TokenType::RParen, "expected ')' after while condition");
    if (!right_paren.ok()) {
        return right_paren.error();
    }

    auto body = parse_statement();
    if (!body.ok()) {
        return body.error();
    }

    return AstPtr{std::make_unique<WhileStmtNode>(std::move(condition).value(),
                                                  std::move(body).value())};
}

Result<AstPtr> Parser::parse_fn_def() {
    auto name_token = expect(TokenType::Identifier, "expected function name after 'fn'");
    if (!name_token.ok()) {
        return name_token.error();
    }

    auto left_paren = expect(TokenType::LParen, "expected '(' after function name");
    if (!left_paren.ok()) {
        return left_paren.error();
    }

    std::vector<std::string> params;
    if (!check(TokenType::RParen)) {
        do {
            auto param = expect(TokenType::Identifier, "expected parameter name");
            if (!param.ok()) {
                return param.error();
            }
            params.emplace_back(param.value().text);
        } while (match(TokenType::Comma));
    }

    auto right_paren = expect(TokenType::RParen, "expected ')' after parameter list");
    if (!right_paren.ok()) {
        return right_paren.error();
    }

    auto left_brace = expect(TokenType::LBrace, "expected '{' before function body");
    if (!left_brace.ok()) {
        return left_brace.error();
    }

    auto body = parse_block();
    if (!body.ok()) {
        return body.error();
    }

    return AstPtr{std::make_unique<FunctionDefNode>(std::string(name_token.value().text),
                                                    std::move(params),
                                                    std::move(body).value())};
}

Result<AstPtr> Parser::parse_return_stmt() {
    AstPtr value;
    if (!check(TokenType::Semicolon)) {
        auto expression = parse_expression();
        if (!expression.ok()) {
            return expression.error();
        }
        value = std::move(expression).value();
    }

    auto semicolon = expect(TokenType::Semicolon, "expected ';' after return statement");
    if (!semicolon.ok()) {
        return semicolon.error();
    }

    return AstPtr{std::make_unique<ReturnStmtNode>(std::move(value))};
}

Result<AstPtr> Parser::parse_block() {
    auto block = std::make_unique<BlockNode>();
    while (!check(TokenType::RBrace) && !check(TokenType::Eof)) {
        auto statement = parse_statement();
        if (!statement.ok()) {
            return statement.error();
        }
        block->statements.push_back(std::move(statement).value());
    }

    auto right_brace = expect(TokenType::RBrace, "expected '}' after block");
    if (!right_brace.ok()) {
        return right_brace.error();
    }

    return AstPtr{std::move(block)};
}

Result<AstPtr> Parser::parse_expr_stmt() {
    auto expression = parse_expression();
    if (!expression.ok()) {
        return expression.error();
    }

    auto semicolon = expect(TokenType::Semicolon, "expected ';' after expression");
    if (!semicolon.ok()) {
        return semicolon.error();
    }

    return expression;
}

Result<AstPtr> Parser::parse_assignment() {
    auto left = parse_or();
    if (!left.ok()) {
        return left.error();
    }

    if (!match(TokenType::Eq)) {
        return left;
    }

    auto right = parse_assignment();
    if (!right.ok()) {
        return right.error();
    }

    if (left.value()->kind != NodeKind::Identifier) {
        return error("invalid assignment target");
    }

    auto* identifier = static_cast<IdentifierNode*>(left.value().get());
    return AstPtr{std::make_unique<AssignmentNode>(identifier->name, std::move(right).value())};
}

Result<AstPtr> Parser::parse_or() {
    auto expression = parse_and();
    if (!expression.ok()) {
        return expression.error();
    }

    while (match(TokenType::Or)) {
        auto right = parse_and();
        if (!right.ok()) {
            return right.error();
        }
        expression = AstPtr{std::make_unique<BinaryOpNode>(TokenType::Or,
                                                           std::move(expression).value(),
                                                           std::move(right).value())};
    }
    return expression;
}

Result<AstPtr> Parser::parse_and() {
    auto expression = parse_equality();
    if (!expression.ok()) {
        return expression.error();
    }

    while (match(TokenType::And)) {
        auto right = parse_equality();
        if (!right.ok()) {
            return right.error();
        }
        expression = AstPtr{std::make_unique<BinaryOpNode>(TokenType::And,
                                                           std::move(expression).value(),
                                                           std::move(right).value())};
    }
    return expression;
}

Result<AstPtr> Parser::parse_equality() {
    auto expression = parse_comparison();
    if (!expression.ok()) {
        return expression.error();
    }

    while (check(TokenType::EqEq) || check(TokenType::BangEq)) {
        const TokenType op = advance().type;
        auto right = parse_comparison();
        if (!right.ok()) {
            return right.error();
        }
        expression = AstPtr{std::make_unique<BinaryOpNode>(op,
                                                           std::move(expression).value(),
                                                           std::move(right).value())};
    }
    return expression;
}

Result<AstPtr> Parser::parse_comparison() {
    auto expression = parse_addition();
    if (!expression.ok()) {
        return expression.error();
    }

    while (check(TokenType::Lt) || check(TokenType::LtEq) ||
           check(TokenType::Gt) || check(TokenType::GtEq)) {
        const TokenType op = advance().type;
        auto right = parse_addition();
        if (!right.ok()) {
            return right.error();
        }
        expression = AstPtr{std::make_unique<BinaryOpNode>(op,
                                                           std::move(expression).value(),
                                                           std::move(right).value())};
    }
    return expression;
}

Result<AstPtr> Parser::parse_addition() {
    auto expression = parse_multiplication();
    if (!expression.ok()) {
        return expression.error();
    }

    while (check(TokenType::Plus) || check(TokenType::Minus)) {
        const TokenType op = advance().type;
        auto right = parse_multiplication();
        if (!right.ok()) {
            return right.error();
        }
        expression = AstPtr{std::make_unique<BinaryOpNode>(op,
                                                           std::move(expression).value(),
                                                           std::move(right).value())};
    }
    return expression;
}

Result<AstPtr> Parser::parse_multiplication() {
    auto expression = parse_unary();
    if (!expression.ok()) {
        return expression.error();
    }

    while (check(TokenType::Star) || check(TokenType::Slash) || check(TokenType::Percent)) {
        const TokenType op = advance().type;
        auto right = parse_unary();
        if (!right.ok()) {
            return right.error();
        }
        expression = AstPtr{std::make_unique<BinaryOpNode>(op,
                                                           std::move(expression).value(),
                                                           std::move(right).value())};
    }
    return expression;
}

Result<AstPtr> Parser::parse_unary() {
    if (check(TokenType::Minus) || check(TokenType::Not)) {
        const TokenType op = advance().type;
        auto operand = parse_unary();
        if (!operand.ok()) {
            return operand.error();
        }
        return AstPtr{std::make_unique<UnaryOpNode>(op, std::move(operand).value())};
    }
    return parse_postfix();
}

Result<AstPtr> Parser::parse_postfix() {
    auto expression = parse_primary();
    if (!expression.ok()) {
        return expression.error();
    }

    while (true) {
        if (match(TokenType::LParen)) {
            if (expression.value()->kind != NodeKind::Identifier) {
                return error("only named functions can be called");
            }

            auto* identifier = static_cast<IdentifierNode*>(expression.value().get());
            auto call = std::make_unique<FunctionCallNode>(identifier->name);
            if (!check(TokenType::RParen)) {
                do {
                    auto arg = parse_expression();
                    if (!arg.ok()) {
                        return arg.error();
                    }
                    call->args.push_back(std::move(arg).value());
                } while (match(TokenType::Comma));
            }

            auto right_paren = expect(TokenType::RParen, "expected ')' after argument list");
            if (!right_paren.ok()) {
                return right_paren.error();
            }

            expression = AstPtr{std::move(call)};
            continue;
        }

        if (match(TokenType::LBracket)) {
            auto index = parse_expression();
            if (!index.ok()) {
                return index.error();
            }
            auto right_bracket = expect(TokenType::RBracket, "expected ']' after index");
            if (!right_bracket.ok()) {
                return right_bracket.error();
            }

            expression = AstPtr{
                std::make_unique<ArrayAccessNode>(std::move(expression).value(), std::move(index).value())};
            continue;
        }

        break;
    }

    return expression;
}

Result<AstPtr> Parser::parse_primary() {
    const Token token = advance();
    switch (token.type) {
        case TokenType::Number:
            return AstPtr{std::make_unique<NumberLiteralNode>(token.number_value)};
        case TokenType::String:
            return AstPtr{std::make_unique<StringLiteralNode>(token.string_value)};
        case TokenType::True:
            return AstPtr{std::make_unique<BoolLiteralNode>(true)};
        case TokenType::False:
            return AstPtr{std::make_unique<BoolLiteralNode>(false)};
        case TokenType::Nil:
            return AstPtr{std::make_unique<NilLiteralNode>()};
        case TokenType::Identifier: {
            std::string name(token.text);
            while (match(TokenType::Dot)) {
                auto member = expect(TokenType::Identifier, "expected identifier after '.'");
                if (!member.ok()) {
                    return member.error();
                }
                name += ".";
                name += std::string(member.value().text);
            }
            return AstPtr{std::make_unique<IdentifierNode>(std::move(name))};
        }
        case TokenType::LParen: {
            auto expression = parse_expression();
            if (!expression.ok()) {
                return expression.error();
            }
            auto right_paren = expect(TokenType::RParen, "expected ')' after expression");
            if (!right_paren.ok()) {
                return right_paren.error();
            }
            return expression;
        }
        case TokenType::LBracket: {
            auto array = std::make_unique<ArrayLiteralNode>();
            if (!check(TokenType::RBracket)) {
                do {
                    auto element = parse_expression();
                    if (!element.ok()) {
                        return element.error();
                    }
                    array->elements.push_back(std::move(element).value());
                } while (match(TokenType::Comma));
            }
            auto right_bracket = expect(TokenType::RBracket, "expected ']' after array literal");
            if (!right_bracket.ok()) {
                return right_bracket.error();
            }
            return AstPtr{std::move(array)};
        }
        case TokenType::Error:
            return error(token.string_value);
        default:
            return error("unexpected token '" + token_debug_text(token) + "'");
    }
}

Token Parser::advance() {
    return lexer_.next_token();
}

Token Parser::peek() {
    return lexer_.peek_token();
}

bool Parser::check(TokenType type) {
    return peek().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    advance();
    return true;
}

Result<Token> Parser::expect(TokenType type, std::string_view msg) {
    if (!check(type)) {
        return error(std::string(msg));
    }
    return advance();
}

Status Parser::error(std::string msg) {
    const Token token = peek();
    std::ostringstream out;
    out << msg << " at line " << token.line << ", column " << token.col;
    if (token.type != TokenType::Eof && token.type != TokenType::Error) {
        out << " near '" << token_debug_text(token) << "'";
    }
    return Status::parse_error(out.str(), std::string(kScriptEngineDomain));
}

Environment::Environment(std::shared_ptr<Environment> parent)
    : parent_(std::move(parent)) {}

void Environment::define(const std::string& name, Value val) {
    vars_[name] = std::move(val);
}

Result<Value> Environment::get(const std::string& name) const {
    auto found = vars_.find(name);
    if (found != vars_.end()) {
        return found->second;
    }
    if (parent_) {
        return parent_->get(name);
    }
    return Status::not_found("undefined variable: " + name, std::string(kScriptEngineDomain));
}

Result<void> Environment::set(const std::string& name, Value val) {
    auto found = vars_.find(name);
    if (found != vars_.end()) {
        found->second = std::move(val);
        return {};
    }
    if (parent_) {
        return parent_->set(name, std::move(val));
    }
    return Status::not_found("undefined variable: " + name, std::string(kScriptEngineDomain));
}

Interpreter::Interpreter()
    : env_(std::make_shared<Environment>()) {}

Result<Value> Interpreter::evaluate(AstNode* node) {
    if (node == nullptr) {
        return Value{};
    }

    switch (node->kind) {
        case NodeKind::NumberLiteral:
            return Value{static_cast<NumberLiteralNode*>(node)->value};
        case NodeKind::StringLiteral:
            return Value{static_cast<StringLiteralNode*>(node)->value};
        case NodeKind::BoolLiteral:
            return Value{static_cast<BoolLiteralNode*>(node)->value};
        case NodeKind::NilLiteral:
            return Value{};
        case NodeKind::ArrayLiteral: {
            auto* array_node = static_cast<ArrayLiteralNode*>(node);
            auto array = std::make_shared<ScriptArray>();
            array->elements.reserve(array_node->elements.size());
            for (const auto& element : array_node->elements) {
                auto value = evaluate(element.get());
                if (!value.ok()) {
                    return value.error();
                }
                array->elements.push_back(std::move(value).value());
            }
            return Value{std::move(array)};
        }
        case NodeKind::Identifier:
            return env_->get(static_cast<IdentifierNode*>(node)->name);
        case NodeKind::BinaryOp:
            return eval_binary(static_cast<BinaryOpNode*>(node));
        case NodeKind::UnaryOp:
            return eval_unary(static_cast<UnaryOpNode*>(node));
        case NodeKind::Assignment: {
            auto* assignment = static_cast<AssignmentNode*>(node);
            auto value = evaluate(assignment->value.get());
            if (!value.ok()) {
                return value.error();
            }
            HOLA_TRY(env_->set(assignment->name, value.value()));
            return value;
        }
        case NodeKind::FunctionCall:
            return eval_call(static_cast<FunctionCallNode*>(node));
        case NodeKind::ArrayAccess:
            return eval_array_access(static_cast<ArrayAccessNode*>(node));
        case NodeKind::Block: {
            auto* block = static_cast<BlockNode*>(node);
            auto block_env = std::make_shared<Environment>(env_);
            HOLA_TRY(execute_block(block->statements, block_env));
            return Value{};
        }
        case NodeKind::VarDecl:
        case NodeKind::IfStmt:
        case NodeKind::WhileStmt:
        case NodeKind::ReturnStmt:
        case NodeKind::FunctionDef:
            HOLA_TRY(execute(node));
            return Value{};
    }

    return Status::internal("unsupported AST node for evaluation", std::string(kScriptEngineDomain));
}

Result<void> Interpreter::execute(AstNode* node) {
    if (node == nullptr) {
        return {};
    }

    switch (node->kind) {
        case NodeKind::VarDecl: {
            auto* var = static_cast<VarDeclNode*>(node);
            Value value{};
            if (var->initializer) {
                auto evaluated = evaluate(var->initializer.get());
                if (!evaluated.ok()) {
                    return evaluated.error();
                }
                value = std::move(evaluated).value();
            }
            env_->define(var->name, std::move(value));
            return {};
        }
        case NodeKind::IfStmt: {
            auto* stmt = static_cast<IfStmtNode*>(node);
            auto condition = evaluate(stmt->condition.get());
            if (!condition.ok()) {
                return condition.error();
            }
            if (value_truthy(condition.value())) {
                return execute(stmt->then_branch.get());
            }
            if (stmt->else_branch) {
                return execute(stmt->else_branch.get());
            }
            return {};
        }
        case NodeKind::WhileStmt: {
            auto* stmt = static_cast<WhileStmtNode*>(node);
            while (true) {
                auto condition = evaluate(stmt->condition.get());
                if (!condition.ok()) {
                    return condition.error();
                }
                if (!value_truthy(condition.value())) {
                    break;
                }
                HOLA_TRY(execute(stmt->body.get()));
            }
            return {};
        }
        case NodeKind::ReturnStmt: {
            auto* stmt = static_cast<ReturnStmtNode*>(node);
            Value value{};
            if (stmt->value) {
                auto evaluated = evaluate(stmt->value.get());
                if (!evaluated.ok()) {
                    return evaluated.error();
                }
                value = std::move(evaluated).value();
            }
            throw ReturnSignal{std::move(value)};
        }
        case NodeKind::FunctionDef: {
            auto* function = static_cast<FunctionDefNode*>(node);
            script_functions_[function->name] = ScriptFunctionDef{
                function->params,
                function->body.get(),
                env_,
            };
            return {};
        }
        case NodeKind::Block: {
            auto* block = static_cast<BlockNode*>(node);
            auto block_env = std::make_shared<Environment>(env_);
            return execute_block(block->statements, block_env);
        }
        default: {
            auto ignored = evaluate(node);
            if (!ignored.ok()) {
                return ignored.error();
            }
            return {};
        }
    }
}

Result<void> Interpreter::execute_block(const std::vector<AstPtr>& stmts,
                                        std::shared_ptr<Environment> env) {
    EnvironmentScope scope(*this, std::move(env));
    for (const auto& statement : stmts) {
        HOLA_TRY(execute(statement.get()));
    }
    return {};
}

void Interpreter::register_native(const std::string& name, NativeFunction fn) {
    natives_[name] = std::move(fn);
}

Result<Value> Interpreter::eval_binary(BinaryOpNode* node) {
    if (node->op == TokenType::Or) {
        auto left = evaluate(node->left.get());
        if (!left.ok()) {
            return left.error();
        }
        if (value_truthy(left.value())) {
            return left;
        }
        return evaluate(node->right.get());
    }

    if (node->op == TokenType::And) {
        auto left = evaluate(node->left.get());
        if (!left.ok()) {
            return left.error();
        }
        if (!value_truthy(left.value())) {
            return left;
        }
        return evaluate(node->right.get());
    }

    auto left = evaluate(node->left.get());
    if (!left.ok()) {
        return left.error();
    }
    auto right = evaluate(node->right.get());
    if (!right.ok()) {
        return right.error();
    }

    switch (node->op) {
        case TokenType::Plus:
            if (value_is_string(left.value()) || value_is_string(right.value())) {
                return Value{value_to_string(left.value()) + value_to_string(right.value())};
            }
            return Value{value_to_number(left.value()) + value_to_number(right.value())};
        case TokenType::Minus:
            return Value{value_to_number(left.value()) - value_to_number(right.value())};
        case TokenType::Star:
            return Value{value_to_number(left.value()) * value_to_number(right.value())};
        case TokenType::Slash: {
            const f64 divisor = value_to_number(right.value());
            if (std::fabs(divisor) <= 1e-12) {
                return Status::invalid_argument("division by zero", std::string(kScriptEngineDomain));
            }
            return Value{value_to_number(left.value()) / divisor};
        }
        case TokenType::Percent: {
            const f64 divisor = value_to_number(right.value());
            if (std::fabs(divisor) <= 1e-12) {
                return Status::invalid_argument("modulo by zero", std::string(kScriptEngineDomain));
            }
            return Value{std::fmod(value_to_number(left.value()), divisor)};
        }
        case TokenType::EqEq:
            return Value{value_equals(left.value(), right.value())};
        case TokenType::BangEq:
            return Value{!value_equals(left.value(), right.value())};
        case TokenType::Lt:
            return Value{value_to_number(left.value()) < value_to_number(right.value())};
        case TokenType::LtEq:
            return Value{value_to_number(left.value()) <= value_to_number(right.value())};
        case TokenType::Gt:
            return Value{value_to_number(left.value()) > value_to_number(right.value())};
        case TokenType::GtEq:
            return Value{value_to_number(left.value()) >= value_to_number(right.value())};
        default:
            return Status::internal("unsupported binary operator", std::string(kScriptEngineDomain));
    }
}

Result<Value> Interpreter::eval_unary(UnaryOpNode* node) {
    auto operand = evaluate(node->operand.get());
    if (!operand.ok()) {
        return operand.error();
    }

    switch (node->op) {
        case TokenType::Minus:
            return Value{-value_to_number(operand.value())};
        case TokenType::Not:
            return Value{!value_truthy(operand.value())};
        default:
            return Status::internal("unsupported unary operator", std::string(kScriptEngineDomain));
    }
}

Result<Value> Interpreter::eval_call(FunctionCallNode* node) {
    std::vector<Value> args;
    args.reserve(node->args.size());
    for (const auto& arg : node->args) {
        auto value = evaluate(arg.get());
        if (!value.ok()) {
            return value.error();
        }
        args.push_back(std::move(value).value());
    }

    if (auto native = natives_.find(node->name); native != natives_.end()) {
        return native->second(args);
    }

    if (auto function = script_functions_.find(node->name); function != script_functions_.end()) {
        auto fn_env = std::make_shared<Environment>(function->second.closure);
        for (size_t index = 0; index < function->second.params.size(); ++index) {
            fn_env->define(function->second.params[index], index < args.size() ? args[index] : Value{});
        }

        EnvironmentScope scope(*this, fn_env);
        try {
            HOLA_TRY(execute(function->second.body));
        } catch (const ReturnSignal& signal) {
            return signal.value;
        }
        return Value{};
    }

    std::vector<ScriptValue> script_args;
    script_args.reserve(args.size());
    for (const auto& arg : args) {
        script_args.push_back(value_to_script_value(arg));
    }

    auto result = ScriptAPI::instance().call(node->name, script_args);
    if (result.ok()) {
        return script_value_to_value(result.value());
    }

    return result.error().with_context("script call '" + node->name + "'");
}

Result<Value> Interpreter::eval_array_access(ArrayAccessNode* node) {
    auto object = evaluate(node->object.get());
    if (!object.ok()) {
        return object.error();
    }
    auto index = evaluate(node->index.get());
    if (!index.ok()) {
        return index.error();
    }

    const i64 offset = static_cast<i64>(std::llround(value_to_number(index.value())));
    if (offset < 0) {
        return Status::invalid_argument("array index cannot be negative", std::string(kScriptEngineDomain));
    }

    if (value_is_array(object.value())) {
        auto array = value_to_array(object.value());
        if (!array || static_cast<size_t>(offset) >= array->elements.size()) {
            return Status::not_found("array index out of range", std::string(kScriptEngineDomain));
        }
        return array->elements[static_cast<size_t>(offset)];
    }

    if (value_is_string(object.value())) {
        const auto text = value_to_string(object.value());
        if (static_cast<size_t>(offset) >= text.size()) {
            return Status::not_found("string index out of range", std::string(kScriptEngineDomain));
        }
        return Value{std::string(1, text[static_cast<size_t>(offset)])};
    }

    return Status::invalid_argument("indexing requires an array or string", std::string(kScriptEngineDomain));
}

ScriptEngine::ScriptEngine()
    : global_env_(std::make_shared<Environment>())
    , interpreter_() {
    interpreter_.set_environment(global_env_);
    register_builtins();
}

Result<Value> ScriptEngine::execute(std::string_view source) {
    Parser parser(source);
    auto program = parser.parse_program();
    if (!program.ok()) {
        return program.error();
    }

    ast_storage_.push_back(std::move(program).value());
    auto& nodes = ast_storage_.back();

    if (nodes.empty()) {
        return Value{};
    }

    Value last_value{};
    try {
        for (size_t index = 0; index < nodes.size(); ++index) {
            const bool is_last = index + 1 == nodes.size();
            AstNode* node = nodes[index].get();
            switch (node->kind) {
                case NodeKind::NumberLiteral:
                case NodeKind::StringLiteral:
                case NodeKind::BoolLiteral:
                case NodeKind::NilLiteral:
                case NodeKind::ArrayLiteral:
                case NodeKind::Identifier:
                case NodeKind::BinaryOp:
                case NodeKind::UnaryOp:
                case NodeKind::Assignment:
                case NodeKind::FunctionCall:
                case NodeKind::ArrayAccess: {
                    auto value = interpreter_.evaluate(node);
                    if (!value.ok()) {
                        return value.error();
                    }
                    if (is_last) {
                        last_value = std::move(value).value();
                    }
                    break;
                }
                default:
                    HOLA_TRY(interpreter_.execute(node));
                    break;
            }
        }
    } catch (const ReturnSignal& signal) {
        last_value = signal.value;
    }

    return last_value;
}

void ScriptEngine::register_function(const std::string& name, NativeFunction fn) {
    interpreter_.register_native(name, std::move(fn));
}

void ScriptEngine::set_variable(const std::string& name, Value val) {
    global_env_->define(name, std::move(val));
}

Result<Value> ScriptEngine::get_variable(const std::string& name) const {
    return global_env_->get(name);
}

void ScriptEngine::register_builtins() {
    register_function("print", [this](const std::vector<Value>& args) -> Result<Value> {
        std::string line;
        for (size_t index = 0; index < args.size(); ++index) {
            if (index > 0) {
                line += " ";
            }
            line += value_repr(args[index]);
        }
        output_.push_back(std::move(line));
        return Value{};
    });

    register_function("len", [](const std::vector<Value>& args) -> Result<Value> {
        if (args.empty()) {
            return Status::invalid_argument("len expects one argument", std::string(kScriptEngineDomain));
        }
        if (value_is_string(args[0])) {
            return Value{static_cast<f64>(value_to_string(args[0]).size())};
        }
        if (value_is_array(args[0])) {
            auto array = value_to_array(args[0]);
            return Value{static_cast<f64>(array ? array->elements.size() : 0)};
        }
        return Status::invalid_argument("len expects a string or array", std::string(kScriptEngineDomain));
    });

    register_function("type", [](const std::vector<Value>& args) -> Result<Value> {
        if (args.empty()) {
            return Value{std::string("nil")};
        }
        return Value{type_name(args[0])};
    });
}

} // namespace hola::automation
