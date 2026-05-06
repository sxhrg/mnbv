// tests/test_main.cpp - 测试入口
#include "test_framework.h"

#include <string_view>

std::vector<TestCase>& test_registry() {
    static std::vector<TestCase> tests;
    return tests;
}

int main(int argc, char* argv[]) {
    std::string filter;
    bool list_only = false;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--list-tests") {
            list_only = true;
            continue;
        }
        if (arg == "--filter") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Missing value for --filter\n");
                return 2;
            }
            filter = argv[++i];
            continue;
        }
        if (arg.rfind("--filter=", 0) == 0) {
            filter = std::string(arg.substr(std::string_view("--filter=").size()));
            continue;
        }
        if (!arg.empty() && arg.front() == '-') {
            std::fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 2;
        }
        filter = argv[i];
    }

    int matched = 0;
    if (list_only) {
        for (const auto& tc : test_registry()) {
            if (!filter.empty() && tc.name != filter) {
                continue;
            }
            std::fprintf(stdout, "%s\n", tc.name.c_str());
            ++matched;
        }
        if (!filter.empty() && matched == 0) {
            std::fprintf(stderr, "No tests matched filter: %s\n", filter.c_str());
            return 2;
        }
        return 0;
    }

    int passed = 0, failed = 0;

    for (auto& tc : test_registry()) {
        if (!filter.empty() && tc.name != filter) {
            continue;
        }
        ++matched;
        std::fprintf(stdout, "[ RUN  ] %s\n", tc.name.c_str());
        bool ok = false;
        try {
            ok = tc.func();
        } catch (const std::exception& e) {
            std::fprintf(stderr, "  EXCEPTION: %s\n", e.what());
        }
        if (ok) {
            std::fprintf(stdout, "[ PASS ] %s\n", tc.name.c_str());
            ++passed;
        } else {
            std::fprintf(stdout, "[ FAIL ] %s\n", tc.name.c_str());
            ++failed;
        }
    }

    if (!filter.empty() && matched == 0) {
        std::fprintf(stderr, "No tests matched filter: %s\n", filter.c_str());
        return 2;
    }

    std::fprintf(stdout, "\n%d passed, %d failed, %d total\n",
                 passed, failed, passed + failed);
    return failed > 0 ? 1 : 0;
}
