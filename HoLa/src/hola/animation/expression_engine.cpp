// expression_engine.cpp
#include "hola/animation/expression_engine.h"
#include "hola/algo/random.h"
#include "hola/algo/vector_ops.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>
#include <sstream>
#include <stack>
#include <cassert>

namespace hola {

namespace {

algo::RandomEngine& expr_random_engine() {
    static thread_local algo::RandomEngine engine(42u);
    return engine;
}

} // namespace

const i32 ExprBuiltins::perm_table_[512] = {
    151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,
    140,36,103,30,69,142,8,99,37,240,21,10,23,190,6,148,
    247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,
    57,177,33,88,237,149,56,87,174,20,125,136,171,168,68,175,
    74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,
    60,211,133,230,220,105,92,41,55,46,245,40,244,102,143,54,
    65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,
    200,196,135,130,116,188,159,86,164,100,109,198,173,186,3,64,
    52,217,226,250,124,123,5,202,38,147,118,126,255,82,85,212,
    207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,
    119,248,152,2,44,154,163,70,221,153,101,155,167,43,172,9,
    129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,
    218,246,97,228,251,34,242,193,238,210,144,12,191,179,162,241,
    81,51,145,235,249,14,239,107,49,192,214,31,181,199,106,157,
    184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,
    222,114,67,29,24,72,243,141,128,195,78,66,215,61,156,180,
    151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,
    140,36,103,30,69,142,8,99,37,240,21,10,23,190,6,148,
    247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,
    57,177,33,88,237,149,56,87,174,20,125,136,171,168,68,175,
    74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,
    60,211,133,230,220,105,92,41,55,46,245,40,244,102,143,54,
    65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,
    200,196,135,130,116,188,159,86,164,100,109,198,173,186,3,64,
    52,217,226,250,124,123,5,202,38,147,118,126,255,82,85,212,
    207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,
    119,248,152,2,44,154,163,70,221,153,101,155,167,43,172,9,
    129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,
    218,246,97,228,251,34,242,193,238,210,144,12,191,179,162,241,
    81,51,145,235,249,14,239,107,49,192,214,31,181,199,106,157,
    184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,
    222,114,67,29,24,72,243,141,128,195,78,66,215,61,156,180
};

f64 ExprBuiltins::fade(f64 t) { return t*t*t*(t*(t*6.0-15.0)+10.0); }

f64 ExprBuiltins::grad_1d(i32 hash, f64 x) { return (hash & 1) ? -x : x; }

f64 ExprBuiltins::grad_2d(i32 hash, f64 x, f64 y) {
    i32 h = hash & 3;
    f64 u = (h < 2) ? x : y;
    f64 v = (h < 2) ? y : x;
    return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
}

f64 ExprBuiltins::perlin_noise_1d(f64 x) {
    i32 xi = static_cast<i32>(std::floor(x)) & 255;
    f64 xf = x - std::floor(x);
    f64 u = fade(xf);
    i32 a = perm_table_[xi], b = perm_table_[xi + 1];
    return (1.0 - u) * grad_1d(a, xf) + u * grad_1d(b, xf - 1.0);
}

f64 ExprBuiltins::perlin_noise_2d(f64 x, f64 y) {
    i32 xi = static_cast<i32>(std::floor(x)) & 255;
    i32 yi = static_cast<i32>(std::floor(y)) & 255;
    f64 xf = x - std::floor(x);
    f64 yf = y - std::floor(y);
    f64 u = fade(xf), v = fade(yf);
    i32 aa = perm_table_[perm_table_[xi] + yi];
    i32 ab = perm_table_[perm_table_[xi] + yi + 1];
    i32 ba = perm_table_[perm_table_[xi + 1] + yi];
    i32 bb = perm_table_[perm_table_[xi + 1] + yi + 1];
    f64 x1 = (1.0-u)*grad_2d(aa,xf,yf) + u*grad_2d(ba,xf-1.0,yf);
    f64 x2 = (1.0-u)*grad_2d(ab,xf,yf-1.0) + u*grad_2d(bb,xf-1.0,yf-1.0);
    return (1.0-v)*x1 + v*x2;
}

f64 ExprBuiltins::fbm_1d(f64 t, i32 octaves, f64 lacunarity, f64 gain) {
    f64 sum = 0.0, amp = 1.0, freq = 1.0;
    for (i32 i = 0; i < octaves; ++i) { sum += amp*perlin_noise_1d(t*freq); freq *= lacunarity; amp *= gain; }
    return sum;
}

f64 ExprBuiltins::turbulence_1d(f64 t, i32 octaves, f64 lacunarity, f64 gain) {
    f64 sum = 0.0, amp = 1.0, freq = 1.0;
    for (i32 i = 0; i < octaves; ++i) { sum += amp*std::abs(perlin_noise_1d(t*freq)); freq *= lacunarity; amp *= gain; }
    return sum;
}

// ============================================================
// ExprLexer
// ============================================================
ExprLexer::ExprLexer(const std::string& source)
    : source_(source), pos_(0), len_(static_cast<i32>(source.size())) {}

char ExprLexer::peek() const { return at_end() ? '\0' : source_[pos_]; }
char ExprLexer::advance() { return source_[pos_++]; }
bool ExprLexer::at_end() const { return pos_ >= len_; }

void ExprLexer::skip_whitespace() {
    while (!at_end() && (source_[pos_] == ' ' || source_[pos_] == '\t' ||
           source_[pos_] == '\r' || source_[pos_] == '\n')) ++pos_;
}

ExprToken ExprLexer::scan_number() {
    i32 start = pos_;
    while (!at_end() && (std::isdigit((unsigned char)source_[pos_]) || source_[pos_] == '.')) ++pos_;
    if (!at_end() && (source_[pos_] == 'e' || source_[pos_] == 'E')) {
        ++pos_;
        if (!at_end() && (source_[pos_] == '+' || source_[pos_] == '-')) ++pos_;
        while (!at_end() && std::isdigit((unsigned char)source_[pos_])) ++pos_;
    }
    return ExprToken(TokenType::Number, source_.substr(start, pos_ - start), start);
}

ExprToken ExprLexer::scan_identifier() {
    i32 start = pos_;
    while (!at_end() && (std::isalnum((unsigned char)source_[pos_]) || source_[pos_] == '_')) ++pos_;
    return ExprToken(TokenType::Identifier, source_.substr(start, pos_ - start), start);
}

ExprToken ExprLexer::scan_string() {
    i32 start = pos_;
    char quote = advance();
    std::string result;
    while (!at_end() && source_[pos_] != quote) {
        if (source_[pos_] == '\\' && pos_ + 1 < len_) {
            ++pos_;
            switch (source_[pos_]) {
                case 'n': result += '\n'; break;
                case 't': result += '\t'; break;
                case '\\': result += '\\'; break;
                default: result += source_[pos_]; break;
            }
        } else { result += source_[pos_]; }
        ++pos_;
    }
    if (!at_end()) ++pos_;
    return ExprToken(TokenType::String, result, start);
}

ExprToken ExprLexer::scan_operator() {
    i32 start = pos_;
    char c = advance();
    if (!at_end()) {
        char next = source_[pos_];
        if (c == '*' && next == '*') { ++pos_; return ExprToken(TokenType::Operator, "**", start); }
        if (c == '=' && next == '=') { ++pos_; return ExprToken(TokenType::Operator, "==", start); }
        if (c == '!' && next == '=') { ++pos_; return ExprToken(TokenType::Operator, "!=", start); }
        if (c == '<' && next == '=') { ++pos_; return ExprToken(TokenType::Operator, "<=", start); }
        if (c == '>' && next == '=') { ++pos_; return ExprToken(TokenType::Operator, ">=", start); }
        if (c == '&' && next == '&') { ++pos_; return ExprToken(TokenType::Operator, "&&", start); }
        if (c == '|' && next == '|') { ++pos_; return ExprToken(TokenType::Operator, "||", start); }
    }
    return ExprToken(TokenType::Operator, std::string(1, c), start);
}

std::vector<ExprToken> ExprLexer::tokenize() {
    std::vector<ExprToken> tokens;
    while (!at_end()) {
        skip_whitespace();
        if (at_end()) break;
        char c = source_[pos_];
        if (std::isdigit((unsigned char)c) ||
            (c == '.' && pos_+1 < len_ && std::isdigit((unsigned char)source_[pos_+1])))
            tokens.push_back(scan_number());
        else if (std::isalpha((unsigned char)c) || c == '_')
            tokens.push_back(scan_identifier());
        else if (c == '"' || c == '\'')
            tokens.push_back(scan_string());
        else if (c == '(') tokens.push_back(ExprToken(TokenType::LeftParen, "(", pos_++));
        else if (c == ')') tokens.push_back(ExprToken(TokenType::RightParen, ")", pos_++));
        else if (c == '[') tokens.push_back(ExprToken(TokenType::LeftBracket, "[", pos_++));
        else if (c == ']') tokens.push_back(ExprToken(TokenType::RightBracket, "]", pos_++));
        else if (c == ',') tokens.push_back(ExprToken(TokenType::Comma, ",", pos_++));
        else if (c == '.') tokens.push_back(ExprToken(TokenType::Dot, ".", pos_++));
        else if (c == '?') tokens.push_back(ExprToken(TokenType::Question, "?", pos_++));
        else if (c == ':') tokens.push_back(ExprToken(TokenType::Colon, ":", pos_++));
        else tokens.push_back(scan_operator());
    }
    tokens.push_back(ExprToken(TokenType::EndOfInput, "", pos_));
    return tokens;
}

// ============================================================
// ExprParser
// ============================================================
ExprParser::ExprParser(const std::vector<ExprToken>& tokens)
    : tokens_(tokens), pos_(0) {}

const ExprToken& ExprParser::current() const { return tokens_[pos_]; }

const ExprToken& ExprParser::advance() { return tokens_[pos_++]; }

bool ExprParser::match(TokenType type) {
    if (current().type == type) { ++pos_; return true; }
    return false;
}

bool ExprParser::match(TokenType type, const std::string& value) {
    if (current().type == type && current().value == value) { ++pos_; return true; }
    return false;
}

void ExprParser::expect(TokenType type, const std::string& msg) {
    if (current().type != type)
        throw std::runtime_error(msg.empty() ? "Unexpected token: " + current().value : msg);
    ++pos_;
}

i32 ExprParser::get_precedence(const std::string& op) const {
    if (op == "||") return 1;
    if (op == "&&") return 2;
    if (op == "==" || op == "!=") return 3;
    if (op == "<" || op == ">" || op == "<=" || op == ">=") return 4;
    if (op == "+" || op == "-") return 5;
    if (op == "*" || op == "/" || op == "%") return 6;
    if (op == "**") return 7;
    return -1;
}

bool ExprParser::is_right_assoc(const std::string& op) const {
    return op == "**";
}

BinaryOp ExprParser::to_binary_op(const std::string& op) const {
    if (op == "+") return BinaryOp::Add;
    if (op == "-") return BinaryOp::Sub;
    if (op == "*") return BinaryOp::Mul;
    if (op == "/") return BinaryOp::Div;
    if (op == "%") return BinaryOp::Mod;
    if (op == "**") return BinaryOp::Pow;
    if (op == "==") return BinaryOp::Eq;
    if (op == "!=") return BinaryOp::Neq;
    if (op == "<") return BinaryOp::Lt;
    if (op == ">") return BinaryOp::Gt;
    if (op == "<=") return BinaryOp::Lte;
    if (op == ">=") return BinaryOp::Gte;
    if (op == "&&") return BinaryOp::And;
    if (op == "||") return BinaryOp::Or;
    throw std::runtime_error("Unknown operator: " + op);
}

ExprNodePtr ExprParser::parse() {
    auto node = parse_ternary();
    if (current().type != TokenType::EndOfInput)
        throw std::runtime_error("Unexpected token after expression: " + current().value);
    return node;
}

ExprNodePtr ExprParser::parse_ternary() {
    auto node = parse_expression(0);
    if (current().type == TokenType::Question) {
        ++pos_;
        auto true_branch = parse_ternary();
        expect(TokenType::Colon, "Expected ':' in ternary");
        auto false_branch = parse_ternary();
        return std::make_shared<TernaryNode>(node, true_branch, false_branch);
    }
    return node;
}

ExprNodePtr ExprParser::parse_expression(i32 min_prec) {
    auto left = parse_unary();
    left = parse_postfix(left);
    while (current().type == TokenType::Operator) {
        auto op = current().value;
        i32 prec = get_precedence(op);
        if (prec < min_prec) break;
        ++pos_;
        i32 next_prec = is_right_assoc(op) ? prec : prec + 1;
        auto right = parse_expression(next_prec);
        left = std::make_shared<BinaryOpNode>(to_binary_op(op), left, right);
    }
    return left;
}

ExprNodePtr ExprParser::parse_unary() {
    if (current().type == TokenType::Operator && current().value == "-") {
        ++pos_;
        auto operand = parse_unary();
        return std::make_shared<UnaryOpNode>(UnaryOp::Negate, operand);
    }
    if (current().type == TokenType::Operator && current().value == "!") {
        ++pos_;
        auto operand = parse_unary();
        return std::make_shared<UnaryOpNode>(UnaryOp::Not, operand);
    }
    return parse_primary();
}

ExprNodePtr ExprParser::parse_primary() {
    auto& tok = current();
    if (tok.type == TokenType::Number) {
        f64 val = std::stod(tok.value);
        ++pos_;
        return std::make_shared<NumberNode>(val);
    }
    if (tok.type == TokenType::String) {
        auto val = tok.value;
        ++pos_;
        return std::make_shared<StringNode>(val);
    }
    if (tok.type == TokenType::Identifier) {
        auto name = tok.value;
        ++pos_;
        if (current().type == TokenType::LeftParen)
            return parse_function_call(name);
        return std::make_shared<IdentifierNode>(name);
    }
    if (tok.type == TokenType::LeftParen) {
        ++pos_;
        auto node = parse_ternary();
        expect(TokenType::RightParen, "Expected ')'");
        return node;
    }
    throw std::runtime_error("Unexpected token: " + tok.value);
}

ExprNodePtr ExprParser::parse_function_call(const std::string& name) {
    expect(TokenType::LeftParen);
    std::vector<ExprNodePtr> args;
    if (current().type != TokenType::RightParen) {
        args.push_back(parse_ternary());
        while (match(TokenType::Comma))
            args.push_back(parse_ternary());
    }
    expect(TokenType::RightParen, "Expected ')' after arguments");
    return std::make_shared<FunctionCallNode>(name, std::move(args));
}

ExprNodePtr ExprParser::parse_postfix(ExprNodePtr node) {
    while (true) {
        if (current().type == TokenType::Dot) {
            ++pos_;
            if (current().type != TokenType::Identifier)
                throw std::runtime_error("Expected member name after '.'");
            auto member = current().value;
            ++pos_;
            if (current().type == TokenType::LeftParen) {
                auto call = parse_function_call(member);
                auto fc = std::static_pointer_cast<FunctionCallNode>(call);
                fc->args.insert(fc->args.begin(), node);
                node = call;
            } else {
                node = std::make_shared<MemberAccessNode>(node, member);
            }
        } else if (current().type == TokenType::LeftBracket) {
            ++pos_;
            auto index = parse_ternary();
            expect(TokenType::RightBracket, "Expected ']'");
            node = std::make_shared<ArrayAccessNode>(node, index);
        } else {
            break;
        }
    }
    return node;
}

// ============================================================
// ExprContext
// ============================================================
void ExprContext::set_variable(const std::string& name, ExprValue value) {
    variables_[name] = std::move(value);
}

ExprValue ExprContext::get_variable(const std::string& name) const {
    auto it = variables_.find(name);
    if (it != variables_.end()) return it->second;
    throw std::runtime_error("Undefined variable: " + name);
}

bool ExprContext::has_variable(const std::string& name) const {
    return variables_.count(name) > 0;
}

// ============================================================
// ExprBuiltins
// ============================================================
ExprBuiltins::ExprBuiltins() {
    register_math_functions();
    register_random_functions();
    register_noise_functions();
    register_wiggle_functions();
    register_time_functions();
    register_loop_functions();
    register_interpolation_functions();
    register_vector_functions();
    register_color_functions();
    register_string_functions();
}

void ExprBuiltins::register_function(const std::string& name, BuiltinFn fn) {
    functions_[name] = std::move(fn);
}

bool ExprBuiltins::has_function(const std::string& name) const {
    return functions_.count(name) > 0;
}

ExprValue ExprBuiltins::call(const std::string& name, const std::vector<ExprValue>& args, ExprContext& ctx) const {
    auto it = functions_.find(name);
    if (it == functions_.end()) throw std::runtime_error("Unknown function: " + name);
    return it->second(args, ctx);
}

static f64 as_num(const ExprValue& v) {
    return std::holds_alternative<f64>(v) ? std::get<f64>(v) : 0.0;
}

static std::string as_str(const ExprValue& v) {
    if (std::holds_alternative<std::string>(v)) return std::get<std::string>(v);
    std::ostringstream oss;
    oss << std::get<f64>(v);
    return oss.str();
}

void ExprBuiltins::register_math_functions() {
    register_function("abs", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::abs(as_num(a.at(0)));
    });
    register_function("floor", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::floor(as_num(a.at(0)));
    });
    register_function("ceil", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::ceil(as_num(a.at(0)));
    });
    register_function("round", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::round(as_num(a.at(0)));
    });
    register_function("min", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::min(as_num(a.at(0)), as_num(a.at(1)));
    });
    register_function("max", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::max(as_num(a.at(0)), as_num(a.at(1)));
    });
    register_function("clamp", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 v = as_num(a.at(0)), lo = as_num(a.at(1)), hi = as_num(a.at(2));
        return std::max(lo, std::min(hi, v));
    });
    register_function("sqrt", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::sqrt(as_num(a.at(0)));
    });
    register_function("pow", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::pow(as_num(a.at(0)), as_num(a.at(1)));
    });
    register_function("log", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::log(as_num(a.at(0)));
    });
    register_function("exp", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::exp(as_num(a.at(0)));
    });
    register_function("sin", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::sin(as_num(a.at(0)));
    });
    register_function("cos", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::cos(as_num(a.at(0)));
    });
    register_function("tan", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::tan(as_num(a.at(0)));
    });
    register_function("asin", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::asin(as_num(a.at(0)));
    });
    register_function("acos", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::acos(as_num(a.at(0)));
    });
    register_function("atan", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::atan(as_num(a.at(0)));
    });
    register_function("atan2", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::atan2(as_num(a.at(0)), as_num(a.at(1)));
    });
    register_function("fmod", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return std::fmod(as_num(a.at(0)), as_num(a.at(1)));
    });
    register_function("sign", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 v = as_num(a.at(0));
        return (v > 0.0) ? 1.0 : (v < 0.0) ? -1.0 : 0.0;
    });
    register_function("PI", [](const std::vector<ExprValue>&, ExprContext&) -> ExprValue {
        return 3.14159265358979323846;
    });
    register_function("E", [](const std::vector<ExprValue>&, ExprContext&) -> ExprValue {
        return 2.71828182845904523536;
    });
    register_function("degToRad", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return as_num(a.at(0)) * 3.14159265358979323846 / 180.0;
    });
    register_function("radToDeg", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return as_num(a.at(0)) * 180.0 / 3.14159265358979323846;
    });
}

