#include "../config/config.hpp"
#include <iostream>
#include <cassert>

using namespace hala::config;

void test_basic_operations() {
    std::cout << "Testing basic operations...\n";

    auto& config = ConfigManager::instance();

    // Register parameters
    ParamMetadata param1;
    param1.name = "test_int";
    param1.type = ParamType::INT;
    param1.default_value = static_cast<int64_t>(42);
    param1.description = "Test integer parameter";
    config.register_param(param1);

    ParamMetadata param2;
    param2.name = "test_bool";
    param2.type = ParamType::BOOL;
    param2.default_value = true;
    param2.description = "Test boolean parameter";
    config.register_param(param2);

    ParamMetadata param3;
    param3.name = "test_string";
    param3.type = ParamType::STRING;
    param3.default_value = std::string("hello");
    param3.description = "Test string parameter";
    config.register_param(param3);

    // Test get
    assert(config.get<int64_t>("test_int") == 42);
    assert(config.get<bool>("test_bool") == true);
    assert(config.get<std::string>("test_string") == "hello");

    // Test set
    config.set("test_int", static_cast<int64_t>(100));
    assert(config.get<int64_t>("test_int") == 100);

    config.set("test_bool", false);
    assert(config.get<bool>("test_bool") == false);

    config.set("test_string", std::string("world"));
    assert(config.get<std::string>("test_string") == "world");

    std::cout << "Basic operations test passed!\n\n";
}

void test_constraints() {
    std::cout << "Testing constraints...\n";

    auto& config = ConfigManager::instance();

    // Register parameter with constraints
    ParamMetadata param;
    param.name = "constrained_int";
    param.type = ParamType::INT;
    param.default_value = static_cast<int64_t>(50);
    param.description = "Integer with constraints";
    param.constraints.min_int = 0;
    param.constraints.max_int = 100;
    config.register_param(param);

    // Valid value
    config.set("constrained_int", static_cast<int64_t>(75));
    assert(config.get<int64_t>("constrained_int") == 75);

    // Test validation
    assert(config.validate("constrained_int", static_cast<int64_t>(50)));
    assert(!config.validate("constrained_int", static_cast<int64_t>(150)));

    std::cout << "Constraints test passed!\n\n";
}

void test_hierarchy() {
    std::cout << "Testing configuration hierarchy...\n";

    auto& config = ConfigManager::instance();

    ParamMetadata param;
    param.name = "hierarchy_test";
    param.type = ParamType::INT;
    param.default_value = static_cast<int64_t>(1);
    param.description = "Test hierarchy";
    config.register_param(param);

    // Default value (GLOBAL level)
    assert(config.get<int64_t>("hierarchy_test") == 1);

    // Set at USER level
    config.set("hierarchy_test", static_cast<int64_t>(2), ConfigLevel::USER);
    assert(config.get<int64_t>("hierarchy_test") == 2);

    // Set at PROJECT level (higher priority)
    config.set("hierarchy_test", static_cast<int64_t>(3), ConfigLevel::PROJECT);
    assert(config.get<int64_t>("hierarchy_test") == 3);

    // Set at RUNTIME level (highest priority)
    config.set("hierarchy_test", static_cast<int64_t>(4), ConfigLevel::RUNTIME);
    assert(config.get<int64_t>("hierarchy_test") == 4);

    // Clear RUNTIME level
    config.clear_level(ConfigLevel::RUNTIME);
    assert(config.get<int64_t>("hierarchy_test") == 3);

    std::cout << "Hierarchy test passed!\n\n";
}

void test_builder() {
    std::cout << "Testing ConfigBuilder...\n";

    ConfigBuilder()
        .add_param("builder_int", ParamType::INT, static_cast<int64_t>(10), "Built integer")
        .set_category("Test")
        .set_min_int(0)
        .set_max_int(100)
        .add_param("builder_string", ParamType::STRING, std::string("test"), "Built string")
        .set_category("Test")
        .build();

    auto& config = ConfigManager::instance();
    assert(config.get<int64_t>("builder_int") == 10);
    assert(config.get<std::string>("builder_string") == "test");

    std::cout << "ConfigBuilder test passed!\n\n";
}

void test_json_parser() {
    std::cout << "Testing JSON parser...\n";

    JsonParser parser;

    // Test parsing
    std::string json = R"({
        "int_val": 42,
        "float_val": 3.14,
        "bool_val": true,
        "string_val": "hello",
        "array_val": [1, 2, 3]
    })";

    auto values = parser.parse_string(json);
    assert(std::get<int64_t>(values["int_val"]) == 42);
    assert(std::get<double>(values["float_val"]) == 3.14);
    assert(std::get<bool>(values["bool_val"]) == true);
    assert(std::get<std::string>(values["string_val"]) == "hello");

    std::cout << "JSON parser test passed!\n\n";
}

void test_yaml_parser() {
    std::cout << "Testing YAML parser...\n";

    YamlParser parser;

    // Test parsing
    std::string yaml = R"(
int_val: 42
float_val: 3.14
bool_val: true
string_val: hello
array_val: [1, 2, 3]
)";

    auto values = parser.parse_string(yaml);
    assert(std::get<int64_t>(values["int_val"]) == 42);
    assert(std::get<double>(values["float_val"]) == 3.14);
    assert(std::get<bool>(values["bool_val"]) == true);
    assert(std::get<std::string>(values["string_val"]) == "hello");

    std::cout << "YAML parser test passed!\n\n";
}

void test_ini_parser() {
    std::cout << "Testing INI parser...\n";

    IniParser parser;

    // Test parsing
    std::string ini = R"(
[section1]
int_val = 42
bool_val = true

[section2]
string_val = hello
)";

    auto values = parser.parse_string(ini);
    assert(std::get<int64_t>(values["section1.int_val"]) == 42);
    assert(std::get<bool>(values["section1.bool_val"]) == true);
    assert(std::get<std::string>(values["section2.string_val"]) == "hello");

    std::cout << "INI parser test passed!\n\n";
}

void test_config_scope() {
    std::cout << "Testing ConfigScope...\n";

    auto& config = ConfigManager::instance();

    ParamMetadata param;
    param.name = "scope_test";
    param.type = ParamType::INT;
    param.default_value = static_cast<int64_t>(1);
    param.description = "Test scope";
    config.register_param(param);

    assert(config.get<int64_t>("scope_test") == 1);

    {
        ConfigScope scope("scope_test", static_cast<int64_t>(2));
        assert(config.get<int64_t>("scope_test") == 2);
    }

    // Should be restored
    assert(config.get<int64_t>("scope_test") == 1);

    std::cout << "ConfigScope test passed!\n\n";
}

int main() {
    std::cout << "Running HaLa Configuration System Tests\n";
    std::cout << "========================================\n\n";

    try {
        test_basic_operations();
        test_constraints();
        test_hierarchy();
        test_builder();
        test_json_parser();
        test_yaml_parser();
        test_ini_parser();
        test_config_scope();

        std::cout << "========================================\n";
        std::cout << "All tests passed successfully!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << "\n";
        return 1;
    }
}
