#pragma once

#include "quantlab/stream.hpp"

#include <cstddef>
#include <istream>
#include <ostream>

namespace quantlab::cli {

class CsvSource final : public ObservationSource {
public:
    explicit CsvSource(std::istream& input);
    std::optional<Observation> next() override;
    std::size_t line_number() const noexcept { return line_; }

private:
    std::istream& input_;
    std::size_t line_{0};
};

class CsvSink final : public SignalSink {
public:
    explicit CsvSink(std::ostream& output);
    void write(const Observation& observation, const Signal& signal) override;

private:
    std::ostream& output_;
};

}  // namespace quantlab::cli
