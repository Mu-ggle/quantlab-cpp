#pragma once

#include <filesystem>
#include <fstream>

namespace quantlab::cli {

// Stage on the destination filesystem. A failed parse never touches the target.
class OutputFile final {
public:
    OutputFile(const std::filesystem::path& destination, const std::filesystem::path& input);
    ~OutputFile() noexcept;
    OutputFile(const OutputFile&) = delete;
    OutputFile& operator=(const OutputFile&) = delete;

    std::ostream& stream() noexcept { return file_; }
    void publish();

private:
    void clean_up() noexcept;
    std::filesystem::path target_;
    std::filesystem::path directory_;
    std::filesystem::path staged_;
    std::ofstream file_;
};

}  // namespace quantlab::cli
