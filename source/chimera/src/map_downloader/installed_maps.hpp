// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace ChimeraP2P { struct Catalog; }

// Worker-thread backend. No engine reads, directory scans or hashing belong on
// the render thread. All paths retain their native Windows UTF-16 representation.
namespace ChimeraInstalled {
using CancelCheck = std::function<bool()>;
enum class Kind { unknown, single_player, multiplayer, user_interface, resource };

struct FileIdentity {
    std::uint32_t volume = 0;
    std::uint64_t file_index = 0, byte_size = 0, last_write = 0;
    std::uint32_t links = 0;
    bool operator==(const FileIdentity &other) const noexcept;
};

struct Policy {
    std::vector<std::filesystem::path> roots;
    // Include the active map and every cached/loaded map, in both map roots.
    std::vector<std::filesystem::path> active_paths;
    std::vector<std::string> protected_names;
    bool playing_or_connecting = true;
    bool loaded_map_known = false;
    // Recheck a caller-owned lifecycle snapshot/reservation immediately before
    // moving. It must not read engine memory from this worker. When playing or
    // connecting, a guard is mandatory and the caller must keep its reservation
    // until this operation returns, so a new map load cannot race the move.
    std::function<bool(const std::filesystem::path &, std::string &)> commit_guard;
};

struct Record {
    std::filesystem::path root, path;
    std::string name, internal_name; // UTF-8 display filename; native header ASCII.
    std::uint64_t physical_size = 0; // Actual file length, not decompressed header size.
    std::uint32_t version = 0;      // Header checksum, not an ordering/version number.
    Kind kind = Kind::unknown;
    bool compressed = false, protected_file = true, reparse = false;
    std::string reason;
    FileIdentity identity, root_identity;
    // Same case-insensitive filename in other roots; not an assertion of equality.
    // At most 64 paths per record; unusually large groups produce a diagnostic.
    std::vector<std::filesystem::path> duplicate_paths;
};
struct Inventory {
    std::vector<Record> records;
    std::uint64_t total_bytes = 0;
    bool canceled = false;
    std::vector<std::string> diagnostics;
};
struct Verification {
    bool structural = false, signed_identity = false, eligible_for_sharing = false;
    bool signed_mismatch = false;
    std::string blake2b, error;
    FileIdentity identity;
};
// eligible_for_sharing is only a technical result for the supplied authenticated
// catalog. Separate user consent/distribution rights and the seeder's independent
// checks are still required; it is never an authorization to upload a file.
struct Receipt {
    std::filesystem::path root, original, quarantined;
    FileIdentity identity, root_identity;
};

std::vector<std::string> protected_map_names();
Inventory scan(const Policy &policy, const CancelCheck &canceled = {});
Verification verify(const Record &record, const Policy &policy,
                    const ChimeraP2P::Catalog *catalog = nullptr,
                    const CancelCheck &canceled = {});
// Commit a verified campaign cache without replacing a file. Returns false
// only when the caller must stage the verified bytes on the destination volume.
bool install_campaign(const std::filesystem::path &staged, const std::filesystem::path &primary,
                      const std::string &name);
// Recoverable removal, never permanent deletion. Only a fresh explicit user
// confirmation authorizes the individual operation. No destination is replaced.
bool quarantine(const Record &record, const Policy &policy, bool confirmed,
                Receipt &receipt, std::string &error);
bool restore(const Receipt &receipt, const Policy &policy, bool confirmed,
             std::string &error);
} // namespace ChimeraInstalled
