#include "cadence.hpp"

#include <ostream>
#include <string>

namespace quantlab::cli {
namespace {

// The core already validated date syntax, Gregorian bounds and strict order.
unsigned ordinal(const std::string& date) {
    const auto digit = [&date](std::size_t i) { return static_cast<unsigned>(date[i] - '0'); };
    const unsigned year = digit(0) * 1000 + digit(1) * 100 + digit(2) * 10 + digit(3);
    const unsigned month = digit(5) * 10 + digit(6);
    const unsigned day = digit(8) * 10 + digit(9);
    const unsigned prior = year - 1;
    constexpr unsigned offsets[]{0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return 365 * prior + prior / 4 - prior / 100 + prior / 400
        + offsets[month - 1] + day + (month > 2 && leap ? 1U : 0U);
}

}  // namespace

CadenceSink::CadenceSink(SignalSink& sink, std::ostream& diagnostics, std::size_t max_gap_days)
    : downstream_(sink), diagnostics_(diagnostics), max_gap_days_(max_gap_days),
      usable_(max_gap_days != 0) {
    if (!usable_) {
        diagnostics_ << "Warning: annualized volatility omitted; specify --periods and --max-gap-days.\n";
    }
}

void CadenceSink::write(const Observation& observation, const Signal& signal) {
    if (usable_) {
        const auto day = ordinal(observation.date);
        if (last_day_ != 0 && day - last_day_ > max_gap_days_) {
            diagnostics_ << "Warning: date gap of " << day - last_day_ << " days ending "
                         << observation.date << " exceeds --max-gap-days; "
                            "annualized volatility omitted from this observation onward.\n";
            usable_ = false;
        }
        last_day_ = day;
    }
    if (usable_ || !signal.annualized_volatility) {
        downstream_.write(observation, signal);
    } else {
        auto filtered = signal;
        filtered.annualized_volatility.reset();
        downstream_.write(observation, filtered);
    }
}

}  // namespace quantlab::cli