void ExprBuiltins::register_random_functions() {
    register_function("random", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 min_value = a.empty() ? 0.0 : as_num(a[0]);
        f64 max_value = a.size() < 2 ? 1.0 : as_num(a[1]);
        return expr_random_engine().uniform_f64(min_value, max_value);
    });
    register_function("seedRandom", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        algo::u64 seed = a.empty() ? 42u : static_cast<algo::u64>(std::llround(as_num(a[0])));
        expr_random_engine().seed_engine(seed);
        return 0.0;
    });
    register_function("gaussRandom", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 mean = a.empty() ? 0.0 : as_num(a[0]);
        f64 stddev = a.size() < 2 ? 1.0 : as_num(a[1]);
        return expr_random_engine().normal_f64(mean, stddev);
    });
}

void ExprBuiltins::register_noise_functions() {
    register_function("noise", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        if (a.size() >= 2)
            return perlin_noise_2d(as_num(a[0]), as_num(a[1]));
        return perlin_noise_1d(as_num(a.at(0)));
    });
    register_function("fbm", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 t = as_num(a.at(0));
        i32 oct = a.size() > 1 ? static_cast<i32>(as_num(a[1])) : 6;
        f64 lac = a.size() > 2 ? as_num(a[2]) : 2.0;
        f64 g = a.size() > 3 ? as_num(a[3]) : 0.5;
        return fbm_1d(t, oct, lac, g);
    });
    register_function("turbulence", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 t = as_num(a.at(0));
        i32 oct = a.size() > 1 ? static_cast<i32>(as_num(a[1])) : 6;
        f64 lac = a.size() > 2 ? as_num(a[2]) : 2.0;
        f64 g = a.size() > 3 ? as_num(a[3]) : 0.5;
        return turbulence_1d(t, oct, lac, g);
    });
}

