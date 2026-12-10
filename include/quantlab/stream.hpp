#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace quantlab {

/// A daily closing observation for one instrument.
struct Observation {
    std::string date;  ///< Gregorian calendar date, YYYY-MM-DD.
    double close;      ///< Finite closing price in [1e-12, 1e12].
};

/// Independent settings for the rolling average and Wilder RSI.
struct StreamConfig {
    std::size_t sma_window{20};    ///< Number of prices: 1 to 1,000,000.
    std::size_t ema_window{20};    ///< Number of prices for the initial SMA seed.
    std::size_t rsi_window{14};    ///< Number of price changes for the initial RSI.
    double periods_per_year{252}; ///< Annualization factor in [1, 1e6].
};

/// Computed values after accepting an observation; missing values are warming up.
struct Signal {
    std::optional<double> simple_return;          ///< Fraction, not percent.
    std::optional<double> log_return;             ///< Natural logarithm of price ratio.
    std::optional<double> sma;                    ///< Trailing simple moving average.
    std::optional<double> ema;                    ///< Exponential moving average.
    std::optional<double> rsi;                    ///< Wilder relative strength index, 0 to 100.
    std::optional<double> annualized_volatility;  ///< Expanding sample volatility of simple returns.
    double drawdown{0.0};                         ///< Fraction below the running high.
    double maximum_drawdown{0.0};                 ///< Largest drawdown fraction so far.
};

/// Stateful single-pass indicator calculations, O(1) work per observation.
class IndicatorStream {
public:
    /// Create a new stream with no observations.
    /// @param config Window and annualization settings.
    /// @throws std::invalid_argument If the settings are outside their supported ranges.
    explicit IndicatorStream(StreamConfig config = {});

    /// Update the stream using one observation.
    /// @param observation A valid closing price with a date after the previous observation.
    /// @return Indicator values as of the given date.
    /// @throws std::invalid_argument On invalid input; the stream is not modified.
    Signal push(const Observation& observation);

private:
    StreamConfig config_;
    std::vector<double> rolling_prices_;
    std::string last_date_;
    double previous_{0.0};
    double peak_{0.0};
    double max_drawdown_{0.0};
    std::size_t count_{0};
    long double sma_sum_{0.0L};
    long double sma_error_{0.0L};
    long double ema_{0.0L};
    long double gain_{0.0L};
    long double loss_{0.0L};
    long double return_mean_{0.0L};
    long double return_m2_{0.0L};
};

/// Replaceable source for one chronological instrument series.
class ObservationSource {
public:
    virtual ~ObservationSource() = default; ///< Release the concrete source.
    /// Read one observation. May throw on failure.
    /// @return The next observation, or std::nullopt at clean end of input.
    virtual std::optional<Observation> next() = 0;
};

/// Replaceable output destination for processed observations.
class SignalSink {
public:
    virtual ~SignalSink() = default; ///< Release the concrete sink.
    /// Write one record. May throw on failure.
    /// @param observation The source observation.
    /// @param signal Its computed indicators.
    virtual void write(const Observation& observation, const Signal& signal) = 0;
};

/// Process all available observations, propagating source, input and sink errors.
/// @param source Source of chronological observations.
/// @param stream Engine that maintains indicator state.
/// @param sink Destination for successfully processed rows.
/// @return Number of records written.
std::size_t process_series(ObservationSource& source, IndicatorStream& stream, SignalSink& sink);

}  // namespace quantlab
