#include "quantlab/stream.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace quantlab {
namespace {

bool valid_date(const std::string& value) {
    if (value.size() != 10 || value[4] != '-' || value[7] != '-') {
        return false;
    }
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (i != 4 && i != 7 && (value[i] < '0' || value[i] > '9')) {
            return false;
        }
    }
    const auto digit = [&value](std::size_t i) { return value[i] - '0'; };
    const int year = digit(0) * 1000 + digit(1) * 100 + digit(2) * 10 + digit(3);
    const int month = digit(5) * 10 + digit(6);
    const int day = digit(8) * 10 + digit(9);
    constexpr int days[]{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year == 0 || month < 1 || month > 12 || day < 1) {
        return false;
    }
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day <= days[month - 1] + (month == 2 && leap ? 1 : 0);
}

std::size_t validate_config(const StreamConfig& config) {
    const auto valid_window = [](std::size_t n) { return n > 0 && n <= 1000000; };
    if (!valid_window(config.sma_window) || !valid_window(config.ema_window) ||
        !valid_window(config.rsi_window) || !std::isfinite(config.periods_per_year) ||
        config.periods_per_year < 1.0 || config.periods_per_year > 1000000.0) {
        throw std::invalid_argument("windows and periods per year must be within [1, 1000000]");
    }
    return config.sma_window;
}

void add_compensated(long double value, long double& sum, long double& error) {
    const long double next = sum + value;
    error += std::abs(sum) >= std::abs(value) ? (sum - next) + value : (value - next) + sum;
    sum = next;
}

}  // namespace

IndicatorStream::IndicatorStream(StreamConfig config)
    : config_(config), rolling_prices_(validate_config(config)) {}

Signal IndicatorStream::push(const Observation& observation) {
    if (!valid_date(observation.date) || observation.date <= last_date_) {
        throw std::invalid_argument("date must be a valid YYYY-MM-DD and strictly increasing");
    }
    const double close = observation.close;
    if (!std::isfinite(close) || close < 1e-12 || close > 1e12) {
        throw std::invalid_argument("close must be finite and within [1e-12, 1e12]");
    }
    last_date_ = observation.date;

    Signal out{};
    const std::size_t slot = count_ % rolling_prices_.size();
    add_compensated(-static_cast<long double>(rolling_prices_[slot]), sma_sum_, sma_error_);
    add_compensated(close, sma_sum_, sma_error_);
    rolling_prices_[slot] = close;
    ++count_;
    if (count_ >= config_.sma_window) {
        out.sma = static_cast<double>((sma_sum_ + sma_error_) /
                                      static_cast<long double>(config_.sma_window));
    }

    if (count_ <= config_.ema_window) {
        ema_ += (static_cast<long double>(close) - ema_) / static_cast<long double>(count_);
    } else {
        const long double alpha = 2.0L / (static_cast<long double>(config_.ema_window) + 1.0L);
        ema_ = (1.0L - alpha) * ema_ + alpha * close;
    }
    if (count_ >= config_.ema_window) {
        out.ema = static_cast<double>(ema_);
    }

    peak_ = std::max(peak_, close);
    out.drawdown = (peak_ - close) / peak_;
    max_drawdown_ = std::max(max_drawdown_, out.drawdown);
    out.maximum_drawdown = max_drawdown_;

    if (count_ > 1) {
        const long double change = static_cast<long double>(close) - previous_;
        const long double result = change / previous_;
        out.simple_return = static_cast<double>(result);
        // log1p preserves precision for small moves but can see -1 after rounding on steep drops.
        out.log_return = static_cast<double>(result > -0.5L ? std::log1p(result)
            : std::log(static_cast<long double>(close) / previous_));
        const auto returns = count_ - 1;
        const auto n = static_cast<long double>(returns);
        const long double delta = result - return_mean_;
        return_mean_ += delta / n;
        return_m2_ += delta * (result - return_mean_);
        if (returns >= 2) {
            const long double variance = std::max(0.0L, return_m2_) / (n - 1.0L);
            out.annualized_volatility =
                static_cast<double>(std::sqrt(variance * config_.periods_per_year));
        }

        const long double rise = std::max(0.0L, change);
        const long double fall = std::max(0.0L, -change);
        const auto period = static_cast<long double>(std::min(returns, config_.rsi_window));
        const long double weight = 1.0L / period;
        gain_ = (1.0L - weight) * gain_ + weight * rise;
        loss_ = (1.0L - weight) * loss_ + weight * fall;
        if (returns >= config_.rsi_window) {
            const auto total = gain_ + loss_;
            out.rsi = total == 0.0L ? 50.0 : static_cast<double>(100.0L * (gain_ / total));
        }
    }
    previous_ = close;
    return out;
}

std::size_t process_series(ObservationSource& source, IndicatorStream& stream, SignalSink& sink) {
    std::size_t processed = 0;
    while (const auto row = source.next()) {
        const auto signal = stream.push(*row);
        sink.write(*row, signal);
        ++processed;
    }
    return processed;
}

}  // namespace quantlab