void ExprBuiltins::register_wiggle_functions() {
    register_function("wiggle", [](const std::vector<ExprValue>& a, ExprContext& ctx) -> ExprValue {
        f64 freq = as_num(a.at(0));
        f64 amp = as_num(a.at(1));
        i32 octaves = a.size() > 2 ? static_cast<i32>(as_num(a[2])) : 1;
        f64 amp_mult = a.size() > 3 ? as_num(a[3]) : 0.5;
        f64 t = ctx.time * freq;
        f64 result = 0.0, cur_amp = amp;
        for (i32 i = 0; i < octaves; ++i) {
            result += cur_amp * perlin_noise_1d(t + i * 73.0);
            t *= 2.0;
            cur_amp *= amp_mult;
        }
        return ctx.this_property + result;
    });
    register_function("temporalWiggle", [](const std::vector<ExprValue>& a, ExprContext& ctx) -> ExprValue {
        f64 freq = as_num(a.at(0));
        f64 amp = as_num(a.at(1));
        return ctx.this_property + amp * perlin_noise_1d(ctx.time * freq);
    });
}

void ExprBuiltins::register_time_functions() {
    register_function("time", [](const std::vector<ExprValue>&, ExprContext& ctx) -> ExprValue {
        return ctx.time;
    });
    register_function("frame", [](const std::vector<ExprValue>&, ExprContext& ctx) -> ExprValue {
        return static_cast<f64>(ctx.frame);
    });
    register_function("fps", [](const std::vector<ExprValue>&, ExprContext& ctx) -> ExprValue {
        return ctx.fps;
    });
    register_function("timeToFrames", [](const std::vector<ExprValue>& a, ExprContext& ctx) -> ExprValue {
        return as_num(a.at(0)) * ctx.fps;
    });
    register_function("framesToTime", [](const std::vector<ExprValue>& a, ExprContext& ctx) -> ExprValue {
        return as_num(a.at(0)) / ctx.fps;
    });
}

