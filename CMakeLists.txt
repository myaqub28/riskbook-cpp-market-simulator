cmake_minimum_required(VERSION 3.20)

project(RiskBook
    VERSION 0.1.0
    DESCRIPTION "C++20 market microstructure, execution, and risk simulator"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(riskbook_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4
            /permissive-
        )
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()
endfunction()

add_library(riskbook_core STATIC
    src/PriceLevel.cpp
    src/OrderBook.cpp
    src/EventGenerator.cpp
    src/ActiveOrderPool.cpp
    src/MarketSimulator.cpp
    src/TwapStrategy.cpp
    src/PovStrategy.cpp
    src/PovExecutor.cpp
    src/TwapExecutor.cpp
    src/ExecutionMetrics.cpp
    src/Portfolio.cpp
    src/PortfolioLedger.cpp
    src/EquityCurve.cpp
    src/EquityReplay.cpp
    src/EquityExperiment.cpp
    src/PortfolioRisk.cpp
    src/PreTradeRiskManager.cpp
    src/RiskExecutionSession.cpp
    src/RiskExperiment.cpp
    src/RiskStudies.cpp
    src/Drawdown.cpp
    src/ExecutionExperiment.cpp
    src/StrategyExperiment.cpp
)

target_include_directories(riskbook_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(riskbook_core PUBLIC cxx_std_20)

riskbook_enable_warnings(riskbook_core)

function(riskbook_add_application target source)
    add_executable(${target} ${source})

    target_link_libraries(${target} PRIVATE
        riskbook_core
    )

    riskbook_enable_warnings(${target})
endfunction()

riskbook_add_application(
    riskbook
    app/main.cpp
)

riskbook_add_application(
    riskbook_compare
    app/compare_execution.cpp
)

riskbook_add_application(
    riskbook_compare_strategies
    app/compare_strategies.cpp
)
riskbook_add_application(
    riskbook_equity_export
    app/export_equity.cpp
)

riskbook_add_application(
    riskbook_risk_export
    app/export_risk.cpp
)

riskbook_add_application(
    riskbook_strategy_experiments
    app/run_strategy_experiments.cpp
)

riskbook_add_application(
    riskbook_experiments
    app/run_experiments.cpp
)

riskbook_add_application(
    riskbook_order_size_sensitivity
    app/order_size_sensitivity.cpp
)

riskbook_add_application(
    riskbook_market_activity
    app/market_activity_sensitivity.cpp
)

include(CTest)

if(BUILD_TESTING)
    find_package(GTest REQUIRED)

    add_executable(riskbook_tests
        tests/OrderTests.cpp
        tests/PriceLevelTests.cpp
        tests/OrderBookTests.cpp
        tests/OrderBookPreviewTests.cpp
        tests/PreviewReconciliationTests.cpp
        tests/ExecutionResultTests.cpp
        tests/SimulationConfigTests.cpp
        tests/EventGeneratorTests.cpp
        tests/ActiveOrderPoolTests.cpp
        tests/MarketSimulatorTests.cpp
        tests/RiskSubmissionTests.cpp
        tests/RiskExecutionSessionTests.cpp
        tests/TwapStrategyTests.cpp
        tests/PovStrategyTests.cpp
        tests/PovExecutorTests.cpp
        tests/RiskPovTests.cpp
        tests/RiskExecutionSummaryTests.cpp
        tests/RiskEndToEndTests.cpp
        tests/RiskExperimentTests.cpp
        tests/RiskStudiesTests.cpp
        tests/ParticipationAccountingTests.cpp
        tests/TwapExecutorTests.cpp
        tests/RiskTwapTests.cpp
        tests/ExecutionMetricsTests.cpp
        tests/PortfolioTests.cpp
        tests/PortfolioLedgerTests.cpp
        tests/EquityObservationTests.cpp
        tests/EquityCurveTests.cpp
        tests/EquityReplayTests.cpp
        tests/EquityExperimentTests.cpp
        tests/PortfolioRiskTests.cpp
        tests/RiskLimitsTests.cpp
        tests/PreTradeRiskManagerTests.cpp
        tests/RiskInteractionTests.cpp
        tests/RiskDecisionTests.cpp
        tests/DrawdownTests.cpp
        tests/DrawdownValidationTests.cpp
        tests/ExecutionComparisonTests.cpp
        tests/ExecutionExperimentTests.cpp
        tests/StrategyExperimentTests.cpp
    )

    target_link_libraries(riskbook_tests PRIVATE
        riskbook_core
        GTest::gtest_main
    )

    riskbook_enable_warnings(riskbook_tests)

    include(GoogleTest)

    gtest_discover_tests(riskbook_tests)
endif()
