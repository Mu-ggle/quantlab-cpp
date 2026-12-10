#pragma once

#include "quantlab/stream.hpp"

#include <cstddef>
#include <iosfwd>

namespace quantlab::cli {

// Filter only presentation; the existing calculation library stays compatible.
class CadenceSink final : public SignalSink {
public:
    CadenceSink(SignalSink& sink, std::ostream& diagnostics, std::size_t max_gap_days);
    void write(const Observation& observation, const Signal& signal) override;

private:
    SignalSink& downstream_;
    std::ostream& diagnostics_;
    std::size_t max_gap_days_;
    unsigned last_day_{0};
    bool usable_;
};

}  // namespace quantlab::cli
