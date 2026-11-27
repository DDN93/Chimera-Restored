// SPDX-License-Identifier: GPL-3.0-only
#include "signed_collections.hpp"
#include "fallback/vendor/json.hpp"
#include "p2p/crypto/monocypher-ed25519.h"
#include "../chimera/settings_panels/custom_content.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <optional>
#include <stdexcept>

namespace ChimeraCollections::Signed {
namespace {
    using Path = std::filesystem::path;

    class File {
    public:
        explicit File(HANDLE handle) : value(handle) {}
        ~File() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
        File(const File &) = delete;
        File &operator=(const File &) = delete;
        HANDLE value;
    };

    [[noreturn]] void io_error(const char *operation, DWORD code) {
        throw std::runtime_error(std::string(operation) + " (Windows " + std::to_string(code) + ")");
    }

    BY_HANDLE_FILE_INFORMATION regular_file(HANDLE file) {
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(file, &info)) io_error("Cannot inspect collections cache file", GetLastError());
        if (GetFileType(file) != FILE_TYPE_DISK ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
            throw std::runtime_error("Expected an ordinary collections cache file");
        return info;
    }

    // Replacement can proceed while a reader still holds the previous version.
    std::optional<std::string> read_bundle(const Path &path, bool replacing_invalid = false) {
        File file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (file.value == INVALID_HANDLE_VALUE) {
            const DWORD code = GetLastError();
            if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return {};
            io_error("Cannot open collections cache", code);
        }
        const auto info = regular_file(file.value);
        if (info.nFileSizeHigh || info.nFileSizeLow > max_bundle_bytes) {
            // An oversized regular file cannot be an authentic envelope.
            // Discard its contents without reading them when repairing the cache.
            if (replacing_invalid) return {};
            throw std::runtime_error("Collections cache exceeds the size limit");
        }
        std::string data(info.nFileSizeLow, '\0');
        DWORD received = 0;
        if (!ReadFile(file.value, data.data(), info.nFileSizeLow, &received, nullptr) ||
            received != info.nFileSizeLow) throw std::runtime_error("Cannot read complete collections cache");
        return data;
    }

    HANDLE lock_writer(const Path &path) {
        const auto deadline = GetTickCount64() + 3000;
        for (;;) {
            HANDLE lock = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                      OPEN_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (lock != INVALID_HANDLE_VALUE) return lock;
            const DWORD code = GetLastError();
            if (code != ERROR_SHARING_VIOLATION || GetTickCount64() >= deadline)
                io_error("Cannot acquire collections cache lock", code);
            Sleep(15);
        }
    }

    void publish(const Path &path, std::string_view bytes) {
        static std::atomic<unsigned> sequence{0};
        // CREATE_NEW prevents clobbering a stale staging file or following it.
        Path temporary;
        HANDLE handle = INVALID_HANDLE_VALUE;
        for (unsigned attempt = 0; attempt < 32; ++attempt) {
            temporary = path.native() + L".tmp." + std::to_wstring(GetCurrentProcessId()) + L"." +
                        std::to_wstring(sequence.fetch_add(1));
            handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle != INVALID_HANDLE_VALUE) break;
            const DWORD code = GetLastError();
            if (code != ERROR_FILE_EXISTS) io_error("Cannot create collections cache staging file", code);
        }
        if (handle == INVALID_HANDLE_VALUE) throw std::runtime_error("Collections cache staging names occupied");
        try {
            {
                File file(handle);
                DWORD written = 0;
                if (!WriteFile(file.value, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) ||
                    written != bytes.size() || !FlushFileBuffers(file.value))
                    throw std::runtime_error("Cannot persist complete collections cache staging file");
            }
            if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                io_error("Cannot replace collections cache", GetLastError());
        } catch (...) {
            DeleteFileW(temporary.c_str());
            throw;
        }
    }

    unsigned hex_value(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        throw std::runtime_error("Invalid collections signature encoding");
    }

