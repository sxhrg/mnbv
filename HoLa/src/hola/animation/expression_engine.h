// hola/animation/expression_engine.h - 表达式引擎
// 对标 AE Expressions / Nuke TCL / Houdini VEX：
// - 数学表达式求值
// - 属性引用（跨节点/跨属性）
// - 时间函数（time/frame/fps）
// - 噪声函数（wiggle/random/noise）
// - 循环函数（loopIn/loopOut/pingpong）
// - 条件表达式

#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>
#include <variant>
#include <optional>
#include <cstdint>
#include <cmath>
#include <set>
#include <stdexcept>

namespace hola {

// ============================================================
// Basic type aliases
// ============================================================
using i32 = std::int32_t;
using f32 = float;
using f64 = double;

struct Rational {
    i32 num = 0;
    i32 den = 1;
    f64 to_f64() const { return den != 0 ? static_cast<f64>(num) / den : 0.0; }
};

// Forward declarations
class Signal;

// ============================================================
// 1. ExprToken - expression token
// ============================================================
enum class TokenType : i32 {
    Number,
    Identifier,
    Operator,
    LeftParen,
    RightParen,
    Comma,
    Dot,
    String,
    LeftBracket,
    RightBracket,
    Question,
    Colon,
    EndOfInput
};

struct ExprToken {
    TokenType   type     = TokenType::EndOfInput;
    std::string value;
    i32         position = 0;

    ExprToken() = default;
    ExprToken(TokenType t, std::string v, i32 pos)
        : type(t), value(std::move(v)), position(pos) {}
};

// ============================================================
// 2. ExprLexer - tokenize expression string
// ============================================================
class ExprLexer {
public:
    explicit ExprLexer(const std::string& source);

    std::vector<ExprToken> tokenize();

private:
    void skip_whitespace();
    ExprToken scan_number();
    ExprToken scan_identifier();
    ExprToken scan_string();
    ExprToken scan_operator();

    char peek() const;
    char advance();
    bool at_end() const;

    std::string source_;
    i32         pos_  = 0;
    i32         len_  = 0;
};

// ============================================================
// 3. ExprNode - AST nodes
// ============================================================
using ExprValue = std::variant<f64, std::string>;

enum class ExprNodeKind : i32 {
    Number,
    String,
    Identifier,
    BinaryOp,
    UnaryOp,
    FunctionCall,
    MemberAccess,
    Ternary,
    ArrayAccess
};

struct ExprNode {
    ExprNodeKind kind;
    virtual ~ExprNode() = default;

protected:
    explicit ExprNode(ExprNodeKind k) : kind(k) {}
};

using ExprNodePtr = std::shared_ptr<ExprNode>;

struct NumberNode : ExprNode {
    f64 value;
    explicit NumberNode(f64 v) : ExprNode(ExprNodeKind::Number), value(v) {}
};

struct StringNode : ExprNode {
    std::string value;
    explicit StringNode(std::string v) : ExprNode(ExprNodeKind::String), value(std::move(v)) {}
};

struct IdentifierNode : ExprNode {
    std::string name;
    explicit IdentifierNode(std::string n) : ExprNode(ExprNodeKind::Identifier), name(std::move(n)) {}
};

// Binary operators: + - * / % **
enum class BinaryOp : i32 {
    Add, Sub, Mul, Div, Mod, Pow,
    Eq, Neq, Lt, Gt, Lte, Gte,
    And, Or
};

struct BinaryOpNode : ExprNode {
    BinaryOp    op;
    ExprNodePtr left;
    ExprNodePtr right;
    BinaryOpNode(BinaryOp o, ExprNodePtr l, ExprNodePtr r)
        : ExprNode(ExprNodeKind::BinaryOp), op(o), left(std::move(l)), right(std::move(r)) {}
};

// Unary operators: - !
enum class UnaryOp : i32 { Negate, Not };

struct UnaryOpNode : ExprNode {
    UnaryOp     op;
    ExprNodePtr operand;
    UnaryOpNode(UnaryOp o, ExprNodePtr e)
        : ExprNode(ExprNodeKind::UnaryOp), op(o), operand(std::move(e)) {}
};

struct FunctionCallNode : ExprNode {
    std::string              name;
    std::vector<ExprNodePtr> args;
    FunctionCallNode(std::string n, std::vector<ExprNodePtr> a)
        : ExprNode(ExprNodeKind::FunctionCall), name(std::move(n)), args(std::move(a)) {}
};

struct MemberAccessNode : ExprNode {
    ExprNodePtr object;
    std::string member;
    MemberAccessNode(ExprNodePtr obj, std::string m)
        : ExprNode(ExprNodeKind::MemberAccess), object(std::move(obj)), member(std::move(m)) {}
};

struct TernaryNode : ExprNode {
    ExprNodePtr condition;
    ExprNodePtr true_branch;
    ExprNodePtr false_branch;
    TernaryNode(ExprNodePtr c, ExprNodePtr t, ExprNodePtr f)
        : ExprNode(ExprNodeKind::Ternary),
          condition(std::move(c)), true_branch(std::move(t)), false_branch(std::move(f)) {}
};

struct ArrayAccessNode : ExprNode {
    ExprNodePtr object;
    ExprNodePtr index;
    ArrayAccessNode(ExprNodePtr obj, ExprNodePtr idx)
        : ExprNode(ExprNodeKind::ArrayAccess), object(std::move(obj)), index(std::move(idx)) {}
};

// ============================================================
// 4. ExprParser - recursive descent with precedence climbing
// ============================================================
class ExprParser {
public:
    explicit ExprParser(const std::vector<ExprToken>& tokens);

