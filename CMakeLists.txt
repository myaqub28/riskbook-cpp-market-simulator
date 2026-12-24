cmake_minimum_required(VERSION 3.20)

project(RiskBook
    VERSION 0.1.0
    DESCRIPTION "C++20 market microstructure, execution, and risk simulator"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(riskbook_core STATIC
    src/PriceLevel.cpp
    src/OrderBook.cpp
    src/EventGenerator.cpp
    src/ActiveOrderPool.cpp
    src/MarketSimulator.cpp
    src/TwapStrategy.cpp
    src/TwapExecutor.cpp
    src/ExecutionMetrics.cpp
    src/ExecutionExperiment.cpp
)

target_include_directories(riskbook_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(riskbook_compare
    app/compare_execution.cpp
)

add_executable(riskbook_experiments
    app/run_experiments.cpp
)

target_link_libraries(riskbook_experiments PRIVATE
    riskbook_core
)

add_executable(riskbook_order_size_sensitivity
    app/order_size_sensitivity.cpp
)

target_link_libraries(riskbook_order_size_sensitivity PRIVATE
    riskbook_core
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(riskbook_order_size_sensitivity PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(riskbook_experiments PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

target_link_libraries(riskbook_compare PRIVATE
    riskbook_core
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(riskbook_compare PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_executable(riskbook app/main.cpp)

target_link_libraries(riskbook PRIVATE
    riskbook_core
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(riskbook_core PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

    target_compile_options(riskbook PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_executable(riskbook_market_activity
    app/market_activity_sensitivity.cpp
)

target_link_libraries(riskbook_market_activity PRIVATE
    riskbook_core
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(riskbook_market_activity PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

include(CTest)

if(BUILD_TESTING)
    find_package(GTest REQUIRED)

    add_executable(riskbook_tests
        tests/OrderTests.cpp
        tests/PriceLevelTests.cpp
        tests/OrderBookTests.cpp
        tests/ExecutionResultTests.cpp
        tests/SimulationConfigTests.cpp
        tests/EventGeneratorTests.cpp
        tests/ActiveOrderPoolTests.cpp
        tests/MarketSimulatorTests.cpp
        tests/TwapStrategyTests.cpp
        tests/TwapExecutorTests.cpp
        tests/ExecutionMetricsTests.cpp
        tests/ExecutionComparisonTests.cpp
        tests/ExecutionExperimentTests.cpp
    )

    target_link_libraries(riskbook_tests PRIVATE
        riskbook_core
        GTest::gtest_main
    )

    include(GoogleTest)
    gtest_discover_tests(riskbook_tests)
endif()