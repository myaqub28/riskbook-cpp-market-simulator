#include "riskbook/Drawdown.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace riskbook {

namespace {

template <typename Visitor>
void visitDrawdowns(const EquityCurve& curve, Visitor visit) {
    std::optional<EquityPeak> peak;

    for (std::size_t i = 0; i < curve.size(); ++i) {
        const auto& sample = curve.at(i);
        const auto equity = sample.snapshot.equityCents;
        std::optional<long double> decline;
        std::optional<long double> relative;
        if (equity) {
            // Equal highs restart the clock for the next decline.
            if (!peak || *equity >= peak->equityCents) {
                peak = EquityPeak{sample.timeSeconds, *equity};
            }
            decline = peak->equityCents - *equity;
            if (!std::isfinite(*decline)) {
                throw std::overflow_error("Absolute drawdown exceeds representable range");
            }
            if (peak->equityCents > 0.0L) {
                relative = *decline / peak->equityCents;
                if (!std::isfinite(*relative)) {
                    throw std::overflow_error("Relative drawdown exceeds representable range");
                }
            }
        }
        visit(DrawdownPoint{sample.timeSeconds, peak, decline, relative}, equity);
    }
}

} // namespace

std::vector<DrawdownPoint> calculateDrawdowns(const EquityCurve& curve) {
    std::vector<DrawdownPoint> points;
    points.reserve(curve.size());
    visitDrawdowns(curve, [&](const DrawdownPoint& point, const auto&) { points.push_back(point); });
    return points;
}

DrawdownMaxima maximumDrawdowns(const EquityCurve& curve) {
    DrawdownMaxima maxima;
    visitDrawdowns(curve, [&](const DrawdownPoint& point, const auto&) {
        if (point.absoluteCents &&
            (!maxima.absolute || *point.absoluteCents > *maxima.absolute->absoluteCents)) {
            maxima.absolute = point;
        }
        if (point.relative &&
            (!maxima.relative || *point.relative > *maxima.relative->relative)) {
            maxima.relative = point;
        }
    });
    return maxima;
}

DrawdownHistory drawdownEpisodes(const EquityCurve& curve) {
    DrawdownHistory history;
    auto& open = history.open;
    bool gapSincePeak = false;
    visitDrawdowns(curve, [&](const DrawdownPoint& point, const auto& equity) {
        if (!equity) {
            gapSincePeak = true;
            if (open) {
                open->hasMissingSamples = true;
            }
            return;
        }

        const double time = point.timeSeconds;
        if (*point.absoluteCents == 0.0L) {
            if (open) {
                open->lastMeasurableSeconds = time;
                open->recoverySeconds = time;
                auto& longest = history.longestCompletedSeconds;
                if (!longest || open->elapsedSeconds() > *longest) {
                    longest = open->elapsedSeconds();
                }
                history.completed.push_back(*open);
                open.reset();
            }
            gapSincePeak = false;
        } else if (!open) {
            open = DrawdownEpisode{*point.peak, time, time, *equity, time,
                                   std::nullopt, gapSincePeak};
        } else {
            open->lastMeasurableSeconds = time;
            if (*equity < open->troughEquityCents) {
                open->troughEquityCents = *equity;
                open->troughSeconds = time;
            }
        }
    });
    return history;
}

} // namespace riskbook