    ExprNodePtr parse();

private:
    ExprNodePtr parse_expression(i32 min_precedence = 0);
    ExprNodePtr parse_ternary();
    ExprNodePtr parse_unary();
    ExprNodePtr parse_primary();
    ExprNodePtr parse_function_call(const std::string& name);
    ExprNodePtr parse_postfix(ExprNodePtr node);

    i32  get_precedence(const std::string& op) const;
    bool is_right_assoc(const std::string& op) const;
    BinaryOp to_binary_op(const std::string& op) const;

    const ExprToken& current() const;
    const ExprToken& advance();
    bool             match(TokenType type);
    bool             match(TokenType type, const std::string& value);
    void             expect(TokenType type, const std::string& msg = "");

    std::vector<ExprToken> tokens_;
    i32                    pos_ = 0;
};

// ============================================================
// 5. ExprContext - evaluation context
// ============================================================
class ExprContext {
public:
    ExprContext() = default;

    // Variable access
    void      set_variable(const std::string& name, ExprValue value);
    ExprValue get_variable(const std::string& name) const;
    bool      has_variable(const std::string& name) const;

    // Time context
    f64 time           = 0.0;   // current time in seconds
    i32 frame          = 0;     // current frame number
    f64 fps            = 24.0;  // frames per second

    // Property context
    f64 this_property  = 0.0;   // current property value

    // Cross-reference callback
    using PropertyRefFn = std::function<ExprValue(const std::string& node_name,
                                                   const std::string& property_name)>;
    PropertyRefFn property_ref;

private:
    std::unordered_map<std::string, ExprValue> variables_;
};

// ============================================================
// 6. ExprBuiltins - built-in function registry
// ============================================================
enum class LoopType : i32 {
    Cycle,
    PingPong,
    Offset,
    Continue
};

class ExprBuiltins {
public:
    using BuiltinFn = std::function<ExprValue(const std::vector<ExprValue>&, ExprContext&)>;

    ExprBuiltins();

    void register_function(const std::string& name, BuiltinFn fn);
    bool has_function(const std::string& name) const;
    ExprValue call(const std::string& name, const std::vector<ExprValue>& args, ExprContext& ctx) const;

private:
    void register_math_functions();
    void register_random_functions();
    void register_noise_functions();
    void register_wiggle_functions();
    void register_time_functions();
    void register_loop_functions();
    void register_interpolation_functions();
    void register_vector_functions();
    void register_color_functions();
    void register_string_functions();