void ExprBuiltins::register_loop_functions() {
    register_function("loopIn", [](const std::vector<ExprValue>& a, ExprContext& ctx) -> ExprValue {
        f64 duration = a.empty() ? 1.0 : as_num(a[0]);
        if (duration <= 0.0) return ctx.this_property;
        f64 t = std::fmod(ctx.time, duration);
        if (t < 0.0) t += duration;
        return t / duration;
    });
    register_function("loopOut", [](const std::vector<ExprValue>& a, ExprContext& ctx) -> ExprValue {
        f64 duration = a.empty() ? 1.0 : as_num(a[0]);
        if (duration <= 0.0) return ctx.this_property;
        f64 t = std::fmod(ctx.time, duration);
        if (t < 0.0) t += duration;
        return t / duration;
    });
    register_function("pingpong", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 t = as_num(a.at(0));
        f64 len = a.size() > 1 ? as_num(a[1]) : 1.0;
        if (len <= 0.0) return 0.0;
        f64 phase = std::fmod(t, 2.0 * len);
        if (phase < 0.0) phase += 2.0 * len;
        return phase <= len ? phase : 2.0 * len - phase;
    });
}

void ExprBuiltins::register_interpolation_functions() {
    register_function("lerp", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 lo = as_num(a.at(0)), hi = as_num(a.at(1)), t = as_num(a.at(2));
        return lo + (hi - lo) * t;
    });
    register_function("linear", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 t = as_num(a.at(0));
        f64 t_min = as_num(a.at(1)), t_max = as_num(a.at(2));
        f64 v_min = as_num(a.at(3)), v_max = as_num(a.at(4));
        if (t <= t_min) return v_min;
        if (t >= t_max) return v_max;
        return v_min + (v_max - v_min) * ((t - t_min) / (t_max - t_min));
    });
    register_function("ease", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 t = as_num(a.at(0));
        f64 t_min = as_num(a.at(1)), t_max = as_num(a.at(2));
        f64 v_min = as_num(a.at(3)), v_max = as_num(a.at(4));
        if (t <= t_min) return v_min;
        if (t >= t_max) return v_max;
        f64 frac = (t - t_min) / (t_max - t_min);
        frac = frac * frac * (3.0 - 2.0 * frac);
        return v_min + (v_max - v_min) * frac;
    });
    register_function("easeIn", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 t = as_num(a.at(0));
        f64 t_min = as_num(a.at(1)), t_max = as_num(a.at(2));
        f64 v_min = as_num(a.at(3)), v_max = as_num(a.at(4));
        if (t <= t_min) return v_min;
        if (t >= t_max) return v_max;
        f64 frac = (t - t_min) / (t_max - t_min);
        return v_min + (v_max - v_min) * frac * frac;
    });
    register_function("easeOut", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 t = as_num(a.at(0));
        f64 t_min = as_num(a.at(1)), t_max = as_num(a.at(2));
        f64 v_min = as_num(a.at(3)), v_max = as_num(a.at(4));
        if (t <= t_min) return v_min;
        if (t >= t_max) return v_max;
        f64 frac = (t - t_min) / (t_max - t_min);
        return v_min + (v_max - v_min) * (1.0 - (1.0 - frac) * (1.0 - frac));
    });
    register_function("smoothstep", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 edge0 = as_num(a.at(0)), edge1 = as_num(a.at(1)), x = as_num(a.at(2));
        f64 t = std::max(0.0, std::min(1.0, (x - edge0) / (edge1 - edge0)));
        return t * t * (3.0 - 2.0 * t);
    });
    register_function("remap", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 v = as_num(a.at(0));
        f64 in_lo = as_num(a.at(1)), in_hi = as_num(a.at(2));
        f64 out_lo = as_num(a.at(3)), out_hi = as_num(a.at(4));
        if (std::abs(in_hi - in_lo) < 1e-12) return out_lo;
        return out_lo + (out_hi - out_lo) * ((v - in_lo) / (in_hi - in_lo));
    });
}

