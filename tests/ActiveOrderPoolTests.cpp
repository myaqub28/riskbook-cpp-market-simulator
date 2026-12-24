#include "riskbook/ActiveOrderPool.hpp"

#include <gtest/gtest.h>

#include <random>

namespace riskbook {
namespace {
TEST(ActiveOrderPoolTest, StartsEmpty) {
    const ActiveOrderPool pool;

    EXPECT_TRUE(pool.empty());
    EXPECT_EQ(pool.size(), 0u);
}

TEST(ActiveOrderPoolTest, AddsSingleOrder) {
    ActiveOrderPool pool;

    EXPECT_TRUE(pool.add(1001));

    EXPECT_FALSE(pool.empty());
    EXPECT_EQ(pool.size(), 1u);
    EXPECT_TRUE(pool.contains(1001));
}

TEST(ActiveOrderPoolTest, AddsMultipleOrders) {
    ActiveOrderPool pool;

    EXPECT_TRUE(pool.add(1001));
    EXPECT_TRUE(pool.add(1002));
    EXPECT_TRUE(pool.add(1003));

    EXPECT_EQ(pool.size(), 3u);

    EXPECT_TRUE(pool.contains(1001));
    EXPECT_TRUE(pool.contains(1002));
    EXPECT_TRUE(pool.contains(1003));
}

TEST(ActiveOrderPoolTest, RejectsZeroOrderId) {
    ActiveOrderPool pool;

    EXPECT_FALSE(pool.add(0));

    EXPECT_TRUE(pool.empty());
    EXPECT_EQ(pool.size(), 0u);
}

TEST(ActiveOrderPoolTest, RejectsDuplicateOrderId) {
    ActiveOrderPool pool;

    EXPECT_TRUE(pool.add(1001));
    EXPECT_FALSE(pool.add(1001));

    EXPECT_EQ(pool.size(), 1u);
    EXPECT_TRUE(pool.contains(1001));
}

TEST(ActiveOrderPoolTest, RemovesExistingOrder) {
    ActiveOrderPool pool;

    pool.add(1001);

    EXPECT_TRUE(pool.remove(1001));

    EXPECT_TRUE(pool.empty());
    EXPECT_FALSE(pool.contains(1001));
}

TEST(ActiveOrderPoolTest, RejectsUnknownRemoval) {
    ActiveOrderPool pool;

    pool.add(1001);

    EXPECT_FALSE(pool.remove(9999));

    EXPECT_EQ(pool.size(), 1u);
    EXPECT_TRUE(pool.contains(1001));
}

TEST(ActiveOrderPoolTest, RemovesFirstElement) {
    ActiveOrderPool pool;

    pool.add(1001);
    pool.add(1002);
    pool.add(1003);

    EXPECT_TRUE(pool.remove(1001));

    EXPECT_EQ(pool.size(), 2u);
    EXPECT_FALSE(pool.contains(1001));
    EXPECT_TRUE(pool.contains(1002));
    EXPECT_TRUE(pool.contains(1003));
}

TEST(ActiveOrderPoolTest, RemovesMiddleElement) {
    ActiveOrderPool pool;

    pool.add(1001);
    pool.add(1002);
    pool.add(1003);

    EXPECT_TRUE(pool.remove(1002));

    EXPECT_EQ(pool.size(), 2u);
    EXPECT_TRUE(pool.contains(1001));
    EXPECT_FALSE(pool.contains(1002));
    EXPECT_TRUE(pool.contains(1003));
}

TEST(ActiveOrderPoolTest, RemovesLastElement) {
    ActiveOrderPool pool;

    pool.add(1001);
    pool.add(1002);
    pool.add(1003);

    EXPECT_TRUE(pool.remove(1003));

    EXPECT_EQ(pool.size(), 2u);
    EXPECT_TRUE(pool.contains(1001));
    EXPECT_TRUE(pool.contains(1002));
    EXPECT_FALSE(pool.contains(1003));
}

TEST(ActiveOrderPoolTest, UpdatesMovedOrderPosition) {
    ActiveOrderPool pool;

    pool.add(1001);
    pool.add(1002);
    pool.add(1003);
    pool.add(1004);

    ASSERT_TRUE(pool.remove(1002));
    ASSERT_TRUE(pool.remove(1004));

    EXPECT_EQ(pool.size(), 2u);

    EXPECT_TRUE(pool.contains(1001));
    EXPECT_TRUE(pool.contains(1003));

    EXPECT_FALSE(pool.contains(1002));
    EXPECT_FALSE(pool.contains(1004));

    EXPECT_TRUE(pool.remove(1003));
    EXPECT_TRUE(pool.remove(1001));

    EXPECT_TRUE(pool.empty());
}

TEST(ActiveOrderPoolTest, EmptyPoolReturnsNoSelection) {
    const ActiveOrderPool pool;

    std::mt19937_64 engine{42};

    const auto selected = pool.selectRandom(engine);

    EXPECT_FALSE(selected.has_value());
}

TEST(ActiveOrderPoolTest, SelectsOnlyAvailableOrder) {
    ActiveOrderPool pool;

    pool.add(1001);

    std::mt19937_64 engine{42};

    for (int i = 0; i < 100; ++i) {
        const auto selected = pool.selectRandom(engine);

        ASSERT_TRUE(selected.has_value());
        EXPECT_EQ(*selected, 1001u);
    }

    EXPECT_EQ(pool.size(), 1u);
}

TEST(ActiveOrderPoolTest, NeverSelectsRemovedOrders) {
    ActiveOrderPool pool;

    pool.add(1001);
    pool.add(1002);
    pool.add(1003);

    pool.remove(1002);

    std::mt19937_64 engine{42};

    for (int i = 0; i < 1000; ++i) {
        const auto selected = pool.selectRandom(engine);

        ASSERT_TRUE(selected.has_value());

        EXPECT_NE(*selected, 1002u);

        EXPECT_TRUE(
            *selected == 1001 || *selected == 1003
        );
    }
}

TEST(ActiveOrderPoolTest, SameSeedProducesSameSelections) {
    ActiveOrderPool pool;

    for (OrderId id = 1; id <= 100; ++id) {
        pool.add(id);
    }

    std::mt19937_64 firstEngine{42};
    std::mt19937_64 secondEngine{42};

    for (int i = 0; i < 1000; ++i) {
        EXPECT_EQ(
            pool.selectRandom(firstEngine),
            pool.selectRandom(secondEngine)
        );
    }
}

} // namespace
} // namespace riskbook