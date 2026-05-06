#include "model_parser.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <cctype>

namespace hala {
namespace modeling {

// Lexer implementation
Lexer::Lexer(const std::string& source)
    : source_(source), position_(0), line_(1), column_(1) {}

char Lexer::currentChar() {
    if (position_ >= source_.length()) {
        return '\0';
    }
    return source_[position_];
}

char Lexer::peekChar() {
    if (position_ + 1 >= source_.length()) {
        return '\0';
    }
    return source_[position_ + 1];
}

void Lexer::advance() {
    if (position_ < source_.length()) {
        if (source_[position_] == '\n') {
            line_++;
            column_ = 1;
        } else {
            column_++;
        }
        position_++;
    }
}

void Lexer::skipWhitespace() {
    while (std::isspace(currentChar())) {
        advance();
    }
}

void Lexer::skipComment() {
    if (currentChar() == '/' && peekChar() == '/') {
        while (currentChar() != '\n' && currentChar() != '\0') {
            advance();
        }
    } else if (currentChar() == '/' && peekChar() == '*') {
        advance(); advance();
        while (!(currentChar() == '*' && peekChar() == '/') && currentChar() != '\0') {
            advance();
        }
        if (currentChar() != '\0') {
            advance(); advance();
        }
    }
}

Token Lexer::readIdentifier() {
    Token token;
    token.type = TokenType::IDENTIFIER;
    token.line = line_;
    token.column = column_;

    std::string value;
    while (std::isalnum(currentChar()) || currentChar() == '_') {
        value += currentChar();
        advance();
    }

    // Check for keywords
    if (value == "model" || value == "component" || value == "equation" ||
        value == "connect" || value == "parameter" || value == "input" ||
        value == "output" || value == "state" || value == "end") {
        token.type = TokenType::KEYWORD;
    }

    token.value = value;
    return token;
}

Token Lexer::readNumber() {
    Token token;
    token.type = TokenType::NUMBER;
    token.line = line_;
    token.column = column_;

    std::string value;
    while (std::isdigit(currentChar()) || currentChar() == '.') {
        value += currentChar();
        advance();
    }

    // Handle scientific notation
    if (currentChar() == 'e' || currentChar() == 'E') {
        value += currentChar();
        advance();
        if (currentChar() == '+' || currentChar() == '-') {
            value += currentChar();
            advance();
        }
        while (std::isdigit(currentChar())) {
            value += currentChar();
            advance();
        }
    }

    token.value = value;
    return token;
}

Token Lexer::readString() {
    Token token;
    token.type = TokenType::STRING;
    token.line = line_;
    token.column = column_;

    advance(); // Skip opening quote

    std::string value;
    while (currentChar() != '"' && currentChar() != '\0') {
        if (currentChar() == '\\') {
            advance();
            switch (currentChar()) {
                case 'n': value += '\n'; break;
                case 't': value += '\t'; break;
                case '\\': value += '\\'; break;
                case '"': value += '"'; break;
                default: value += currentChar();
            }
        } else {
            value += currentChar();
        }
        advance();
    }

    if (currentChar() == '"') {
        advance(); // Skip closing quote
    }

    token.value = value;
    return token;
}

Token Lexer::readOperator() {
    Token token;
    token.type = TokenType::OPERATOR;
    token.line = line_;
    token.column = column_;

    std::string value;
    value += currentChar();
    advance();

    // Check for two-character operators
    if ((value[0] == '=' && currentChar() == '=') ||
        (value[0] == '!' && currentChar() == '=') ||
        (value[0] == '<' && currentChar() == '=') ||
        (value[0] == '>' && currentChar() == '=')) {
        value += currentChar();
        advance();
    }

    token.value = value;
    return token;
}

Token Lexer::nextToken() {
    skipWhitespace();
    skipComment();
    skipWhitespace();

    Token token;
    token.line = line_;
    token.column = column_;

    if (currentChar() == '\0') {
        token.type = TokenType::END_OF_FILE;
        token.value = "";
        return token;
    }

    if (std::isalpha(currentChar()) || currentChar() == '_') {
        return readIdentifier();
    }

    if (std::isdigit(currentChar())) {
        return readNumber();
    }

    if (currentChar() == '"') {
        return readString();
    }

    if (currentChar() == '(' || currentChar() == ')' ||
        currentChar() == '{' || currentChar() == '}' ||
        currentChar() == '[' || currentChar() == ']' ||
        currentChar() == ';' || currentChar() == ',' ||
        currentChar() == '.') {
        token.type = TokenType::DELIMITER;
        token.value = currentChar();
        advance();
        return token;
    }

    return readOperator();
}

Token Lexer::peekToken() {
    size_t saved_pos = position_;
    int saved_line = line_;
    int saved_col = column_;

    Token token = nextToken();

    position_ = saved_pos;
    line_ = saved_line;
    column_ = saved_col;

    return token;
}

bool Lexer::hasMoreTokens() const {
    return position_ < source_.length();
}

// AST Node implementations
std::string ModelNode::toString() const {
    return "Model: " + name;
}

std::string ComponentNode::toString() const {
    return "Component: " + type + " " + name;
}

std::string EquationNode::toString() const {
    return "Equation: " + lhs + " = " + rhs;
}

std::string ConnectionNode::toString() const {
    return "Connection: " + from_component + "." + from_port +
           " -> " + to_component + "." + to_port;
}

// Parser implementation
ModelParser::ModelParser(const std::string& source)
    : lexer_(source) {
    advance();
}

void ModelParser::advance() {
    current_token_ = lexer_.nextToken();
}

void ModelParser::expect(TokenType type) {
    if (current_token_.type != type) {
        throw std::runtime_error("Unexpected token at line " +
                               std::to_string(current_token_.line));
    }
    advance();
}

void ModelParser::expect(const std::string& value) {
    if (current_token_.value != value) {
        throw std::runtime_error("Expected '" + value + "' at line " +
                               std::to_string(current_token_.line));
    }
    advance();
}

std::shared_ptr<ModelNode> ModelParser::parse() {
    return parseModel();
}

std::shared_ptr<ModelNode> ModelParser::parseModel() {
    auto model = std::make_shared<ModelNode>();

    expect("model");
    model->name = current_token_.value;
    expect(TokenType::IDENTIFIER);

    while (current_token_.value != "end" && current_token_.type != TokenType::END_OF_FILE) {
        if (current_token_.value == "component") {
            model->components.push_back(parseComponent());
        } else if (current_token_.value == "equation") {
            model->equations.push_back(parseEquation());
        } else if (current_token_.value == "connect") {
            model->connections.push_back(parseConnection());
        } else {
            advance();
        }
    }

    expect("end");
    return model;
}

std::shared_ptr<ComponentNode> ModelParser::parseComponent() {
    auto comp = std::make_shared<ComponentNode>();

    expect("component");
    comp->type = current_token_.value;
    expect(TokenType::IDENTIFIER);
    comp->name = current_token_.value;
    expect(TokenType::IDENTIFIER);

    if (current_token_.value == "(") {
        advance();
        // Parse parameters
        while (current_token_.value != ")") {
            std::string param_name = current_token_.value;
            expect(TokenType::IDENTIFIER);
            expect("=");
            std::string param_value = current_token_.value;
            advance();

            comp->parameters[param_name] = param_value;

            if (current_token_.value == ",") {
                advance();
            }
        }
        expect(")");
    }

    expect(";");
    return comp;
}

std::shared_ptr<EquationNode> ModelParser::parseEquation() {
    auto eq = std::make_shared<EquationNode>();

    expect("equation");
    eq->lhs = current_token_.value;
    expect(TokenType::IDENTIFIER);
    expect("=");
    eq->rhs = parseExpression();
    expect(";");

    return eq;
}

std::shared_ptr<ConnectionNode> ModelParser::parseConnection() {
    auto conn = std::make_shared<ConnectionNode>();

    expect("connect");
    conn->from_component = current_token_.value;
    expect(TokenType::IDENTIFIER);
    expect(".");
    conn->from_port = current_token_.value;
    expect(TokenType::IDENTIFIER);
    expect(",");
    conn->to_component = current_token_.value;
    expect(TokenType::IDENTIFIER);
    expect(".");
    conn->to_port = current_token_.value;
    expect(TokenType::IDENTIFIER);
    expect(";");

    return conn;
}

std::string ModelParser::parseExpression() {
    std::string expr;
    while (current_token_.value != ";" && current_token_.type != TokenType::END_OF_FILE) {
        expr += current_token_.value + " ";
        advance();
    }
    return expr;
}

// ModelCompiler implementation
ModelCompiler::ModelCompiler() {}

std::shared_ptr<Model> ModelCompiler::compile(std::shared_ptr<ModelNode> ast) {
    auto model = std::make_shared<Model>(ast->name);

    // Create components
    for (auto& comp_node : ast->components) {
        auto comp = createComponent(std::dynamic_pointer_cast<ComponentNode>(comp_node));
        if (comp) {
            model->addComponent(comp);
        }
    }

    // Process equations
    processEquations(model, ast->equations);

    // Process connections
    processConnections(model, ast->connections);

    return model;
}

std::shared_ptr<Component> ModelCompiler::createComponent(std::shared_ptr<ComponentNode> node) {
    // This would create specific component types based on the type string
    // For now, return nullptr as placeholder
    return nullptr;
}

void ModelCompiler::processEquations(std::shared_ptr<Model> model,
                                    const std::vector<std::shared_ptr<ASTNode>>& equations) {
    // Process equations and add to model
}

void ModelCompiler::processConnections(std::shared_ptr<Model> model,
                                      const std::vector<std::shared_ptr<ASTNode>>& connections) {
    for (auto& conn_node : connections) {
        auto conn = std::dynamic_pointer_cast<ConnectionNode>(conn_node);
        if (conn) {
            model->addConnection(Connection(conn->from_component, conn->from_port,
                                          conn->to_component, conn->to_port));
        }
    }
}

// ModelValidator implementation
ModelValidator::ValidationResult ModelValidator::validate(std::shared_ptr<Model> model) {
    ValidationResult result;
    result.valid = true;

    checkCausalityConsistency(model, result);
    checkAlgebraicLoops(model, result);
    checkInitialization(model, result);

    result.valid = result.errors.empty();
    return result;
}

void ModelValidator::checkCausalityConsistency(std::shared_ptr<Model> model,
                                               ValidationResult& result) {
    // Check that all connections have consistent causality
}

void ModelValidator::checkAlgebraicLoops(std::shared_ptr<Model> model,
                                        ValidationResult& result) {
    // Detect algebraic loops in the model
}

void ModelValidator::checkInitialization(std::shared_ptr<Model> model,
                                        ValidationResult& result) {
    // Check that all variables can be initialized
}

// ModelLoader implementation
std::shared_ptr<Model> ModelLoader::loadFromFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file: " + filename);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return loadFromString(buffer.str());
}

std::shared_ptr<Model> ModelLoader::loadFromString(const std::string& source) {
    ModelParser parser(source);
    auto ast = parser.parse();

    ModelCompiler compiler;
    return compiler.compile(ast);
}

void ModelLoader::saveToFile(std::shared_ptr<Model> model, const std::string& filename) {
    // Save model to file (would need serialization)
}

} // namespace modeling
} // namespace hala
