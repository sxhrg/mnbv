# HaLa Finance Module CMakeLists.txt

cmake_minimum_required(VERSION 3.15)

# Finance module sources
set(FINANCE_SOURCES
    options_pricing.c
    risk_management.c
    time_series.c
    portfolio.c
    fixed_income.c
    arima.c
    finite_difference.c
    backtest.c
)

# Add finance sources to parent build
foreach(src ${FINANCE_SOURCES})
    list(APPEND HALA_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/${src})
endforeach()

# Export to parent scope
set(HALA_SOURCES ${HALA_SOURCES} PARENT_SCOPE)

# Optional: Build finance as separate library
option(BUILD_FINANCE_SEPARATE "Build finance module as separate library" OFF)

if(BUILD_FINANCE_SEPARATE)
    add_library(hala_finance STATIC ${FINANCE_SOURCES})

    target_include_directories(hala_finance PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
    )

    target_compile_options(hala_finance PRIVATE
        $<$<C_COMPILER_ID:MSVC>:/W4 /O2>
        $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wall -Wextra -O3 -march=native>
    )

    target_link_libraries(hala_finance PUBLIC m)

    # Install
    install(TARGETS hala_finance
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION lib
    )
endif()

# Tests
option(BUILD_FINANCE_TESTS "Build finance module tests" OFF)

if(BUILD_FINANCE_TESTS)
    add_executable(test_finance_options test_options.c)
    target_link_libraries(test_finance_options hala_finance m)

    add_executable(test_finance_risk test_risk.c)
    target_link_libraries(test_finance_risk hala_finance m)

    add_executable(test_finance_portfolio test_portfolio.c)
    target_link_libraries(test_finance_portfolio hala_finance m)

    add_executable(test_finance_backtest test_backtest.c)
    target_link_libraries(test_finance_backtest hala_finance m)

    enable_testing()
    add_test(NAME FinanceOptions COMMAND test_finance_options)
    add_test(NAME FinanceRisk COMMAND test_finance_risk)
    add_test(NAME FinancePortfolio COMMAND test_finance_portfolio)
    add_test(NAME FinanceBacktest COMMAND test_finance_backtest)
endif()
