#include "csv.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

namespace quantlab::cli {
namespace {

void strip_cr(std::string& line) {
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
}

[[noreturn]] void malformed(std::size_t line, const char* message) {
    throw std::runtime_error("CSV line " + std::to_string(line) + ": " + message);
}

void emit(std::ostream& out, const std::optional<double>& value) {
    out << ',';
    if (value) {
        out << *value;
    }
}

}  // namespace

CsvSource::CsvSource(std::istream& input) : input_(input) {
    std::string header;
    if (!std::getline(input_, header)) {
        malformed(1, "expected date,close header");
    }
    strip_cr(header);
    if (header.compare(0, 3, "\xEF\xBB\xBF") == 0) {
        header.erase(0, 3);
    }
    if (header != "date,close") {
        malformed(1, "expected date,close header");
    }
    ++line_;
}

std::optional<Observation> CsvSource::next() {
    std::string row;
    if (!std::getline(input_, row)) {
        if (input_.bad() || !input_.eof()) {
            malformed(line_ + 1, "read failed");
        }
        if (line_ == 1) {
            malformed(2, "expected at least one observation");
        }
        return std::nullopt;
    }
    ++line_;
    strip_cr(row);
    const auto comma = row.find(',');
    if (comma != 10 || row.find(',', comma + 1) != std::string::npos) {
        malformed(line_, "expected exactly two columns: date,close");
    }
    double close = 0.0;
    std::istringstream number(row.substr(comma + 1));
    number.imbue(std::locale::classic());
    number >> std::noskipws >> close;
    if (!number || number.peek() != std::char_traits<char>::eof() || !std::isfinite(close)) {
        malformed(line_, "invalid numeric closing price");
    }
    return Observation{row.substr(0, comma), close};
}

CsvSink::CsvSink(std::ostream& output) : output_(output) {
    output_.imbue(std::locale::classic());
    output_ << std::setprecision(std::numeric_limits<double>::max_digits10)
            << "date,close,simple_return,log_return,sma,ema,rsi,"
               "annualized_volatility,drawdown,maximum_drawdown\n";
    if (!output_) {
        throw std::runtime_error("output write failed");
    }
}

void CsvSink::write(const Observation& observation, const Signal& signal) {
    output_ << observation.date << ',' << observation.close;
    emit(output_, signal.simple_return);
    emit(output_, signal.log_return);
    emit(output_, signal.sma);
    emit(output_, signal.ema);
    emit(output_, signal.rsi);
    emit(output_, signal.annualized_volatility);
    output_ << ',' << signal.drawdown << ',' << signal.maximum_drawdown << '\n';
    if (!output_) {
        throw std::runtime_error("output write failed");
    }
}

}  // namespace quantlab::cli