void ExprBuiltins::register_vector_functions() {
    register_function("length", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        std::vector<f64> values;
        values.reserve(a.size());
        for (const auto& value : a) {
            values.push_back(as_num(value));
        }
        return algo::l2_norm(std::span<const f64>(values.data(), values.size()));
    });
    register_function("dot", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        if (a.size() >= 2 && (a.size() % 2) == 0) {
            size_t half = a.size() / 2;
            std::vector<f64> lhs;
            std::vector<f64> rhs;
            lhs.reserve(half);
            rhs.reserve(half);
            for (size_t i = 0; i < half; ++i) {
                lhs.push_back(as_num(a[i]));
                rhs.push_back(as_num(a[half + i]));
            }
            return algo::dot(
                std::span<const f64>(lhs.data(), lhs.size()),
                std::span<const f64>(rhs.data(), rhs.size()));
        }
        throw std::runtime_error("dot expects an even number of scalar components");
    });
    register_function("normalize", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        std::vector<f64> values;
        values.reserve(a.size());
        for (const auto& value : a) {
            values.push_back(as_num(value));
        }
        // ExprValue is scalar/string-only today, so normalize exposes the first normalized component.
        f64 len = algo::l2_norm(std::span<const f64>(values.data(), values.size()));
        return len > 1e-12 ? as_num(a.at(0)) / len : 0.0;
    });
    register_function("distance", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        if (a.size() >= 4) {
            f64 dx = as_num(a[0]) - as_num(a[2]);
            f64 dy = as_num(a[1]) - as_num(a[3]);
            return std::sqrt(dx*dx + dy*dy);
        }
        return std::abs(as_num(a.at(0)) - as_num(a.at(1)));
    });
}

