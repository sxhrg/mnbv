// hola/automation/script_engine.h - Lightweight embedded scripting engine
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>
#include <variant>
#include <memory>
#include <functional>
#include <unordered_map>

namespace hola::automation {

using namespace hola;

// ============================================================================
// Script Value
// ============================================================================

struct ScriptArray; // forward

using Value = std::variant<std::monostate, bool, f64, std::string, std::shared_ptr<ScriptArray>>;

struct ScriptArray {
    std::vector<Value> elements;
};

// Value helpers
bool value_is_nil(const Value& v);
bool value_is_bool(const Value& v);
bool value_is_number(const Value& v);
bool value_is_string(const Value& v);
bool value_is_array(const Value& v);

bool value_to_bool(const Value& v);
f64 value_to_number(const Value& v);
std::string value_to_string(const Value& v);
std::shared_ptr<ScriptArray> value_to_array(const Value& v);

// Truthiness: nil and false are falsy, everything else truthy
bool value_truthy(const Value& v);
std::string value_repr(const Value& v);

// ============================================================================
// Lexer / Tokens
// ============================================================================

enum class TokenType {
    // Literals
    Number, String, True, False, Nil,
    // Identifiers & keywords
    Identifier, Var, If, Else, While, For, Fn, Return, And, Or, Not,
    // Operators
    Plus, Minus, Star, Slash, Percent,
    Eq, EqEq, BangEq, Lt, LtEq, Gt, GtEq,
    // Delimiters
    LParen, RParen, LBracket, RBracket, LBrace, RBrace,
    Comma, Semicolon, Dot,
    // Special
    Eof, Error
};

struct Token {
    TokenType type = TokenType::Eof;
    std::string_view text;
    f64 number_value = 0.0;
    std::string string_value; // for string literals (unescaped)
    i32 line = 1;
    i32 col = 1;
};

class Lexer {
public:
    explicit Lexer(std::string_view source);

    Token next_token();
    Token peek_token();
    bool at_end() const;

private:
    void skip_whitespace_and_comments();
    Token make_token(TokenType type, i32 len = 1);
    Token read_number();
    Token read_string(char quote);
    Token read_identifier();
    Token error_token(std::string msg);

    std::string_view source_;
    size_t pos_ = 0;
    i32 line_ = 1;
    i32 col_ = 1;
    bool has_peeked_ = false;
    Token peeked_;
};

// ============================================================================
// AST Nodes
// ============================================================================

enum class NodeKind {
    NumberLiteral, StringLiteral, BoolLiteral, NilLiteral,
    ArrayLiteral, Identifier,
    BinaryOp, UnaryOp, Assignment,
    FunctionCall, ArrayAccess,
    Block, VarDecl, IfStmt, WhileStmt, ReturnStmt,
    FunctionDef
};

struct AstNode {
    NodeKind kind;
    virtual ~AstNode() = default;
protected:
    explicit AstNode(NodeKind k) : kind(k) {}
};
using AstPtr = std::unique_ptr<AstNode>;

struct NumberLiteralNode : AstNode {
    f64 value;
    explicit NumberLiteralNode(f64 v) : AstNode(NodeKind::NumberLiteral), value(v) {}
};

struct StringLiteralNode : AstNode {
    std::string value;
    explicit StringLiteralNode(std::string v) : AstNode(NodeKind::StringLiteral), value(std::move(v)) {}
};

struct BoolLiteralNode : AstNode {
    bool value;
    explicit BoolLiteralNode(bool v) : AstNode(NodeKind::BoolLiteral), value(v) {}
};

struct NilLiteralNode : AstNode {
    NilLiteralNode() : AstNode(NodeKind::NilLiteral) {}
};

struct ArrayLiteralNode : AstNode {
    std::vector<AstPtr> elements;
    ArrayLiteralNode() : AstNode(NodeKind::ArrayLiteral) {}
};

struct IdentifierNode : AstNode {
    std::string name;
    explicit IdentifierNode(std::string n) : AstNode(NodeKind::Identifier), name(std::move(n)) {}
};

struct BinaryOpNode : AstNode {
    TokenType op;
    AstPtr left, right;
    BinaryOpNode(TokenType o, AstPtr l, AstPtr r)
        : AstNode(NodeKind::BinaryOp), op(o), left(std::move(l)), right(std::move(r)) {}
};

struct UnaryOpNode : AstNode {
    TokenType op;
    AstPtr operand;
    UnaryOpNode(TokenType o, AstPtr e) : AstNode(NodeKind::UnaryOp), op(o), operand(std::move(e)) {}
};

struct AssignmentNode : AstNode {
    std::string name;
    AstPtr value;
    AssignmentNode(std::string n, AstPtr v)
        : AstNode(NodeKind::Assignment), name(std::move(n)), value(std::move(v)) {}
};

struct FunctionCallNode : AstNode {
    std::string name;
    std::vector<AstPtr> args;
    FunctionCallNode(std::string n) : AstNode(NodeKind::FunctionCall), name(std::move(n)) {}
};

struct ArrayAccessNode : AstNode {
    AstPtr object;
    AstPtr index;
    ArrayAccessNode(AstPtr obj, AstPtr idx)
        : AstNode(NodeKind::ArrayAccess), object(std::move(obj)), index(std::move(idx)) {}
};

struct BlockNode : AstNode {
    std::vector<AstPtr> statements;
    BlockNode() : AstNode(NodeKind::Block) {}
};

struct VarDeclNode : AstNode {
    std::string name;
    AstPtr initializer; // may be null
    VarDeclNode(std::string n, AstPtr init)
        : AstNode(NodeKind::VarDecl), name(std::move(n)), initializer(std::move(init)) {}
};

struct IfStmtNode : AstNode {
    AstPtr condition;
    AstPtr then_branch;
    AstPtr else_branch; // may be null
    IfStmtNode(AstPtr cond, AstPtr then_b, AstPtr else_b)
        : AstNode(NodeKind::IfStmt), condition(std::move(cond)),
          then_branch(std::move(then_b)), else_branch(std::move(else_b)) {}
};

struct WhileStmtNode : AstNode {
    AstPtr condition;
    AstPtr body;
    WhileStmtNode(AstPtr cond, AstPtr b)
        : AstNode(NodeKind::WhileStmt), condition(std::move(cond)), body(std::move(b)) {}
};

struct ReturnStmtNode : AstNode {
    AstPtr value; // may be null
    explicit ReturnStmtNode(AstPtr v) : AstNode(NodeKind::ReturnStmt), value(std::move(v)) {}
};

struct FunctionDefNode : AstNode {
    std::string name;
    std::vector<std::string> params;
    AstPtr body;
    FunctionDefNode(std::string n, std::vector<std::string> p, AstPtr b)
        : AstNode(NodeKind::FunctionDef), name(std::move(n)),
          params(std::move(p)), body(std::move(b)) {}
};

// ============================================================================
// Parser
// ============================================================================

class Parser {
public:
    explicit Parser(std::string_view source);

