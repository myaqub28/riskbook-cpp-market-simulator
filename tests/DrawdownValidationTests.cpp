#include "riskbook/Drawdown.hpp"
#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <vector>

namespace riskbook {
namespace {

using Values = std::vector<std::optional<long double>>;

// A one-share short entered at 1000 cents gives equity = 1000 - mark.
EquityCurve makePath(const Values& values) {
    Portfolio account{0};
    account.applyFill(Side::Sell, 1000, 1);
    EquityCurve curve;
    double time = 0;
    for (const auto value : values) {
        const auto snapshot = value ? account.snapshot(1000 - *value) : account.snapshot();
        EXPECT_EQ(snapshot.equityCents, value);
        curve.append({time, snapshot});
        time += curve.size() % 2 == 0 ? 0.25 : 1.5;
    }
    return curve;
}

void checkPath(const Values& values) {
    const auto curve = makePath(values);
    const auto points = calculateDrawdowns(curve);
    const auto maxima = maximumDrawdowns(curve);
    const auto history = drawdownEpisodes(curve);
    const auto time = [&](std::size_t i) { return curve.at(i).timeSeconds; };
    EXPECT_EQ(points.size(), values.size());
    Values cash(values.size()), ratios(values.size());
    std::vector<std::size_t> records;
    std::vector<std::size_t> peaks(values.size());

    // Scan every prefix backwards. The first maximum encountered is the latest high.
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto& point = points.at(i);
        EXPECT_EQ(point.timeSeconds, time(i));
        const auto start = values.rend() - static_cast<Values::difference_type>(i + 1);
        const auto best = std::max_element(start, values.rend());
        EXPECT_EQ(point.peak.has_value(), best->has_value());
        if (*best) {
            const auto p = static_cast<std::size_t>(values.rend() - best - 1);
            peaks[i] = p;
            EXPECT_EQ(point.peak.value().timeSeconds, time(p));
            EXPECT_EQ(point.peak.value().equityCents, **best);
            if (p == i) {
                records.push_back(i);
            }
            if (values[i]) {
                cash[i] = **best - *values[i];
                if (**best > 0) {
                    ratios[i] = *cash[i] / **best;
                }
            }
        }
        EXPECT_EQ(point.absoluteCents, cash[i]);
        EXPECT_EQ(point.relative, ratios[i]);
    }

    const auto checkMaximum = [&](const Values& losses, const auto& result) {
        const auto best = std::max_element(losses.begin(), losses.end());
        const bool valid = best != losses.end() && best->has_value();
        EXPECT_EQ(result.has_value(), valid);
        if (valid) {
            const auto i = static_cast<std::size_t>(best - losses.begin());
            EXPECT_EQ(result.value().timeSeconds, time(i));
            EXPECT_EQ(result.value().peak.value().timeSeconds, time(peaks[i]));
            EXPECT_EQ(result.value().absoluteCents, cash[i]);
            EXPECT_EQ(result.value().relative, ratios[i]);
        }
    };
    checkMaximum(cash, maxima.absolute);
    checkMaximum(ratios, maxima.relative);