void ExprBuiltins::register_color_functions() {
    register_function("rgbToHsl", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 r = as_num(a.at(0)), g = as_num(a.at(1)), b = as_num(a.at(2));
        f64 mx = std::max({r, g, b}), mn = std::min({r, g, b});
        return (mx + mn) / 2.0;
    });
    register_function("hslToRgb", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        f64 h = as_num(a.at(0)), s = as_num(a.at(1)), l = as_num(a.at(2));
        f64 c = (1.0 - std::abs(2.0 * l - 1.0)) * s;
        f64 x = c * (1.0 - std::abs(std::fmod(h * 6.0, 2.0) - 1.0));
        return c + (l - c / 2.0);
    });
}

void ExprBuiltins::register_string_functions() {
    register_function("toString", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return as_str(a.at(0));
    });
    register_function("toNumber", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        if (std::holds_alternative<f64>(a.at(0))) return a.at(0);
        try { return ExprValue(std::stod(std::get<std::string>(a.at(0)))); }
        catch (...) { return ExprValue(0.0); }
    });
    register_function("strlen", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        return static_cast<f64>(as_str(a.at(0)).size());
    });
    register_function("substr", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        auto s = as_str(a.at(0));
        i32 start = static_cast<i32>(as_num(a.at(1)));
        i32 len = a.size() > 2 ? static_cast<i32>(as_num(a[2])) : static_cast<i32>(s.size());
        if (start < 0) start = 0;
        if (start >= static_cast<i32>(s.size())) return ExprValue(std::string(""));
        return ExprValue(s.substr(start, len));
    });
    register_function("concat", [](const std::vector<ExprValue>& a, ExprContext&) -> ExprValue {
        std::string result;
        for (auto& v : a) result += as_str(v);
        return ExprValue(result);
    });
}

// ============================================================
// ExprEvaluator
// ============================================================
ExprEvaluator::ExprEvaluator(ExprBuiltins& builtins) : builtins_(builtins) {}

f64 ExprEvaluator::to_number(const ExprValue& v) const {
    return std::holds_alternative<f64>(v) ? std::get<f64>(v) : 0.0;
}

std::string ExprEvaluator::to_string_val(const ExprValue& v) const {
    if (std::holds_alternative<std::string>(v)) return std::get<std::string>(v);
    std::ostringstream oss;
    oss << std::get<f64>(v);
    return oss.str();
}

bool ExprEvaluator::is_truthy(const ExprValue& v) const {
    if (std::holds_alternative<f64>(v)) return std::get<f64>(v) != 0.0;
    return !std::get<std::string>(v).empty();
}

ExprValue ExprEvaluator::evaluate(const ExprNodePtr& ast, ExprContext& ctx) {
    if (!ast) throw std::runtime_error("Null AST node");
    switch (ast->kind) {
        case ExprNodeKind::Number:
            return eval_number(static_cast<const NumberNode*>(ast.get()));
        case ExprNodeKind::String:
            return eval_string(static_cast<const StringNode*>(ast.get()));
        case ExprNodeKind::Identifier:
            return eval_identifier(static_cast<const IdentifierNode*>(ast.get()), ctx);
        case ExprNodeKind::BinaryOp:
            return eval_binary(static_cast<const BinaryOpNode*>(ast.get()), ctx);
        case ExprNodeKind::UnaryOp:
            return eval_unary(static_cast<const UnaryOpNode*>(ast.get()), ctx);
        case ExprNodeKind::FunctionCall:
            return eval_function_call(static_cast<const FunctionCallNode*>(ast.get()), ctx);
        case ExprNodeKind::MemberAccess:
            return eval_member_access(static_cast<const MemberAccessNode*>(ast.get()), ctx);
        case ExprNodeKind::Ternary:
            return eval_ternary(static_cast<const TernaryNode*>(ast.get()), ctx);
        case ExprNodeKind::ArrayAccess:
            return eval_array_access(static_cast<const ArrayAccessNode*>(ast.get()), ctx);
    }
    throw std::runtime_error("Unknown AST node kind");
}

