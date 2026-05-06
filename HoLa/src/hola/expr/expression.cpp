#include "hola/expr/expression.h"
#include <cmath>
#include <cctype>
#include <algorithm>
#include <random>

namespace hola::expr {

// ---- Tokenizer ----

enum class TokenType {
    Number, Ident, Op, LParen, RParen, Comma, Semicolon,
    Question, Colon, Assign, End
};

struct Token {
    TokenType type = TokenType::End;
    std::string text;
    f64 number = 0.0;
};

class Tokenizer {
public:
    explicit Tokenizer(std::string_view src) : src_(src), pos_(0) {}

    Token next() {
        skip_whitespace();
        if (pos_ >= src_.size()) return {TokenType::End, "", 0.0};

        char c = src_[pos_];

        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '.' && pos_ + 1 < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_ + 1])))) {
            return read_number();
        }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            return read_ident();
        }

        // Two-char operators
        if (pos_ + 1 < src_.size()) {
            char c2 = src_[pos_ + 1];
            if (c == '=' && c2 == '=') { pos_ += 2; return {TokenType::Op, "==", 0.0}; }
            if (c == '!' && c2 == '=') { pos_ += 2; return {TokenType::Op, "!=", 0.0}; }
            if (c == '<' && c2 == '=') { pos_ += 2; return {TokenType::Op, "<=", 0.0}; }
            if (c == '>' && c2 == '=') { pos_ += 2; return {TokenType::Op, ">=", 0.0}; }
            if (c == '&' && c2 == '&') { pos_ += 2; return {TokenType::Op, "&&", 0.0}; }
            if (c == '|' && c2 == '|') { pos_ += 2; return {TokenType::Op, "||", 0.0}; }
        }

        // Single-char tokens
        if (c == '(') { ++pos_; return {TokenType::LParen, "(", 0.0}; }
        if (c == ')') { ++pos_; return {TokenType::RParen, ")", 0.0}; }
        if (c == ',') { ++pos_; return {TokenType::Comma, ",", 0.0}; }
        if (c == ';') { ++pos_; return {TokenType::Semicolon, ";", 0.0}; }
        if (c == '?') { ++pos_; return {TokenType::Question, "?", 0.0}; }
        if (c == ':') { ++pos_; return {TokenType::Colon, ":", 0.0}; }

        // '=' (assignment) vs '==' (already handled above)
        if (c == '=') { ++pos_; return {TokenType::Assign, "=", 0.0}; }

        // Single-char comparison operators
        if (c == '<') { ++pos_; return {TokenType::Op, "<", 0.0}; }
        if (c == '>') { ++pos_; return {TokenType::Op, ">", 0.0}; }
        if (c == '!') { ++pos_; return {TokenType::Op, "!", 0.0}; }

        if (c == '+' || c == '-' || c == '*' || c == '/' || c == '%' || c == '^') {
            ++pos_;
            return {TokenType::Op, std::string(1, c), 0.0};
        }

        return {TokenType::End, "", 0.0};
    }

    size_t pos() const { return pos_; }

