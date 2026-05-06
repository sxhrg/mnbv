#ifndef HALA_MODEL_PARSER_H
#define HALA_MODEL_PARSER_H

#include "../modeling.h"
#include <string>
#include <vector>
#include <memory>

namespace hala {
namespace modeling {

// Token types for lexical analysis
enum class TokenType {
    KEYWORD,
    IDENTIFIER,
    NUMBER,
    STRING,
    OPERATOR,
    DELIMITER,
    END_OF_FILE
};

// Token structure
struct Token {
    TokenType type;
    std::string value;
    int line;
    int column;
};

// Lexer for model description language
class Lexer {
private:
    std::string source_;
    size_t position_;
    int line_;
    int column_;

public:
    Lexer(const std::string& source);

    Token nextToken();
    Token peekToken();
    bool hasMoreTokens() const;

private:
    char currentChar();
    char peekChar();
    void advance();
    void skipWhitespace();
    void skipComment();

    Token readIdentifier();
    Token readNumber();
    Token readString();
    Token readOperator();
};

// Abstract Syntax Tree nodes
class ASTNode {
public:
    virtual ~ASTNode() = default;
    virtual std::string toString() const = 0;
};

class ModelNode : public ASTNode {
public:
    std::string name;
    std::vector<std::shared_ptr<ASTNode>> components;
    std::vector<std::shared_ptr<ASTNode>> equations;
    std::vector<std::shared_ptr<ASTNode>> connections;

    std::string toString() const override;
};

class ComponentNode : public ASTNode {
public:
    std::string type;
    std::string name;
    std::map<std::string, std::string> parameters;

    std::string toString() const override;
};

class EquationNode : public ASTNode {
public:
    std::string lhs;
    std::string rhs;

    std::string toString() const override;
};

class ConnectionNode : public ASTNode {
public:
    std::string from_component;
    std::string from_port;
    std::string to_component;
    std::string to_port;

    std::string toString() const override;
};

// Parser for model description language
class ModelParser {
private:
    Lexer lexer_;
    Token current_token_;

public:
    ModelParser(const std::string& source);

    std::shared_ptr<ModelNode> parse();

private:
    void advance();
    void expect(TokenType type);
    void expect(const std::string& value);

    std::shared_ptr<ModelNode> parseModel();
    std::shared_ptr<ComponentNode> parseComponent();
    std::shared_ptr<EquationNode> parseEquation();
    std::shared_ptr<ConnectionNode> parseConnection();

    std::string parseExpression();
};

// Model compiler - converts AST to executable model
class ModelCompiler {
public:
    ModelCompiler();

    std::shared_ptr<Model> compile(std::shared_ptr<ModelNode> ast);

private:
    std::shared_ptr<Component> createComponent(std::shared_ptr<ComponentNode> node);
    void processEquations(std::shared_ptr<Model> model,
                         const std::vector<std::shared_ptr<ASTNode>>& equations);
    void processConnections(std::shared_ptr<Model> model,
                           const std::vector<std::shared_ptr<ASTNode>>& connections);
};

// Model validator
class ModelValidator {
public:
    struct ValidationResult {
        bool valid;
        std::vector<std::string> errors;
        std::vector<std::string> warnings;
    };

    ValidationResult validate(std::shared_ptr<Model> model);

private:
    void checkCausalityConsistency(std::shared_ptr<Model> model, ValidationResult& result);
    void checkAlgebraicLoops(std::shared_ptr<Model> model, ValidationResult& result);
    void checkInitialization(std::shared_ptr<Model> model, ValidationResult& result);
};

// Model loader - loads models from files
class ModelLoader {
public:
    static std::shared_ptr<Model> loadFromFile(const std::string& filename);
    static std::shared_ptr<Model> loadFromString(const std::string& source);
    static void saveToFile(std::shared_ptr<Model> model, const std::string& filename);
};

} // namespace modeling
} // namespace hala

#endif // HALA_MODEL_PARSER_H