ExprValue ExprEvaluator::eval_number(const NumberNode* node) {
    return node->value;
}

ExprValue ExprEvaluator::eval_string(const StringNode* node) {
    return node->value;
}

ExprValue ExprEvaluator::eval_identifier(const IdentifierNode* node, ExprContext& ctx) {
    const auto& name = node->name;
    // Built-in constants
    if (name == "time") return ctx.time;
    if (name == "frame") return static_cast<f64>(ctx.frame);
    if (name == "fps") return ctx.fps;
    if (name == "value" || name == "thisProperty") return ctx.this_property;
    if (name == "PI" || name == "pi") return 3.14159265358979323846;
    if (name == "E" || name == "e") return 2.71828182845904523536;
    if (name == "true") return 1.0;
    if (name == "false") return 0.0;
    if (ctx.has_variable(name)) return ctx.get_variable(name);
    throw std::runtime_error("Undefined identifier: " + name);
}

ExprValue ExprEvaluator::eval_binary(const BinaryOpNode* node, ExprContext& ctx) {
    auto lv = evaluate(node->left, ctx);
    auto rv = evaluate(node->right, ctx);
    // String concatenation with +
    if (node->op == BinaryOp::Add &&
        (std::holds_alternative<std::string>(lv) || std::holds_alternative<std::string>(rv))) {
        return to_string_val(lv) + to_string_val(rv);
    }
    f64 l = to_number(lv), r = to_number(rv);
    switch (node->op) {
        case BinaryOp::Add: return l + r;
        case BinaryOp::Sub: return l - r;
        case BinaryOp::Mul: return l * r;
        case BinaryOp::Div: return r != 0.0 ? l / r : 0.0;
        case BinaryOp::Mod: return r != 0.0 ? std::fmod(l, r) : 0.0;
        case BinaryOp::Pow: return std::pow(l, r);
        case BinaryOp::Eq:  return (l == r) ? 1.0 : 0.0;
        case BinaryOp::Neq: return (l != r) ? 1.0 : 0.0;
        case BinaryOp::Lt:  return (l < r) ? 1.0 : 0.0;
        case BinaryOp::Gt:  return (l > r) ? 1.0 : 0.0;
        case BinaryOp::Lte: return (l <= r) ? 1.0 : 0.0;
        case BinaryOp::Gte: return (l >= r) ? 1.0 : 0.0;
        case BinaryOp::And: return (l != 0.0 && r != 0.0) ? 1.0 : 0.0;
        case BinaryOp::Or:  return (l != 0.0 || r != 0.0) ? 1.0 : 0.0;
    }
    return 0.0;
}

ExprValue ExprEvaluator::eval_unary(const UnaryOpNode* node, ExprContext& ctx) {
    auto val = evaluate(node->operand, ctx);
    f64 v = to_number(val);
    switch (node->op) {
        case UnaryOp::Negate: return -v;
        case UnaryOp::Not:    return (v == 0.0) ? 1.0 : 0.0;
    }
    return 0.0;
}

ExprValue ExprEvaluator::eval_function_call(const FunctionCallNode* node, ExprContext& ctx) {
    std::vector<ExprValue> args;
    args.reserve(node->args.size());
    for (auto& arg : node->args)
        args.push_back(evaluate(arg, ctx));
    return builtins_.call(node->name, args, ctx);
}

ExprValue ExprEvaluator::eval_member_access(const MemberAccessNode* node, ExprContext& ctx) {
    // Handle node.property cross-references
    auto obj = evaluate(node->object, ctx);
    if (std::holds_alternative<std::string>(obj) && ctx.property_ref) {
        return ctx.property_ref(std::get<std::string>(obj), node->member);
    }
    // For identifier.member pattern
    if (node->object->kind == ExprNodeKind::Identifier) {
        auto id = static_cast<const IdentifierNode*>(node->object.get());
        if (ctx.property_ref)
            return ctx.property_ref(id->name, node->member);
    }
    throw std::runtime_error("Cannot access member '" + node->member + "'");
}

ExprValue ExprEvaluator::eval_ternary(const TernaryNode* node, ExprContext& ctx) {
    auto cond = evaluate(node->condition, ctx);
    return is_truthy(cond) ? evaluate(node->true_branch, ctx) : evaluate(node->false_branch, ctx);
}

ExprValue ExprEvaluator::eval_array_access(const ArrayAccessNode* node, ExprContext& ctx) {
    auto obj = evaluate(node->object, ctx);
    auto idx = evaluate(node->index, ctx);
    // String indexing
    if (std::holds_alternative<std::string>(obj)) {
        auto& s = std::get<std::string>(obj);
        i32 i = static_cast<i32>(to_number(idx));
        if (i >= 0 && i < static_cast<i32>(s.size()))
            return std::string(1, s[i]);
        return std::string("");
    }
    return 0.0;
}

// ============================================================
// Expression
// ============================================================
ExprBuiltins Expression::shared_builtins_;

Expression::Expression(const std::string& source) {
    compile(source);
}

bool Expression::compile(const std::string& source) {
    source_ = source;
    is_valid_ = false;
    error_msg_.clear();
    ast_.reset();
    try {
        ExprLexer lexer(source);
        auto tokens = lexer.tokenize();
        ExprParser parser(tokens);
        ast_ = parser.parse();
        is_valid_ = true;
    } catch (const std::exception& e) {
        error_msg_ = e.what();
        is_valid_ = false;
    }
    return is_valid_;
}

