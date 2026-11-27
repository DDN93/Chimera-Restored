// SPDX-License-Identifier: GPL-3.0-only
#include "installed_maps.hpp"
#include "fallback/payload.hpp"
#include "p2p/catalog.hpp"
#include "p2p/crypto/monocypher.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

namespace ChimeraInstalled {
namespace {
using Path = std::filesystem::path;
constexpr wchar_t quarantine_name[] = L".chimera-map-quarantine";
constexpr std::size_t max_records = 20000, max_roots = 8;
constexpr std::uint64_t max_map_size = 512ULL * 1024 * 1024;
[[noreturn]] void fail(const std::string &s) { throw std::runtime_error(s); }
[[noreturn]] void win_fail(const char *s) {
    fail(std::string(s) + " (Windows " + std::to_string(GetLastError()) + ")");
}
void check_cancel(const CancelCheck &cancel) { if (cancel && cancel()) fail("Canceled"); }
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    Handle() = default;
    explicit Handle(HANDLE h) : value(h) {}
    ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;
    Handle(Handle &&other) noexcept : value(other.value) { other.value = INVALID_HANDLE_VALUE; }
    Handle &operator=(Handle &&other) noexcept {
        if (this != &other) {
            if (value != INVALID_HANDLE_VALUE) CloseHandle(value);
            value = other.value; other.value = INVALID_HANDLE_VALUE;
        }
        return *this;
    }
};
std::string utf8(const std::wstring &s) {
    if (s.empty()) return {};
    const auto n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(),
                                     static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    if (!n) fail("Invalid UTF-16 path");
    std::string out(static_cast<std::size_t>(n), '\0');
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()),
                             out.data(), n, nullptr, nullptr)) win_fail("UTF-8 conversion failed");
    return out;
}
bool equal(const Path &a, const Path &b) {
    const auto x = a.native(), y = b.native();
    return CompareStringOrdinal(x.c_str(), static_cast<int>(x.size()), y.c_str(),
                                static_cast<int>(y.size()), TRUE) == CSTR_EQUAL;
}
std::string ascii_lower(std::string s) {
    for (auto &c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}
Path local_absolute(const Path &p) {
    // Local drive paths only: no UNC/network maps, device aliases or ADS names.
    if (!p.is_absolute() || p.root_name().native().size() != 2 ||
        p.root_name().native()[1] != L':') fail("A local absolute drive path is required");
    auto out = p.lexically_normal();
    while (out != out.root_path() && out.filename().empty()) out = out.parent_path();
    for (const auto &part : out.relative_path()) {
        const auto &s = part.native();
        if (s.empty() || s == L"." || s == L".." || s.back() == L'.' || s.back() == L' ' ||
            s.find_first_of(L":*?\"<>|") != std::wstring::npos)
            fail("Unsafe path component");
    }
    return out;
}
FileIdentity identity(HANDLE h) {
    BY_HANDLE_FILE_INFORMATION i{};
    if (!GetFileInformationByHandle(h, &i)) win_fail("Cannot identify file");
    FileIdentity out;
    out.volume = i.dwVolumeSerialNumber;
    out.file_index = (static_cast<std::uint64_t>(i.nFileIndexHigh) << 32) | i.nFileIndexLow;
    out.byte_size = (static_cast<std::uint64_t>(i.nFileSizeHigh) << 32) | i.nFileSizeLow;
    out.last_write = (static_cast<std::uint64_t>(i.ftLastWriteTime.dwHighDateTime) << 32) |
                      i.ftLastWriteTime.dwLowDateTime;
    out.links = i.nNumberOfLinks;
    return out;
}
bool same_object(const FileIdentity &a, const FileIdentity &b) {
    return a.volume == b.volume && a.file_index == b.file_index;
}
DWORD attributes(HANDLE h) {
    BY_HANDLE_FILE_INFORMATION i{};
    if (!GetFileInformationByHandle(h, &i)) win_fail("Cannot inspect attributes");
    return i.dwFileAttributes;
}
Handle open_directory(const Path &p) {
    Handle h(CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         nullptr, OPEN_EXISTING,
                         FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (h.value == INVALID_HANDLE_VALUE) win_fail("Cannot lock map directory");
    const auto a = attributes(h.value);
    if (!(a & FILE_ATTRIBUTE_DIRECTORY) || (a & FILE_ATTRIBUTE_REPARSE_POINT))
        fail("Map path contains a reparse point or non-directory");
    return h;
}
// Retain every ancestor handle without delete sharing, preventing junction or
// parent substitution during this operation. No recursive directory traversal.
struct RootLock {
    Path path;
    std::vector<Handle> chain;
    FileIdentity id;
    explicit RootLock(const Path &root) : path(local_absolute(root)) {
        auto current = path.root_path();
        chain.emplace_back(open_directory(current));
        for (const auto &part : path.relative_path()) {
            current /= part;
            chain.emplace_back(open_directory(current));
        }
        id = identity(chain.back().value);
    }
};
bool known_root(const Policy &policy, const Path &root) {
    for (const auto &r : policy.roots) if (equal(local_absolute(r), root)) return true;
    return false;
}
void child_path(const Path &root, const Path &path) {
    if (!equal(local_absolute(path).parent_path(), root) || path.filename().empty() ||
        !equal(path.extension(), Path(L".map"))) fail("Only top-level .map files are managed");
}
Handle open_map(const Path &p, bool moving = false) {
    Handle h(CreateFileW(p.c_str(), GENERIC_READ | (moving ? DELETE : 0), FILE_SHARE_READ,
                         nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT |
                         FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (h.value == INVALID_HANDLE_VALUE) win_fail("Cannot lock map file");
    const auto a = attributes(h.value);
    if (a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE))
        fail("Map is not an ordinary non-reparse file");
    return h;
}
std::uint32_t u32(const unsigned char *p) {
    return p[0] | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
           (std::uint32_t(p[3]) << 24);
}
std::uint16_t u16(const unsigned char *p) { return p[0] | (unsigned(p[1]) << 8); }
void header(HANDLE h, Record &r) {
    std::array<unsigned char, 0x800> bytes{};
    LARGE_INTEGER start{};
    DWORD count = 0;
    if (!SetFilePointerEx(h, start, nullptr, FILE_BEGIN) ||
        !ReadFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr))
        win_fail("Cannot read map header");
    if (count != bytes.size() || u32(bytes.data()) != 0x68656164 ||
        u32(bytes.data() + 0x7fc) != 0x666f6f74) fail("Not a complete Halo CE header");
    const auto engine = u32(bytes.data() + 4);
    if (engine != 0x261 && engine != 0x861a0261) fail("Not a Halo Custom Edition map");
    const auto *name = reinterpret_cast<const char *>(bytes.data() + 0x20);
    const auto *end = static_cast<const char *>(std::memchr(name, 0, 32));
    if (!end || end == name) fail("Invalid map internal name");
    r.internal_name.assign(name, end);
    if (ChimeraFallback::normalize_map_name(r.internal_name) != ascii_lower(r.internal_name))
        fail("Invalid map internal name");
    r.version = u32(bytes.data() + 0x64);
    r.compressed = engine != 0x261;
    const auto type = u16(bytes.data() + 0x60);
    r.kind = type == 0 ? Kind::single_player : type == 1 ? Kind::multiplayer :
             type == 2 ? Kind::user_interface : Kind::unknown;
    if (r.kind == Kind::unknown) fail("Unknown map scenario kind");
}
bool protected_root(const Path &root) {
    for (auto part = root.begin(); part != root.end(); ++part) {
        const auto s = ascii_lower(utf8(part->native()));
        if (s == "baseline" || s.rfind("baseline_", 0) == 0 || s == "profiles" ||
            s == "savegames" || s == "dedicated server") return true;
        if (s == "my games") {
            auto next = std::next(part);
            for (const auto *expected : {"halo ce", "chimera", "maps"}) {
                if (next == root.end() || ascii_lower(utf8(next->native())) != expected) return true;
                ++next;
            }
            return next != root.end();
        }
    }
    return false;
}
bool name_protected(const std::string &name, const Policy &policy) {
    auto stem = ascii_lower(name);
    if (stem.size() >= 4 && stem.substr(stem.size() - 4) == ".map") stem.resize(stem.size() - 4);
    auto names = protected_map_names();
    names.insert(names.end(), policy.protected_names.begin(), policy.protected_names.end());
    for (auto n : names) {
        n = ascii_lower(n);
        if (n.size() >= 4 && n.substr(n.size() - 4) == ".map") n.resize(n.size() - 4);
        if (n == stem) return true;
    }
    return false;
}
void protect(Record &r, const Policy &policy) {
    r.protected_file = true;
    if (protected_root(r.root)) r.reason = "Protected baseline/profile/server directory";
    else if (name_protected(r.name, policy) || name_protected(r.internal_name, policy))
        r.reason = "Original, campaign or system map is protected";
    else if (r.reparse) r.reason = "Reparse point is protected";
    else if (r.identity.links != 1) r.reason = "Hard-linked or unidentified file is protected";
    else if (r.kind != Kind::single_player && r.kind != Kind::multiplayer)
        r.reason = "Unidentified, resource or UI map is protected";
    else {
        for (const auto &active : policy.active_paths) {
            if (equal(local_absolute(active), r.path)) { r.reason = "Active or loaded map is protected"; return; }
        }
        if (policy.playing_or_connecting && !policy.loaded_map_known)
            r.reason = "Loaded map is unknown while playing or connecting";
        else { r.protected_file = false; r.reason.clear(); }
    }
}
Record inspect(HANDLE h, const RootLock &root, const Path &path, const Policy &policy) {
    Record r;
    r.root = root.path; r.path = path; r.name = utf8(path.filename().native());
    r.root_identity = root.id; r.identity = identity(h); r.physical_size = r.identity.byte_size;
    header(h, r);
    protect(r, policy);
    return r;
}
void check_snapshot(const Record &r, const RootLock &root, HANDLE file) {
    if (!same_object(r.root_identity, root.id)) fail("Map root changed since inventory");
    if (!(identity(file) == r.identity)) fail("Map changed since inventory; rescan first");
}
void mutation_guard(const Record &r, const Policy &policy) {
    if (r.protected_file) fail(r.reason.empty() ? "Protected map" : r.reason);
    if (policy.playing_or_connecting && (!policy.loaded_map_known || !policy.commit_guard))
        fail("Removal requires a known loaded-map snapshot and lifecycle reservation");
    if (policy.commit_guard) {
        std::string error;
        if (!policy.commit_guard(r.path, error)) fail(error.empty() ? "Map lifecycle guard refused" : error);
    }
}
std::string digest(HANDLE h, const CancelCheck &cancel) {
    crypto_blake2b_ctx ctx;
    crypto_blake2b_init(&ctx, 32);
    std::array<unsigned char, 65536> bytes{};
    std::array<unsigned char, 32> hash{};
    LARGE_INTEGER start{};
    if (!SetFilePointerEx(h, start, nullptr, FILE_BEGIN)) win_fail("Cannot seek map");
    for (;;) {
        check_cancel(cancel);
        DWORD n = 0;
        if (!ReadFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &n, nullptr))
            win_fail("Cannot hash map");
        if (!n) break;
        crypto_blake2b_update(&ctx, bytes.data(), n);
    }
    crypto_blake2b_final(&ctx, hash.data());
    constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(64);
    for (const auto b : hash) { out += digits[b >> 4]; out += digits[b & 15]; }
    return out;
}
void rename_handle(HANDLE file, const Path &destination) {
    const auto &s = destination.native();
    const auto name_bytes = s.size() * sizeof(wchar_t);
    if (name_bytes > std::numeric_limits<DWORD>::max() - sizeof(FILE_RENAME_INFO))
        fail("Quarantine path is too long");
    auto storage = std::make_unique<unsigned char[]>(sizeof(FILE_RENAME_INFO) + name_bytes);
    std::memset(storage.get(), 0, sizeof(FILE_RENAME_INFO) + name_bytes);
    auto *info = reinterpret_cast<FILE_RENAME_INFO *>(storage.get());
    info->ReplaceIfExists = FALSE;
    info->RootDirectory = nullptr;
    info->FileNameLength = static_cast<DWORD>(name_bytes);
    std::memcpy(info->FileName, s.data(), name_bytes);
    if (!SetFileInformationByHandle(file, FileRenameInfo, info,
                                    static_cast<DWORD>(sizeof(FILE_RENAME_INFO) + name_bytes)))
        win_fail("Cannot move map without replacement");
}
Path create_action_directory(const Path &root) {
    static std::atomic<unsigned long> sequence{0};
    for (unsigned i = 0; i < 100; ++i) {
        auto action = root / (L"item-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                              std::to_wstring(GetTickCount64()) + L"-" +
                              std::to_wstring(sequence.fetch_add(1)));
        if (CreateDirectoryW(action.c_str(), nullptr)) return action;
        if (GetLastError() != ERROR_ALREADY_EXISTS) win_fail("Cannot create quarantine item");
    }
    fail("Cannot reserve a unique quarantine item");
}
} // namespace