    Result<std::vector<AstPtr>> parse_program();
    Result<AstPtr> parse_expression();

private:
    Result<AstPtr> parse_statement();
    Result<AstPtr> parse_var_decl();
    Result<AstPtr> parse_if_stmt();
    Result<AstPtr> parse_while_stmt();
    Result<AstPtr> parse_fn_def();
    Result<AstPtr> parse_return_stmt();
    Result<AstPtr> parse_block();
    Result<AstPtr> parse_expr_stmt();

    Result<AstPtr> parse_assignment();
    Result<AstPtr> parse_or();
    Result<AstPtr> parse_and();
    Result<AstPtr> parse_equality();
    Result<AstPtr> parse_comparison();
    Result<AstPtr> parse_addition();
    Result<AstPtr> parse_multiplication();
    Result<AstPtr> parse_unary();
    Result<AstPtr> parse_postfix();
    Result<AstPtr> parse_primary();

    Token advance();
    Token peek();
    bool check(TokenType type);
    bool match(TokenType type);
    Result<Token> expect(TokenType type, std::string_view msg);

    Status error(std::string msg);

    Lexer lexer_;
};

// ============================================================================
// Environment (variable scope)
// ============================================================================

class Environment {
public:
    explicit Environment(std::shared_ptr<Environment> parent = nullptr);

    void define(const std::string& name, Value val);
    Result<Value> get(const std::string& name) const;
    Result<void> set(const std::string& name, Value val);

    std::shared_ptr<Environment> parent() const { return parent_; }

private:
    std::shared_ptr<Environment> parent_;
    std::unordered_map<std::string, Value> vars_;
};

// ============================================================================
// Interpreter
// ============================================================================

// Exception-like signal for return statements
struct ReturnSignal {
    Value value;
};

using NativeFunction = std::function<Result<Value>(const std::vector<Value>&)>;

struct ScriptFunctionDef {
    std::vector<std::string> params;
    AstNode* body; // non-owning, AST owns the node
    std::shared_ptr<Environment> closure;
};

class Interpreter {
public:
    Interpreter();

    Result<Value> evaluate(AstNode* node);
    Result<void> execute(AstNode* node);
    Result<void> execute_block(const std::vector<AstPtr>& stmts,
                               std::shared_ptr<Environment> env);

    void set_environment(std::shared_ptr<Environment> env) { env_ = env; }
    std::shared_ptr<Environment> environment() const { return env_; }

    void register_native(const std::string& name, NativeFunction fn);

private:
    Result<Value> eval_binary(BinaryOpNode* node);
    Result<Value> eval_unary(UnaryOpNode* node);
    Result<Value> eval_call(FunctionCallNode* node);
    Result<Value> eval_array_access(ArrayAccessNode* node);

    std::shared_ptr<Environment> env_;
    std::unordered_map<std::string, NativeFunction> natives_;
    std::unordered_map<std::string, ScriptFunctionDef> script_functions_;
};

// ============================================================================
// ScriptEngine - top-level API
// ============================================================================

class ScriptEngine {
public:
    ScriptEngine();

    // Execute a script string, return last expression value
    Result<Value> execute(std::string_view source);

    // Register a native function callable from scripts
    void register_function(const std::string& name, NativeFunction fn);

    // Variable access
    void set_variable(const std::string& name, Value val);
    Result<Value> get_variable(const std::string& name) const;

    // Output capture (from print())
    const std::vector<std::string>& output() const { return output_; }
    void clear_output() { output_.clear(); }

private:
    void register_builtins();

    std::shared_ptr<Environment> global_env_;
    Interpreter interpreter_;
    std::vector<std::string> output_;
    // Keep AST alive for script functions
    std::vector<std::vector<AstPtr>> ast_storage_;
};

} // namespace hola::automation
