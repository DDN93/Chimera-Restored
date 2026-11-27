// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace Chimera::MapSourceIdentity {
    // Cache keys are bounded even for the maximum 31-character map code. Do not
    // let a nonzero/uninitialized trailing byte escape into string comparison.
    inline std::array<char,32> cache_key(const char *name) noexcept {
        std::array<char,32> key{};
        if(name)for(std::size_t i=0;i<key.size()-1 && name[i];++i) {
            const auto c=static_cast<unsigned char>(name[i]);
            key[i]=static_cast<char>(c>='A' && c<='Z'?c-'A'+'a':c);
        }
        return key;
    }
    constexpr bool reusable(bool same_source,std::uintmax_t cached_size,std::uintmax_t requested_size,
                            bool same_timestamp) noexcept {
        return same_source && cached_size==requested_size && same_timestamp;
    }
    // Presentation identity shared with CustomContent::inspect_header. This is
    // a snapshot of the original (possibly compressed) cache header, not the
    // rewritten decompressed header and not a map CRC/integrity bypass.
    inline std::uint64_t header_fingerprint(const void *header,std::size_t size) noexcept {
        if(!header || size!=2048)return 0;
        const auto *bytes=static_cast<const unsigned char *>(header);
        std::uint64_t hash=14695981039346656037ULL;
        for(std::size_t i=0;i<size;++i){hash^=bytes[i];hash*=1099511628211ULL;}
        return hash;
    }
}