bool FileIdentity::operator==(const FileIdentity &o) const noexcept {
    return volume == o.volume && file_index == o.file_index && byte_size == o.byte_size &&
           last_write == o.last_write && links == o.links;
}
std::vector<std::string> protected_map_names() {
    return {"a10","a30","a50","b30","b40","c10","c20","c40","d20","d40",
            "beavercreek","bloodgulch","boardingaction","carousel","chillout","damnation",
            "dangercanyon","deathisland","gephyrophobia","hangemhigh","icefields","infinity","longest",
            "prisoner","putput","ratrace","sidewinder","timberland","wizard",
            "battlecreek","chiron","derelict","ui","bitmaps","sounds","loc","shared",
            "single_player_shared","mainmenu"};
}
bool install_campaign(const Path &staged, const Path &primary, const std::string &name) {
    const auto code = ChimeraFallback::normalize_map_name(name);
    RootLock destination(primary);
    if (protected_root(destination.path) || name_protected(code, {}))
        fail("Campaign installation would target a protected map or directory");

    const auto source_path = local_absolute(staged);
    RootLock source(source_path.parent_path());
    if (source.id.volume != destination.id.volume) return false;

    auto file = open_map(source_path, true);
    Record record;
    header(file.value, record);
    if (record.kind != Kind::single_player || ascii_lower(record.internal_name) != code ||
        identity(file.value).links != 1)
        fail("Staging file is not the selected single-player map");

    rename_handle(file.value, destination.path / (code + ".map"));
    return true;
}

