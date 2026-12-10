#include "output_file.hpp"

#include <chrono>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#endif

namespace quantlab::cli {
namespace {

namespace fs = std::filesystem;

void replace_file(const fs::path& from, const fs::path& to) {
#ifdef _WIN32
    // Do a same-volume rename by handle. Do not delete the destination or fall
    // back to a copy; either can expose an incomplete report on failure.
    const auto& name = to.native();
    constexpr auto offset = offsetof(FILE_RENAME_INFO, FileName);
    const auto name_bytes = name.size() * sizeof(wchar_t);
    const auto bytes = sizeof(FILE_RENAME_INFO) + name_bytes;
    if (bytes > std::numeric_limits<DWORD>::max()) {
        throw std::runtime_error("output path is too long");
    }
    std::unique_ptr<void, decltype(&std::free)> storage(std::calloc(1, bytes), &std::free);
    if (!storage) {
        throw std::bad_alloc();
    }
    auto* info = ::new (storage.get()) FILE_RENAME_INFO{};
    info->ReplaceIfExists = TRUE;
    info->FileNameLength = static_cast<DWORD>(name_bytes);
    std::memcpy(static_cast<unsigned char*>(storage.get()) + offset, name.data(), name_bytes);
    const HANDLE handle = CreateFileW(from.c_str(), DELETE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                                "cannot open staged output for rename");
    }
    const BOOL replaced = SetFileInformationByHandle(handle, FileRenameInfo, info,
                                                      static_cast<DWORD>(bytes));
    const auto error = replaced ? ERROR_SUCCESS : GetLastError();
    CloseHandle(handle);
    if (!replaced) {
        throw std::system_error(static_cast<int>(error), std::system_category(),
                                "cannot replace output file");
    }
#else
    fs::rename(from, to);
#endif
}

}  // namespace

OutputFile::OutputFile(const fs::path& destination, const fs::path& input)
    : target_(fs::absolute(destination)) {
    const auto kind = fs::symlink_status(target_);
    if (fs::exists(kind) && !fs::is_regular_file(kind)) {
        throw std::runtime_error("output path must be a regular file, not a directory or link");
    }
    if (!input.empty() && fs::exists(kind) && fs::equivalent(input, target_)) {
        throw std::runtime_error("input and output refer to the same file");
    }
    const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt < 64; ++attempt) {
        auto candidate = target_.parent_path() /
            (".quantlab-tmp-" + std::to_string(id) + "-" + std::to_string(attempt));
        auto staged = candidate / "output.csv";
        std::error_code error;
        if (fs::create_directory(candidate, error)) {
            directory_ = std::move(candidate);
            staged_ = std::move(staged);
            try {
                file_.open(staged_, std::ios::out | std::ios::binary);
                if (!file_) {
                    throw std::runtime_error("cannot open staged output file");
                }
            } catch (...) {
                clean_up();
                throw;
            }
            return;
        }
        if (error && error != std::errc::file_exists) {
            throw std::system_error(error, "cannot stage output beside destination");
        }
    }
    throw std::runtime_error("cannot reserve temporary output path");
}

OutputFile::~OutputFile() noexcept {
    clean_up();
}

void OutputFile::clean_up() noexcept {
    if (file_.is_open()) {
        file_.close();
    }
    std::error_code ignored;
    if (!staged_.empty()) {
        fs::remove(staged_, ignored);
    }
    if (!directory_.empty()) {
        fs::remove(directory_, ignored);
    }
}

void OutputFile::publish() {
    file_.flush();
    file_.close();
    if (!file_) {
        throw std::runtime_error("output flush or close failed");
    }
    replace_file(staged_, target_);
}

}  // namespace quantlab::cli
