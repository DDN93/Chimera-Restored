// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <cstring>
#include <string_view>

namespace Chimera::FontCategories {
    // Unknown maps keep their own fonts. An explicit opt-in is scoped to the
    // currently loaded map and is intentionally never written to the user's INI.
    bool custom_font_context_trusted() noexcept;
    bool custom_font_override_allowed() noexcept;
    bool custom_font_override_requested() noexcept;
    void set_custom_font_override_allowed(bool allowed) noexcept;
    const char *custom_font_policy_status() noexcept;
    bool custom_font_native_tag_allowed(std::uint32_t font_id) noexcept;
    struct CustomFontPolicySnapshot {
        unsigned generation=0,checks=0;
        bool pending=true,context_trusted=false,override_requested=false,override_allowed=false;
        std::uint32_t tag_bytes=0;
        std::uint64_t check_microseconds=0;
    };
    CustomFontPolicySnapshot custom_font_policy_snapshot() noexcept;

    // Preframe/load integration only. Never call refresh from a text draw or
    // hover: hashing the immutable cache's tag region is done once per load.
    void refresh_custom_font_policy() noexcept;
    void custom_font_policy_map_changed() noexcept;

    namespace FontPolicy {
        template<class Header> bool normalize_header(Header &header) noexcept {
            if(header.head!=Header::HEAD_LITERAL || header.foot!=Header::FOOT_LITERAL ||
               !std::memchr(header.name,0,sizeof(header.name)))return false;
            const auto engine=static_cast<std::uint32_t>(header.engine_type);
            if(engine!=0x261U && engine!=0x861a0261U)return false;
            header.engine_type=static_cast<decltype(header.engine_type)>(0x261U);
            header.file_size=0;
            return true;
        }
        struct State {
            bool pending = true;
            bool trusted = false;
            bool requested = false;
            void new_map() noexcept { pending=true;trusted=false;requested=false; }
            void identify(bool known) noexcept { pending=false;trusted=known; }
            bool allowed() const noexcept { return !pending && (trusted || requested); }
            void opt_in(bool value) noexcept { requested=!pending && !trusted && value; }
        };
        // A known map still requires the original per-font signature. Opt-in
        // permits a user's manual category settings in an unknown context.
        constexpr bool font_allowed(bool context_trusted,bool opt_in,bool native_signature_known,
                                    bool own_panel_or_console=false) noexcept {
            return own_panel_or_console || opt_in || (context_trusted && native_signature_known);
        }
        struct Reference {
            std::string_view header_sha256;
            std::string_view tag_sha256;
            std::string_view name;
            unsigned tag_offset;
            unsigned tag_size;
        };
        constexpr bool same_reference(const Reference &reference,std::string_view header,std::string_view tags,
                                      std::string_view name,unsigned offset,unsigned size) noexcept {
            return reference.header_sha256==header && reference.tag_sha256==tags &&
                   reference.name==name && reference.tag_offset==offset && reference.tag_size==size;
        }
    }
}