    std::string local_projection(const Catalog &catalog) {
        using Json = nlohmann::json;
        auto groups = Json::array();
        for (const auto &group : catalog.collections) {
            if (group.kind == Kind::multiplayer) continue;
            auto missions = Json::array();
            for (const auto &member : group.members)
                missions.push_back({{"code", member.name}, {"title", member.title}});
            groups.push_back({{"id", group.id}, {"title", group.title},
                              {"kind", group.kind == Kind::campaign ? "campaign" : "firefight"},
                              {"missions", std::move(missions)}});
        }
        const auto local = Json{{"schema_version", 1}, {"groups", std::move(groups)}}.dump();
        std::vector<Chimera::CustomContent::Definition> checked;
        std::string error;
        if (!Chimera::CustomContent::parse_catalog(local, checked, error))
            throw std::runtime_error("Invalid local collections projection: " + error);
        return local;
    }

    void enforce_revision(const Snapshot &previous, const Snapshot &incoming) {
        if (incoming.serial < previous.serial)
            throw std::runtime_error("Collections rollback rejected");
        if (incoming.serial == previous.serial && incoming.document != previous.document)
            throw std::runtime_error("Collections serial reused for different signed bytes");
    }
}

bool verify(std::string_view bytes, const PublicKey &key, std::uint64_t floor, Snapshot &out, std::string &error) {
    try {
        if (bytes.size() > max_bundle_bytes || !bytes.starts_with(context))
            throw std::runtime_error("Unknown or oversized collections envelope");
        bytes.remove_prefix(context.size());
        if (bytes.size() <= 129 || bytes[128] != '\n')
            throw std::runtime_error("Invalid collections signature line");
        std::array<std::uint8_t, 64> signature{};
        for (std::size_t i = 0; i < signature.size(); ++i)
            signature[i] = static_cast<std::uint8_t>((hex_value(bytes[2*i]) << 4) | hex_value(bytes[2*i+1]));
        bytes.remove_prefix(129);
        const auto line = bytes.find('\n');
        if (line == std::string_view::npos || line == 0 || line > 16 || bytes.front() == '0')
            throw std::runtime_error("Invalid collections serial line");
        Snapshot next;
        const auto serial = std::from_chars(bytes.data(), bytes.data() + line, next.serial);
        if (serial.ec != std::errc{} || serial.ptr != bytes.data() + line ||
            next.serial > 9007199254740991ULL || next.serial < floor)
            throw std::runtime_error("Invalid or stale collections serial");
        const auto document = bytes.substr(line + 1);
        if (document.empty() || document.size() > max_document_bytes)
            throw std::runtime_error("Invalid collections document size");
        std::string message(context);
        message.append(bytes);
        if (std::all_of(key.begin(), key.end(), [](auto c) { return c == 0; }) ||
            crypto_ed25519_check(signature.data(), key.data(),
                  reinterpret_cast<const std::uint8_t *>(message.data()), message.size()) != 0)
            throw std::runtime_error("Collections signature does not match the pinned key");
        if (document.find('\0') != std::string_view::npos)
            throw std::runtime_error("NUL byte in collections document");
        if (!parse_catalog(document, next.catalog, error)) return false;
        next.local_document = local_projection(next.catalog);
        next.document = document;
        out = std::move(next);
        error.clear();
        return true;
    } catch (const std::exception &failure) { error = failure.what(); return false; }
}

bool read_cache(const Path &file, const PublicKey &key, std::uint64_t floor, Snapshot &out, std::string &error) {
    try {
        const auto bytes = read_bundle(file);
        if (!bytes) throw std::runtime_error("No cached collections catalog");
        Snapshot found;
        if (!verify(*bytes, key, floor, found, error)) return false;
        enforce_revision(out, found);
        out = std::move(found);
        return true;
    } catch (const std::exception &failure) { error = failure.what(); return false; }
}

bool accept(const Path &file, std::string_view bundle, const PublicKey &key, std::uint64_t floor,
            Snapshot &out, std::string &error) {
    try {
        Snapshot next;
        if (!verify(bundle, key, floor, next, error)) return false;
        enforce_revision(out, next);
        File lock(lock_writer(file.native() + L".lock"));
        regular_file(lock.value);
        const auto bytes = read_bundle(file, true);
        if (bytes) {
            Snapshot previous;
            std::string validation;
            // A release can raise its floor above an older authentic cache.
            // Check the previous version with floor zero before comparing serials.
            if (verify(*bytes, key, 0, previous, validation)) {
                enforce_revision(previous, next);
                if (previous.serial == next.serial) {
                    out = std::move(next);
                    return true;
                }
            }
        }
        publish(file, bundle);
        out = std::move(next);
        return true;
    } catch (const std::exception &failure) { error = failure.what(); return false; }
}
}
