#include "cadence.hpp"
#include "csv.hpp"
#include "output_file.hpp"
#include "quantlab/stream.hpp"

#include <charconv>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

void help(std::ostream& out) {
    out << "Usage: quantlab_cli (--csv FILE | --csv - | --demo)"
           " [--sma N] [--ema N] [--rsi N] [--periods N --max-gap-days N] [--out FILE]\n"
           "Read date,close CSV and write indicator CSV to stdout or safely to FILE.\n"
           "Input '-' reads stdin; --demo is a built-in synthetic series.\n"
           "Defaults: SMA 20, EMA 20, RSI 14; annualization is opt-in.\n";
}

std::size_t positive_argument(std::string_view value) {
    std::size_t number = 0;
    const auto end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, number);
    if (result.ec != std::errc{} || result.ptr != end || number == 0 || number > 1000000) {
        throw std::invalid_argument("expected an integer in [1, 1000000]");
    }
    return number;
}

constexpr auto demo_input =
    "date,close\n"
    "2026-01-05,100\n2026-01-06,102\n2026-01-07,101\n"
    "2026-01-08,105\n2026-01-09,103\n2026-01-12,108\n";

}  // namespace

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        help(std::cout);
        return 0;
    }
    bool demo = false;
    std::string_view path;
    std::string_view output_path;
    bool use_periods = false;
    std::size_t max_gap_days = 0;
    quantlab::StreamConfig config;
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string_view option(argv[i]);
            if (option == "--demo" || option == "--csv") {
                if (demo || !path.empty()) {
                    throw std::invalid_argument("select exactly one input");
                }
                demo = option == "--demo";
                if (!demo) {
                    if (++i == argc || std::string_view(argv[i]).empty()) {
                        throw std::invalid_argument("missing CSV file argument");
                    }
                    path = argv[i];
                }
                continue;
            }
            if (option == "--out") {
                if (!output_path.empty() || ++i == argc || std::string_view(argv[i]).empty() ||
                    std::string_view(argv[i]) == "-") {
                    throw std::invalid_argument("--out requires one file path; omit it for stdout");
                }
                output_path = argv[i];
                continue;
            }
            if (option != "--sma" && option != "--ema" && option != "--rsi" &&
                option != "--periods" && option != "--max-gap-days") {
                throw std::invalid_argument("unknown option: " + std::string(option));
            }
            if (++i == argc) {
                throw std::invalid_argument("missing numeric option value");
            }
            const auto n = positive_argument(argv[i]);
            if (option == "--sma") {
                config.sma_window = n;
            } else if (option == "--ema") {
                config.ema_window = n;
            } else if (option == "--rsi") {
                config.rsi_window = n;
            } else if (option == "--periods") {
                if (use_periods) {
                    throw std::invalid_argument("specify --periods only once");
                }
                use_periods = true;
                config.periods_per_year = static_cast<double>(n);
            } else {
                if (max_gap_days != 0) {
                    throw std::invalid_argument("specify --max-gap-days only once");
                }
                max_gap_days = n;
            }
        }
        if (!demo && path.empty()) {
            throw std::invalid_argument("no input selected");
        }
        if (use_periods != (max_gap_days != 0)) {
            throw std::invalid_argument("--periods and --max-gap-days must be specified together");
        }
    } catch (const std::invalid_argument& error) {
        std::cerr << error.what() << '\n';
        help(std::cerr);
        return 2;
    }

    try {
        std::istringstream example(demo_input);
        std::ifstream file;
        std::filesystem::path input_path;
        std::istream* input = &std::cin;
        if (demo) {
            input = &example;
        } else if (path != "-") {
            input_path = std::string(path);
            file.open(input_path, std::ios::binary);
            if (!file) {
                throw std::runtime_error("cannot open CSV file");
            }
            input = &file;
        }
        quantlab::IndicatorStream stream(config);
        quantlab::cli::CsvSource source(*input);
        std::optional<quantlab::cli::OutputFile> output;
        if (!output_path.empty()) {
            output.emplace(std::string(output_path), input_path);
        }
        quantlab::cli::CsvSink sink(output ? output->stream() : std::cout);
        quantlab::cli::CadenceSink guarded(sink, std::cerr, max_gap_days);
        try {
            quantlab::process_series(source, stream, guarded);
        } catch (const std::invalid_argument& error) {
            throw std::runtime_error("CSV line " + std::to_string(source.line_number()) +
                                     ": " + error.what());
        }
        if (output) {
            output->publish();
        } else {
            std::cout.flush();
            if (!std::cout) {
                throw std::runtime_error("output flush failed");
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Analysis failed: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