private:
    void skip_whitespace() {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_])))
            ++pos_;
    }

    Token read_number() {
        size_t start = pos_;
        while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_])))
            ++pos_;
        if (pos_ < src_.size() && src_[pos_] == '.') {
            ++pos_;
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_])))
                ++pos_;
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-'))
                ++pos_;
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_])))
                ++pos_;
        }
        std::string s(src_.substr(start, pos_ - start));
        f64 val = std::stod(s);
        return {TokenType::Number, s, val};
    }

    Token read_ident() {
        size_t start = pos_;
        while (pos_ < src_.size() && (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_'))
            ++pos_;
        std::string s(src_.substr(start, pos_ - start));
        return {TokenType::Ident, s, 0.0};
    }

    std::string_view src_;
    size_t pos_;
};

// ---- Recursive descent parser ----
// Precedence (lowest to highest):
//   sequence (;)
//   assignment (=)
//   ternary (? :)
//   logical_or (||)
//   logical_and (&&)
//   comparison (==, !=, <, >, <=, >=)
//   additive (+, -)
//   multiplicative (*, /, %)
//   power (^)
//   unary (-, +, !)
//   primary (number, variable, function call, parenthesized)

class Parser {
public:
    explicit Parser(std::string_view src) : tok_(src) { advance(); }

    Result<std::unique_ptr<Expression::AstNode>> parse_expression() {
        auto result = parse_sequence();
        if (!result) return result.error();
        if (current_.type != TokenType::End) {
            return Status::parse_error("Unexpected token: " + current_.text, "expr");
        }
        return result;
    }

private:
    using AstNode = Expression::AstNode;
    using NodeType = Expression::NodeType;

    void advance() { current_ = tok_.next(); }

    // sequence: assignment (';' assignment)* — last value is result
    Result<std::unique_ptr<AstNode>> parse_sequence() {
        auto first = parse_assignment();
        if (!first) return first.error();

        if (current_.type != TokenType::Semicolon) {
            return first;
        }

        auto seq = std::make_unique<AstNode>();
        seq->type = NodeType::Sequence;
        seq->args.push_back(std::move(first.value()));

        while (current_.type == TokenType::Semicolon) {
            advance();
            if (current_.type == TokenType::End) break;
            auto next_expr = parse_assignment();
            if (!next_expr) return next_expr.error();
            seq->args.push_back(std::move(next_expr.value()));
        }
        return {std::move(seq)};
    }

    // assignment: ident '=' assignment | ternary
    Result<std::unique_ptr<AstNode>> parse_assignment() {
        // Look ahead: if current is Ident and next is '=', it's assignment
        if (current_.type == TokenType::Ident) {
            // Save state
            std::string name = current_.text;
            Tokenizer saved_tok = tok_;
            Token saved_current = current_;

            advance();
            if (current_.type == TokenType::Assign) {
                advance();
                auto val = parse_assignment(); // right-associative
                if (!val) return val.error();

                auto node = std::make_unique<AstNode>();
                node->type = NodeType::Assignment;
                node->name = name;
                node->left = std::move(val.value());
                return {std::move(node)};
            }
            // Not assignment, restore
            tok_ = saved_tok;
            current_ = saved_current;
        }
        return parse_ternary();
    }

    // ternary: logical_or ('?' ternary ':' ternary)?
    Result<std::unique_ptr<AstNode>> parse_ternary() {
        auto cond = parse_logical_or();
        if (!cond) return cond.error();

        if (current_.type == TokenType::Question) {
            advance();
            auto true_branch = parse_ternary();
            if (!true_branch) return true_branch.error();

            if (current_.type != TokenType::Colon) {
                return Status::parse_error("Expected ':' in ternary expression", "expr");
            }
            advance();
            auto false_branch = parse_ternary();
            if (!false_branch) return false_branch.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::Ternary;
            node->condition = std::move(cond.value());
            node->left = std::move(true_branch.value());
            node->right = std::move(false_branch.value());
            return {std::move(node)};
        }
        return cond;
    }

    // logical_or: logical_and ('||' logical_and)*
    Result<std::unique_ptr<AstNode>> parse_logical_or() {
        auto left = parse_logical_and();
        if (!left) return left.error();

        while (current_.type == TokenType::Op && current_.text == "||") {
            advance();
            auto right = parse_logical_and();
            if (!right) return right.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::BinaryOp;
            node->name = "||";
            node->left = std::move(left.value());
            node->right = std::move(right.value());
            left = std::move(node);
        }
        return left;
    }

    // logical_and: comparison ('&&' comparison)*
    Result<std::unique_ptr<AstNode>> parse_logical_and() {
        auto left = parse_comparison();
        if (!left) return left.error();

        while (current_.type == TokenType::Op && current_.text == "&&") {
            advance();
            auto right = parse_comparison();
            if (!right) return right.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::BinaryOp;
            node->name = "&&";
            node->left = std::move(left.value());
            node->right = std::move(right.value());
            left = std::move(node);
        }
        return left;
    }

    // comparison: additive (('==' | '!=' | '<' | '>' | '<=' | '>=') additive)*
    Result<std::unique_ptr<AstNode>> parse_comparison() {
        auto left = parse_additive();
        if (!left) return left.error();

        while (current_.type == TokenType::Op &&
               (current_.text == "==" || current_.text == "!=" ||
                current_.text == "<"  || current_.text == ">"  ||
                current_.text == "<=" || current_.text == ">=")) {
            std::string op_name = current_.text;
            advance();
            auto right = parse_additive();
            if (!right) return right.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::BinaryOp;
            node->name = op_name;
            node->left = std::move(left.value());
            node->right = std::move(right.value());
            left = std::move(node);
        }
        return left;
    }

    // additive: multiplicative (('+' | '-') multiplicative)*
    Result<std::unique_ptr<AstNode>> parse_additive() {
        auto left = parse_multiplicative();
        if (!left) return left.error();

        while (current_.type == TokenType::Op && (current_.text == "+" || current_.text == "-")) {
            char op = current_.text[0];
            advance();
            auto right = parse_multiplicative();
            if (!right) return right.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::BinaryOp;
            node->op = op;
            node->left = std::move(left.value());
            node->right = std::move(right.value());
            left = std::move(node);
        }
        return left;
    }

    // multiplicative: power (('*' | '/' | '%') power)*
    Result<std::unique_ptr<AstNode>> parse_multiplicative() {
        auto left = parse_power();
        if (!left) return left.error();

        while (current_.type == TokenType::Op && (current_.text == "*" || current_.text == "/" || current_.text == "%")) {
            char op = current_.text[0];
            advance();
            auto right = parse_power();
            if (!right) return right.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::BinaryOp;
            node->op = op;
            node->left = std::move(left.value());
            node->right = std::move(right.value());
            left = std::move(node);
        }
        return left;
    }

    // power: unary ('^' power)?  (right-associative)
    Result<std::unique_ptr<AstNode>> parse_power() {
        auto base = parse_unary();
        if (!base) return base.error();

        if (current_.type == TokenType::Op && current_.text == "^") {
            advance();
            auto exp = parse_power();
            if (!exp) return exp.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::BinaryOp;
            node->op = '^';
            node->left = std::move(base.value());
            node->right = std::move(exp.value());
            return {std::move(node)};
        }
        return base;
    }

    // unary: '-' unary | '+' unary | '!' unary | primary
    Result<std::unique_ptr<AstNode>> parse_unary() {
        if (current_.type == TokenType::Op && current_.text == "-") {
            advance();
            auto operand = parse_unary();
            if (!operand) return operand.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::UnaryOp;
            node->op = '-';
            node->left = std::move(operand.value());
            return {std::move(node)};
        }
        if (current_.type == TokenType::Op && current_.text == "+") {
            advance();
            return parse_unary();
        }
        if (current_.type == TokenType::Op && current_.text == "!") {
            advance();
            auto operand = parse_unary();
            if (!operand) return operand.error();

            auto node = std::make_unique<AstNode>();
            node->type = NodeType::UnaryOp;
            node->op = '!';
            node->left = std::move(operand.value());
            return {std::move(node)};
        }
        return parse_primary();
    }

    // primary: number | ident '(' args ')' | ident | '(' expr ')'
    Result<std::unique_ptr<AstNode>> parse_primary() {
        if (current_.type == TokenType::Number) {
            auto node = std::make_unique<AstNode>();
            node->type = NodeType::Number;
            node->number = current_.number;
            advance();
            return {std::move(node)};
        }

        if (current_.type == TokenType::Ident) {
            std::string name = current_.text;
            advance();

            // function call?
            if (current_.type == TokenType::LParen) {
                advance();
                auto node = std::make_unique<AstNode>();
                node->type = NodeType::FuncCall;
                node->name = name;

                if (current_.type != TokenType::RParen) {
                    auto arg = parse_ternary();
                    if (!arg) return arg.error();
                    node->args.push_back(std::move(arg.value()));

                    while (current_.type == TokenType::Comma) {
                        advance();
                        auto next_arg = parse_ternary();
                        if (!next_arg) return next_arg.error();
                        node->args.push_back(std::move(next_arg.value()));
                    }
                }

                if (current_.type != TokenType::RParen) {
                    return Status::parse_error("Expected ')' after function arguments", "expr");
                }
                advance();
                return {std::move(node)};
            }

            // named constant
            if (name == "pi" || name == "PI") {
                auto node = std::make_unique<AstNode>();
                node->type = NodeType::Number;
                node->number = 3.14159265358979323846;
                return {std::move(node)};
            }
            if (name == "e" || name == "E") {
                auto node = std::make_unique<AstNode>();
                node->type = NodeType::Number;
                node->number = 2.71828182845904523536;
                return {std::move(node)};
            }

            // variable
            auto node = std::make_unique<AstNode>();
            node->type = NodeType::Variable;
            node->name = name;
            return {std::move(node)};
        }

        if (current_.type == TokenType::LParen) {
            advance();
            auto inner = parse_ternary();
            if (!inner) return inner.error();
            if (current_.type != TokenType::RParen) {
                return Status::parse_error("Expected ')'", "expr");
            }
            advance();
            return inner;
        }

        return Status::parse_error("Unexpected token: " + current_.text, "expr");
    }

    Tokenizer tok_;
    Token current_;
};

// ---- Expression implementation ----

Result<Expression> Expression::parse(std::string_view text) {
    if (text.empty()) {
        return Status::parse_error("Empty expression", "expr");
    }

    Parser parser(text);
    auto ast = parser.parse_expression();
    if (!ast) return ast.error();

    Expression expr;
    expr.text_ = std::string(text);
    expr.root_ = std::move(ast.value());
    return {std::move(expr)};
}

Result<f64> Expression::evaluate() const {
    if (!root_) {
        return Status::failed_precondition("Expression not parsed", "expr");
    }
    return eval_node(*root_);
}

void Expression::set_variable(std::string_view name, f64 value) {
    variables_[std::string(name)] = value;
}

bool Expression::uses_variable(std::string_view name) const {
    auto vars = variables();
    return std::find(vars.begin(), vars.end(), std::string(name)) != vars.end();
}

std::vector<std::string> Expression::variables() const {
    std::vector<std::string> out;
    if (root_) {
        collect_variables(*root_, out);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void Expression::collect_variables(const AstNode& node, std::vector<std::string>& out) {
    switch (node.type) {
        case NodeType::Variable:
            out.push_back(node.name);
            break;
        case NodeType::UnaryOp:
            if (node.left) collect_variables(*node.left, out);
            break;
        case NodeType::BinaryOp:
            if (node.left) collect_variables(*node.left, out);
            if (node.right) collect_variables(*node.right, out);
            break;
        case NodeType::FuncCall:
            for (auto& arg : node.args) {
                if (arg) collect_variables(*arg, out);
            }
            break;
        case NodeType::Ternary:
            if (node.condition) collect_variables(*node.condition, out);
            if (node.left) collect_variables(*node.left, out);
            if (node.right) collect_variables(*node.right, out);
            break;
        case NodeType::Assignment:
            // The assigned-to variable name is not a "referenced" variable in the read sense
            if (node.left) collect_variables(*node.left, out);
            break;
        case NodeType::Sequence:
            for (auto& child : node.args) {
                if (child) collect_variables(*child, out);
            }
            break;
        default:
            break;
    }
}

// Simple hash for noise/random
static f64 hash_f64(f64 x) {
    // A simple pseudo-random hash based on sine
    return std::fmod(std::sin(x * 12.9898) * 43758.5453, 1.0);
}

static f64 smoothstep_impl(f64 edge0, f64 edge1, f64 x) {
    f64 t = std::fmin(std::fmax((x - edge0) / (edge1 - edge0), 0.0), 1.0);
    return t * t * (3.0 - 2.0 * t);
}

Result<f64> Expression::eval_node(const AstNode& node) const {
    switch (node.type) {
        case NodeType::Number:
            return node.number;

        case NodeType::Variable: {
            auto it = variables_.find(node.name);
            if (it == variables_.end()) {
                return Status::not_found("Undefined variable: " + node.name, "expr");
            }
            return it->second;
        }

        case NodeType::UnaryOp: {
            auto val = eval_node(*node.left);
            if (!val) return val.error();
            if (node.op == '-') return -val.value();
            if (node.op == '!') return val.value() == 0.0 ? 1.0 : 0.0;
            return val;
        }

        case NodeType::BinaryOp: {
            // Multi-char operators stored in name
            if (!node.name.empty()) {
                auto lv = eval_node(*node.left);
                if (!lv) return lv.error();
                auto rv = eval_node(*node.right);
                if (!rv) return rv.error();
                f64 l = lv.value(), r = rv.value();

                if (node.name == "==") return (l == r) ? 1.0 : 0.0;
                if (node.name == "!=") return (l != r) ? 1.0 : 0.0;
                if (node.name == "<")  return (l < r)  ? 1.0 : 0.0;
                if (node.name == ">")  return (l > r)  ? 1.0 : 0.0;
                if (node.name == "<=") return (l <= r) ? 1.0 : 0.0;
                if (node.name == ">=") return (l >= r) ? 1.0 : 0.0;
                if (node.name == "&&") return (l != 0.0 && r != 0.0) ? 1.0 : 0.0;
                if (node.name == "||") return (l != 0.0 || r != 0.0) ? 1.0 : 0.0;

                return Status::internal("Unknown multi-char operator: " + node.name, "expr");
            }

            // Single-char operators
            auto lv = eval_node(*node.left);
            if (!lv) return lv.error();
            auto rv = eval_node(*node.right);
            if (!rv) return rv.error();
            f64 l = lv.value(), r = rv.value();

            switch (node.op) {
                case '+': return l + r;
                case '-': return l - r;
                case '*': return l * r;
                case '/':
                    if (r == 0.0) return Status::invalid_argument("Division by zero", "expr");
                    return l / r;
                case '%':
                    if (r == 0.0) return Status::invalid_argument("Modulo by zero", "expr");
                    return std::fmod(l, r);
                case '^': return std::pow(l, r);
                default:
                    return Status::internal("Unknown operator", "expr");
            }
        }

        case NodeType::Ternary: {
            auto cond = eval_node(*node.condition);
            if (!cond) return cond.error();
            if (cond.value() != 0.0) {
                return eval_node(*node.left);
            } else {
                return eval_node(*node.right);
            }
        }

        case NodeType::Assignment: {
            auto val = eval_node(*node.left);
            if (!val) return val.error();
            variables_[node.name] = val.value();
            return val.value();
        }

        case NodeType::Sequence: {
            f64 last = 0.0;
            for (auto& child : node.args) {
                auto val = eval_node(*child);
                if (!val) return val.error();
                last = val.value();
            }
            return last;
        }

        case NodeType::FuncCall: {
            const auto& name = node.name;
            std::vector<f64> args;
            args.reserve(node.args.size());
            for (auto& a : node.args) {
                auto v = eval_node(*a);
                if (!v) return v.error();
                args.push_back(v.value());
            }

            // 1-arg functions
            if (args.size() == 1) {
                f64 a = args[0];
                if (name == "sin")      return std::sin(a);
                if (name == "cos")      return std::cos(a);
                if (name == "tan")      return std::tan(a);
                if (name == "asin")     return std::asin(a);
                if (name == "acos")     return std::acos(a);
                if (name == "atan")     return std::atan(a);
                if (name == "abs")      return std::abs(a);
                if (name == "sqrt")     return std::sqrt(a);
                if (name == "floor")    return std::floor(a);
                if (name == "ceil")     return std::ceil(a);
                if (name == "round")    return std::round(a);
                if (name == "log")      return std::log(a);
                if (name == "exp")      return std::exp(a);
                if (name == "sinh")     return std::sinh(a);
                if (name == "cosh")     return std::cosh(a);
                if (name == "tanh")     return std::tanh(a);
                if (name == "log2")     return std::log2(a);
                if (name == "log10")    return std::log10(a);
                if (name == "sign")     return (a > 0.0) ? 1.0 : (a < 0.0) ? -1.0 : 0.0;
                if (name == "fract")    return a - std::floor(a);
                if (name == "degrees")  return a * (180.0 / 3.14159265358979323846);
                if (name == "radians")  return a * (3.14159265358979323846 / 180.0);
                if (name == "noise")    return hash_f64(a);
                if (name == "random")   return std::abs(hash_f64(a));
            }

            // 2-arg functions
            if (args.size() == 2) {
                f64 a = args[0], b = args[1];
                if (name == "min")      return std::fmin(a, b);
                if (name == "max")      return std::fmax(a, b);
                if (name == "pow")      return std::pow(a, b);
                if (name == "atan")     return std::atan2(a, b);
                if (name == "fmod")     return std::fmod(a, b);
                if (name == "length")   return std::sqrt(a * a + b * b);
            }

            // 3-arg functions
            if (args.size() == 3) {
                f64 a = args[0], b = args[1], c = args[2];
                if (name == "clamp")      return std::fmin(std::fmax(a, b), c);
                if (name == "lerp")       return a + (b - a) * c;
                if (name == "smoothstep") return smoothstep_impl(a, b, c);
                if (name == "length3")    return std::sqrt(a * a + b * b + c * c);
            }

            return Status::not_found("Unknown function: " + name + " with " +
                                     std::to_string(args.size()) + " args", "expr");
        }
    }

    return Status::internal("Unknown AST node type", "expr");
}

// ---- ExpressionContext ----

void ExpressionContext::bind_to(Expression& expr) const {
    expr.set_variable("time", time);
    expr.set_variable("frame", frame);
    expr.set_variable("fps", fps);
    expr.set_variable("duration", duration);
    expr.set_variable("container_duration", container_duration);
    expr.set_variable("source_duration", source_duration);
    expr.set_variable("value", value);
    expr.set_variable("speed", speed);
}

} // namespace hola::expr