Inventory scan(const Policy &policy, const CancelCheck &cancel) {
    Inventory out;
    if (policy.roots.size() > max_roots) { out.diagnostics.push_back("Too many map roots"); return out; }
    std::vector<Path> visited;
    for (const auto &input : policy.roots) {
        if (cancel && cancel()) { out.canceled = true; break; }
        try {
            RootLock root(input);
            bool duplicate = false;
            for (const auto &p : visited) duplicate |= equal(p, root.path);
            if (duplicate) continue;
            visited.push_back(root.path);
            WIN32_FIND_DATAW data{};
            const auto pattern = root.path / L"*";
            HANDLE find = FindFirstFileW(pattern.c_str(), &data);
            if (find == INVALID_HANDLE_VALUE) {
                if (GetLastError() != ERROR_FILE_NOT_FOUND) win_fail("Cannot enumerate map root");
                continue;
            }
            struct FindCloseGuard { HANDLE h; ~FindCloseGuard() { FindClose(h); } } close{find};
            for (;;) {
                if (cancel && cancel()) { out.canceled = true; break; }
                const auto path = root.path / data.cFileName;
                if (equal(path.extension(), Path(L".map"))) {
                    if (out.records.size() >= max_records) fail("Installed map inventory limit reached");
                    Record r;
                    r.root = root.path; r.path = path; r.name = utf8(path.filename().native());
                    r.root_identity = root.id;
                    r.physical_size = (std::uint64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
                    r.reparse = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
                    try {
                        auto file = open_map(path);
                        r.identity = identity(file.value); r.physical_size = r.identity.byte_size;
                        header(file.value, r);
                        protect(r, policy);
                    }
                    catch (const std::exception &e) {
                        r.protected_file = true; r.reason = e.what();
                        const auto n = ascii_lower(r.name);
                        if (n == "bitmaps.map" || n == "sounds.map" || n == "loc.map")
                            r.kind = Kind::resource;
                    }
                    if (std::numeric_limits<std::uint64_t>::max() - out.total_bytes < r.physical_size)
                        fail("Inventory byte count overflow");
                    out.total_bytes += r.physical_size;
                    out.records.emplace_back(std::move(r));
                }
                if (!FindNextFileW(find, &data)) {
                    if (GetLastError() != ERROR_NO_MORE_FILES) win_fail("Map enumeration interrupted");
                    break;
                }
            }
        }
        catch (const std::exception &e) { out.diagnostics.push_back(e.what()); }
        if (out.canceled) break;
    }
    // 20k upper bound, O(n log n) comparisons; Unicode Windows case folding.
    std::vector<std::size_t> order(out.records.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        const auto x = out.records[a].path.filename().native(), y = out.records[b].path.filename().native();
        return CompareStringOrdinal(x.c_str(), static_cast<int>(x.size()), y.c_str(),
                                    static_cast<int>(y.size()), TRUE) == CSTR_LESS_THAN;
    });
    for (std::size_t first = 0; first < order.size();) {
        auto end = first + 1;
        while (end < order.size() && equal(out.records[order[first]].path.filename(),
                                           out.records[order[end]].path.filename())) ++end;
        if (end - first > 65) out.diagnostics.push_back("Duplicate group paths limited to 64 per map");
        for (auto i = first; i < end; ++i)
            for (auto j = first; j < end && out.records[order[i]].duplicate_paths.size() < 64; ++j)
                if (i != j) out.records[order[i]].duplicate_paths.push_back(out.records[order[j]].path);
        first = end;
    }
    return out;
}
Verification verify(const Record &record, const Policy &policy,
                    const ChimeraP2P::Catalog *catalog, const CancelCheck &cancel) {
    Verification out;
    try {
        check_cancel(cancel);
        RootLock root(record.root);
        if (!known_root(policy, root.path)) fail("Map root is no longer registered");
        child_path(root.path, record.path);
        auto file = open_map(record.path);
        check_snapshot(record, root, file.value);
        auto current = inspect(file.value, root, record.path, policy);
        if (current.physical_size > max_map_size) fail("Map exceeds verification size limit");
        // Existing validator is shared with HTTP/P2P downloads. It validates
        // complete ranges and compressed streams, not just the inventory header.
        ChimeraFallback::validate_map(record.path, utf8(record.path.stem().native()), "halom", {},
            cancel, ChimeraFallback::ScenarioPolicy::campaign_or_multiplayer);
        out.structural = true;
        out.blake2b = digest(file.value, cancel);
        out.identity = identity(file.value);
        if (!(out.identity == record.identity)) fail("Map changed during verification");
        if (catalog) {
            std::string match_error;
            const auto *entry = catalog->find(current.name, current.version, match_error);
            if (entry && entry->family == ChimeraP2P::Family::custom_edition) {
                out.signed_identity = entry->byte_size == current.physical_size && entry->blake2b == out.blake2b;
                out.signed_mismatch = !out.signed_identity;
                if (out.signed_mismatch) out.error = "Signed catalog size/content identity mismatch";
            } else out.error = match_error;
        }
        out.eligible_for_sharing = out.structural && out.signed_identity && !current.protected_file && !current.compressed;
    }
    catch (const std::exception &e) {
        out.error = e.what(); out.eligible_for_sharing = false;
    }
    return out;
}
bool quarantine(const Record &record, const Policy &policy, bool confirmed,
                Receipt &receipt, std::string &error) {
    error.clear();
    try {
        if (!confirmed) fail("Explicit confirmation is required");
        RootLock root(record.root);
        if (!known_root(policy, root.path)) fail("Map root is no longer registered");
        child_path(root.path, record.path);
        auto file = open_map(record.path, true);
        check_snapshot(record, root, file.value);
        auto current = inspect(file.value, root, record.path, policy);
        mutation_guard(current, policy);
        const auto quarantine_root = root.path / quarantine_name;
        if (!CreateDirectoryW(quarantine_root.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            win_fail("Cannot create quarantine directory");
        auto quarantine_lock = open_directory(quarantine_root);
        const auto action = create_action_directory(quarantine_root);
        auto action_lock = open_directory(action);
        const auto destination = action / record.path.filename();
        // The source is still held against writes/deletes; guards are checked
        // again after destination setup, immediately before handle-based move.
        check_snapshot(record, root, file.value);
        mutation_guard(current, policy);
        rename_handle(file.value, destination);
        Receipt next;
        next.root = root.path; next.original = record.path; next.quarantined = destination;
        next.identity = identity(file.value); next.root_identity = root.id;
        receipt = std::move(next);
        return true;
    }
    catch (const std::exception &e) { error = e.what(); return false; }
}
bool restore(const Receipt &receipt, const Policy &policy, bool confirmed, std::string &error) {
    error.clear();
    try {
        if (!confirmed) fail("Explicit confirmation is required");
        RootLock root(receipt.root);
        if (!known_root(policy, root.path) || !same_object(root.id, receipt.root_identity))
            fail("Quarantine root changed or is no longer registered");
        child_path(root.path, receipt.original);
        const auto quarantine_root = root.path / quarantine_name;
        const auto action = local_absolute(receipt.quarantined).parent_path();
        if (!equal(action.parent_path(), quarantine_root) ||
            action.filename().native().rfind(L"item-", 0) != 0 ||
            !equal(receipt.original.filename(), receipt.quarantined.filename()))
            fail("Invalid quarantine receipt path");
        auto quarantine_lock = open_directory(quarantine_root);
        auto action_lock = open_directory(action);
        auto file = open_map(receipt.quarantined, true);
        if (!(identity(file.value) == receipt.identity)) fail("Quarantined file changed");
        auto current = inspect(file.value, root, receipt.original, policy);
        mutation_guard(current, policy);
        rename_handle(file.value, receipt.original); // Always no replacement.
        return true;
    }
    catch (const std::exception &e) { error = e.what(); return false; }
}
} // namespace ChimeraInstalled