ExprValue Expression::evaluate(ExprContext& ctx) {
    if (!is_valid_ || !ast_)
        throw std::runtime_error("Cannot evaluate invalid expression: " + error_msg_);
    ExprEvaluator evaluator(shared_builtins_);
    return evaluator.evaluate(ast_, ctx);
}

std::vector<std::pair<std::string, std::string>> Expression::depends_on() const {
    std::vector<std::pair<std::string, std::string>> deps;
    if (ast_) extract_dependencies(ast_, deps);
    return deps;
}

void Expression::extract_dependencies(const ExprNodePtr& node,
                                       std::vector<std::pair<std::string, std::string>>& deps) const {
    if (!node) return;
    if (node->kind == ExprNodeKind::MemberAccess) {
        auto ma = static_cast<const MemberAccessNode*>(node.get());
        if (ma->object->kind == ExprNodeKind::Identifier) {
            auto id = static_cast<const IdentifierNode*>(ma->object.get());
            deps.emplace_back(id->name, ma->member);
        }
        extract_dependencies(ma->object, deps);
    } else if (node->kind == ExprNodeKind::BinaryOp) {
        auto bn = static_cast<const BinaryOpNode*>(node.get());
        extract_dependencies(bn->left, deps);
        extract_dependencies(bn->right, deps);
    } else if (node->kind == ExprNodeKind::UnaryOp) {
        auto un = static_cast<const UnaryOpNode*>(node.get());
        extract_dependencies(un->operand, deps);
    } else if (node->kind == ExprNodeKind::FunctionCall) {
        auto fc = static_cast<const FunctionCallNode*>(node.get());
        for (auto& arg : fc->args) extract_dependencies(arg, deps);
    } else if (node->kind == ExprNodeKind::Ternary) {
        auto tn = static_cast<const TernaryNode*>(node.get());
        extract_dependencies(tn->condition, deps);
        extract_dependencies(tn->true_branch, deps);
        extract_dependencies(tn->false_branch, deps);
    } else if (node->kind == ExprNodeKind::ArrayAccess) {
        auto aa = static_cast<const ArrayAccessNode*>(node.get());
        extract_dependencies(aa->object, deps);
        extract_dependencies(aa->index, deps);
    }
}

// ============================================================
// ExpressionLink
// ============================================================
ExprValue ExpressionLink::evaluate_at(f64 time, ExprContext& ctx) {
    ctx.time = time;
    return expression.evaluate(ctx);
}

// ============================================================
// ExpressionManager
// ============================================================
void ExpressionManager::add_link(ExpressionLink link) {
    // Replace existing link for same target
    for (auto& existing : links_) {
        if (existing.target_node_id == link.target_node_id &&
            existing.target_property == link.target_property) {
            existing = std::move(link);
            return;
        }
    }
    links_.push_back(std::move(link));
}

void ExpressionManager::remove_link(const std::string& node_id, const std::string& property) {
    links_.erase(
        std::remove_if(links_.begin(), links_.end(),
            [&](const ExpressionLink& l) {
                return l.target_node_id == node_id && l.target_property == property;
            }),
        links_.end());
}

ExpressionLink* ExpressionManager::find_link(const std::string& node_id, const std::string& property) {
    for (auto& link : links_) {
        if (link.target_node_id == node_id && link.target_property == property)
            return &link;
    }
    return nullptr;
}

void ExpressionManager::evaluate_all(f64 time, ExprContext& ctx) {
    for (auto& link : links_) {
        if (!link.enabled) continue;
        try {
            link.evaluate_at(time, ctx);
        } catch (...) {
            // Skip failed expressions
        }
    }
}

std::vector<ExpressionManager::DepEdge> ExpressionManager::build_dependency_graph() const {
    std::vector<DepEdge> edges;
    for (auto& link : links_) {
        auto deps = link.expression.depends_on();
        for (auto& dep : deps) {
            edges.push_back({dep.first, dep.second,
                             link.target_node_id, link.target_property});
        }
    }
    return edges;
}

bool ExpressionManager::detect_cycles() const {
    auto edges = build_dependency_graph();
    std::unordered_map<std::string, std::vector<std::string>> adj;
    std::set<std::string> all_keys;
    for (auto& e : edges) {
        std::string from_key = e.from_node + "." + e.from_property;
        std::string to_key = e.to_node + "." + e.to_property;
        adj[from_key].push_back(to_key);
        all_keys.insert(from_key);
        all_keys.insert(to_key);
    }
    // 0=unvisited, 1=in-progress, 2=done
    std::unordered_map<std::string, i32> state;
    for (auto& k : all_keys) state[k] = 0;
    for (auto& k : all_keys) {
        if (state[k] == 0 && dfs_cycle_check(k, state, adj))
            return true;
    }
    return false;
}

bool ExpressionManager::dfs_cycle_check(
    const std::string& key,
    std::unordered_map<std::string, i32>& state,
    const std::unordered_map<std::string, std::vector<std::string>>& adj) const {
    state[key] = 1;
    auto it = adj.find(key);
    if (it != adj.end()) {
        for (auto& neighbor : it->second) {
            if (state[neighbor] == 1) return true;
            if (state[neighbor] == 0 && dfs_cycle_check(neighbor, state, adj))
                return true;
        }
    }
    state[key] = 2;
    return false;
}

} // namespace hola
