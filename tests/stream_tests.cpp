#include "quantlab/analytics.hpp"
#include "quantlab/stream.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

using doctest::Approx;

TEST_CASE("streaming output matches batch results and hand calculations") {
    const std::vector<double> prices{100, 110, 105, 115, 92, 120};
    const std::vector<const char*> dates{"2024-02-27", "2024-02-28", "2024-02-29",
                                         "2024-03-01", "2024-03-04", "2024-03-05"};
    quantlab::IndicatorStream stream({3, 3, 2, 252});
    std::vector<double> prefix;
    double prior_ema = 0;
    for (std::size_t i = 0; i < prices.size(); ++i) {
        prefix.push_back(prices[i]);
        const auto row = stream.push({dates[i], prices[i]});
        CHECK(row.maximum_drawdown == Approx(quantlab::maximum_drawdown(prefix)));
        if (i == 0) {
            CHECK_FALSE(row.simple_return.has_value());
            CHECK_FALSE(row.log_return.has_value());
        } else {
            REQUIRE(row.simple_return);
            REQUIRE(row.log_return);
            const auto returns = quantlab::simple_returns(prefix);
            CHECK(*row.simple_return == Approx(returns.back()));
            CHECK(*row.log_return == Approx(std::log(prices[i] / prices[i - 1])));
        }
        if (i < 2) {
            CHECK_FALSE(row.sma.has_value());
            CHECK_FALSE(row.ema.has_value());
            CHECK_FALSE(row.rsi.has_value());
            CHECK_FALSE(row.annualized_volatility.has_value());
        } else {
            REQUIRE(row.sma);
            REQUIRE(row.ema);
            REQUIRE(row.rsi);
            REQUIRE(row.annualized_volatility);
            const double batch_sma = quantlab::moving_average(prefix, 3).back();
            CHECK(*row.sma == Approx(batch_sma));
            CHECK(*row.ema == Approx(i == 2 ? batch_sma : (prior_ema + prices[i]) / 2));
            CHECK(*row.annualized_volatility ==
                  Approx(quantlab::sample_volatility(quantlab::simple_returns(prefix))));
            prior_ema = *row.ema;
            if (i == 2) {
                CHECK(*row.rsi == Approx(100.0 * 5.0 / 7.5));
            }
            if (i == 3) {
                CHECK(*row.rsi == Approx(100.0 * 7.5 / 8.75));
            }
            if (i == 4) {
                CHECK(row.drawdown == Approx(0.20));
            }
            if (i == 5) {
                CHECK(row.drawdown == 0);
                CHECK(row.maximum_drawdown == Approx(0.20));
            }
        }
    }
}

TEST_CASE("period one, flat prices and extreme finite declines") {
    quantlab::IndicatorStream stream({1, 1, 1, 1});
    const auto first = stream.push({"2026-01-01", 1e12});
    REQUIRE(first.sma);
    CHECK(*first.sma == 1e12);
    const auto low = stream.push({"2026-01-02", 1e-12});
    REQUIRE(low.sma);
    REQUIRE(low.ema);
    REQUIRE(low.log_return);
    REQUIRE(low.rsi);
    CHECK(*low.sma == 1e-12);
    CHECK(*low.ema == 1e-12);
    CHECK(*low.log_return == Approx(std::log(1e-24)));
    CHECK(*low.rsi == 0);
    const auto flat = stream.push({"2026-01-03", 1e-12});
    REQUIRE(flat.rsi);
    CHECK(*flat.rsi == 50);
    const auto rise = stream.push({"2026-01-04", 10});
    REQUIRE(rise.rsi);
    CHECK(*rise.rsi == 100);
}

TEST_CASE("invalid observations leave previous state untouched") {
    CHECK_THROWS_AS(quantlab::IndicatorStream({0, 3, 2, 252}), std::invalid_argument);
    CHECK_THROWS_AS(quantlab::IndicatorStream({3, 3, 2, -1}), std::invalid_argument);
    quantlab::IndicatorStream stream({2, 2, 2, 252});
    stream.push({"2024-02-28", 100});
    CHECK_THROWS_AS(stream.push({"2024-02-28", 200}), std::invalid_argument);
    CHECK_THROWS_AS(stream.push({"2024-02-30", 200}), std::invalid_argument);
    CHECK_THROWS_AS(stream.push({"2100-02-29", 200}), std::invalid_argument);
    CHECK_THROWS_AS(stream.push({"2024-02-29", 0}), std::invalid_argument);
    CHECK_THROWS_AS(stream.push({"2024-02-29", std::numeric_limits<double>::quiet_NaN()}),
                    std::invalid_argument);
    CHECK_THROWS_AS(stream.push({"2024-02-29", std::numeric_limits<double>::infinity()}),
                    std::invalid_argument);
    const auto valid = stream.push({"2024-02-29", 120});
    REQUIRE(valid.sma);
    REQUIRE(valid.simple_return);
    CHECK(*valid.sma == 110);
    CHECK(*valid.simple_return == Approx(0.2));
}

TEST_CASE("source and sink can be replaced without changing the engine") {
    struct Source final : quantlab::ObservationSource {
        std::optional<quantlab::Observation> next() override {
            if (position == 0) { ++position; return quantlab::Observation{"2026-01-01", 100}; }
            if (position == 1) { ++position; return quantlab::Observation{"2026-01-02", 110}; }
            return std::nullopt;
        }
        int position{0};
    } source;
    struct Sink final : quantlab::SignalSink {
        void write(const quantlab::Observation& observation, const quantlab::Signal& signal) override {
            rows.emplace_back(observation, signal);
        }
        std::vector<std::pair<quantlab::Observation, quantlab::Signal>> rows;
    } sink;
    quantlab::IndicatorStream stream({2, 2, 2, 252});
    CHECK(quantlab::process_series(source, stream, sink) == 2);
    REQUIRE(sink.rows.size() == 2);
    CHECK(sink.rows.back().first.date == "2026-01-02");
    REQUIRE(sink.rows.back().second.sma);
    CHECK(*sink.rows.back().second.sma == 105);
}