    std::unordered_map<std::string, BuiltinFn> functions_;

    // Perlin noise internals
    static f64 perlin_noise_1d(f64 x);
    static f64 perlin_noise_2d(f64 x, f64 y);
    static f64 fbm_1d(f64 t, i32 octaves, f64 lacunarity = 2.0, f64 gain = 0.5);
    static f64 turbulence_1d(f64 t, i32 octaves, f64 lacunarity = 2.0, f64 gain = 0.5);

    static const i32 PERM_TABLE_SIZE = 256;
    static const i32 perm_table_[512];
    static f64 fade(f64 t);
    static f64 grad_1d(i32 hash, f64 x);
    static f64 grad_2d(i32 hash, f64 x, f64 y);
};

// ============================================================
// 7. ExprEvaluator - evaluate AST with context
// ============================================================
class ExprEvaluator {
public:
    explicit ExprEvaluator(ExprBuiltins& builtins);

    ExprValue evaluate(const ExprNodePtr& ast, ExprContext& ctx);

private:
    ExprValue eval_number(const NumberNode* node);
    ExprValue eval_string(const StringNode* node);
    ExprValue eval_identifier(const IdentifierNode* node, ExprContext& ctx);
    ExprValue eval_binary(const BinaryOpNode* node, ExprContext& ctx);
    ExprValue eval_unary(const UnaryOpNode* node, ExprContext& ctx);
    ExprValue eval_function_call(const FunctionCallNode* node, ExprContext& ctx);
    ExprValue eval_member_access(const MemberAccessNode* node, ExprContext& ctx);
    ExprValue eval_ternary(const TernaryNode* node, ExprContext& ctx);
    ExprValue eval_array_access(const ArrayAccessNode* node, ExprContext& ctx);

    f64 to_number(const ExprValue& v) const;
    std::string to_string_val(const ExprValue& v) const;
    bool is_truthy(const ExprValue& v) const;

    ExprBuiltins& builtins_;
};

// ============================================================
// 8. Expression - compiled expression
// ============================================================
class Expression {
public:
    Expression() = default;
    explicit Expression(const std::string& source);

    bool compile(const std::string& source);
    ExprValue evaluate(ExprContext& ctx);

    bool               is_valid() const       { return is_valid_; }
    const std::string& error_message() const  { return error_msg_; }
    const std::string& source() const         { return source_; }

    // Dependency tracking: list of referenced properties (node.property)
    std::vector<std::pair<std::string, std::string>> depends_on() const;

private:
    void extract_dependencies(const ExprNodePtr& node,
                              std::vector<std::pair<std::string, std::string>>& deps) const;

    std::string source_;
    ExprNodePtr ast_;
    bool        is_valid_  = false;
    std::string error_msg_;

    static ExprBuiltins shared_builtins_;
};

// ============================================================
// 9. ExpressionLink - link expression to a property
// ============================================================
struct ExpressionLink {
    std::string target_node_id;
    std::string target_property;
    Expression  expression;
    bool        enabled = true;

    ExprValue evaluate_at(f64 time, ExprContext& ctx);
};

// ============================================================
// 10. ExpressionManager - manage all expressions
// ============================================================
class ExpressionManager {
public:
    ExpressionManager() = default;

    // Link management
    void add_link(ExpressionLink link);
    void remove_link(const std::string& node_id, const std::string& property);
    ExpressionLink* find_link(const std::string& node_id, const std::string& property);

    // Evaluate all active expressions at a given time
    void evaluate_all(f64 time, ExprContext& ctx);

    // Dependency graph
    struct DepEdge {
        std::string from_node;
        std::string from_property;
        std::string to_node;
        std::string to_property;
    };

    std::vector<DepEdge> build_dependency_graph() const;
    bool detect_cycles() const;

    const std::vector<ExpressionLink>& links() const { return links_; }

private:
    bool dfs_cycle_check(const std::string& key,
                         std::unordered_map<std::string, i32>& state,
                         const std::unordered_map<std::string, std::vector<std::string>>& adj) const;

    std::vector<ExpressionLink> links_;
};

} // namespace hola