    // Each interval between consecutive record highs can contain one episode.
    std::size_t completed = 0;
    bool open = false;
    std::optional<double> longest;
    for (std::size_t k = 0; k < records.size(); ++k) {
        const auto p = records[k];
        const bool recovered = k + 1 < records.size();
        const auto end = recovered ? records[k + 1] : values.size();
        std::vector<std::size_t> observed;
        for (auto j = p + 1; j < end; ++j) {
            if (values[j]) {
                observed.push_back(j);
            }
        }
        if (observed.empty()) {
            continue;
        }
        const auto low = *std::min_element(observed.begin(), observed.end(),
            [&](auto a, auto b) { return values[a] < values[b]; });
        const auto& episode = recovered ? history.completed.at(completed++) : history.open.value();
        EXPECT_EQ(episode.peak.timeSeconds, time(p));
        EXPECT_EQ(episode.peak.equityCents, *values[p]);
        EXPECT_EQ(episode.firstUnderwaterSeconds, time(observed.front()));
        EXPECT_EQ(episode.troughSeconds, time(low));
        EXPECT_EQ(episode.troughEquityCents, *values[low]);
        EXPECT_EQ(episode.peakToTroughSeconds(), time(low) - time(p));
        EXPECT_EQ(episode.hasMissingSamples, observed.size() < end - p - 1);
        EXPECT_EQ(episode.recoverySeconds.has_value(), recovered);
        const double last = time(recovered ? end : observed.back());
        EXPECT_EQ(episode.elapsedSeconds(), last - time(p));
        if (recovered) {
            EXPECT_EQ(episode.recoverySeconds, last);
            EXPECT_EQ(episode.troughToRecoverySeconds(), last - time(low));
            longest = std::max(longest.value_or(0.0), last - time(p));
        } else {
            open = true;
            EXPECT_FALSE(episode.troughToRecoverySeconds().has_value());
        }
    }
    EXPECT_EQ(history.completed.size(), completed);
    EXPECT_EQ(history.open.has_value(), open);
    EXPECT_EQ(history.longestCompletedSeconds, longest);
}

TEST(DrawdownValidationTest, ExhaustiveShortHistories) {
    const Values alphabet{{}, -1, 0, 1, 2};
    for (unsigned code = 0; code < 3125; ++code) {
        SCOPED_TRACE(code);
        auto digits = code;
        Values path;
        for (int i = 0; i < 5; ++i) {
            path.push_back(alphabet[digits % 5]);
            digits /= 5;
        }
        checkPath(path);
    }
}

TEST(DrawdownValidationTest, ReproducibleRandomHistories) {
    for (unsigned seed = 0; seed < 128; ++seed) {
        SCOPED_TRACE(seed);
        std::mt19937 engine(seed);
        Values path(64);
        for (auto& value : path) {
            if (engine() % 5 != 0) {
                value = (static_cast<int>(engine() % 65) - 32) * 0.25L;
            }
        }
        checkPath(path);
    }
}

TEST(DrawdownValidationTest, EveryPrefixIncludingTrailingGaps) {
    Values path{{}, -1, 0, 2, {}, 1, 1, {}, 2, 4, 1, {}, 5, {}, 3, {}};
    while (!path.empty()) {
        checkPath(path);
        path.pop_back();
    }
    checkPath(path);
}

TEST(DrawdownValidationTest, ResolvesAdjacentRepresentableMarks) {
    Portfolio account{1};
    account.applyFill(Side::Buy, 1, 1);
    const auto lower = std::nextafter(1.0L, 0.0L);
    EquityCurve curve;
    curve.append({0, account.snapshot(1)});
    curve.append({1, account.snapshot(lower)});
    curve.append({2, account.snapshot(1)});
    const auto maxima = maximumDrawdowns(curve);
    EXPECT_EQ(maxima.absolute.value().absoluteCents, 1.0L - lower);
    EXPECT_EQ(maxima.relative.value().relative, 1.0L - lower);
    const auto history = drawdownEpisodes(curve);
    EXPECT_EQ(history.longestCompletedSeconds, 2.0);
}

TEST(DrawdownValidationTest, OverflowPropagatesAcrossAllViews) {
    const auto limit = std::numeric_limits<long double>::max();
    EquityCurve curve;
    curve.append({0, PortfolioSnapshot{0, 0, 1, 1, 0, limit, limit, limit, limit, limit}});
    curve.append({1, PortfolioSnapshot{0, 0, -1, 1, 0, limit, -limit, -limit, -limit, -limit}});
    EXPECT_THROW((void)calculateDrawdowns(curve), std::overflow_error);
    EXPECT_THROW((void)maximumDrawdowns(curve), std::overflow_error);
    EXPECT_THROW((void)drawdownEpisodes(curve), std::overflow_error);
    EXPECT_EQ(curve.size(), 2U);
}

} // namespace
} // namespace riskbook
