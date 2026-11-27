// SPDX-License-Identifier: GPL-3.0-only
// Included in draw_text.cpp inside namespace Chimera. The immutable cache is
// examined in preframe, once per map generation, never in a draw/hover call.
namespace {
    FontCategories::FontPolicy::State custom_font_policy_state;
    const char *custom_font_policy_reason="Checking map fonts";
    unsigned custom_font_policy_generation=0;
    unsigned custom_font_policy_checks=0;
    std::uint32_t custom_font_policy_tag_bytes=0;
    std::uint64_t custom_font_policy_check_us=0;
    constexpr std::size_t font_policy_max_tags=64U*1024U*1024U;
    #include "font_policy_references.inc"

    std::string policy_sha256(const void *data,std::size_t size) {
        if(size>MAXDWORD)return {};
        std::array<BYTE,32> hash{};DWORD bytes=hash.size();
        if(!CryptHashCertificate2(L"SHA256",0,nullptr,static_cast<const BYTE *>(data),
                                 static_cast<DWORD>(size),hash.data(),&bytes) || bytes!=hash.size())return {};
        std::string result(hash.size()*2,'0');constexpr char hex[]="0123456789abcdef";
        for(std::size_t i=0;i<hash.size();++i){result[2*i]=hex[hash[i]>>4];result[2*i+1]=hex[hash[i]&15];}
        return result;
    }
    bool normalize_policy_header(MapHeader &header) noexcept {
        // Chimera decompression clears this field. Both the original compressed
        // header and the uncompressed cache must authenticate to the same key.
        return FontCategories::FontPolicy::normalize_header(header);
    }
}

namespace FontCategories {
    bool custom_font_context_trusted() noexcept {
        return SettingsPanels::world_ready() && custom_font_policy_state.trusted && !custom_font_policy_state.pending;
    }
    bool custom_font_override_allowed() noexcept {
        return SettingsPanels::world_ready() && custom_font_policy_state.allowed();
    }
    bool custom_font_override_requested() noexcept {return custom_font_policy_state.requested;}
    bool custom_font_native_tag_allowed(std::uint32_t id) noexcept {return category_policy_allows_font(-1,TagID{id});}
    const char *custom_font_policy_status() noexcept {return custom_font_policy_reason;}
    CustomFontPolicySnapshot custom_font_policy_snapshot() noexcept {
        return {custom_font_policy_generation,custom_font_policy_checks,custom_font_policy_state.pending,
            custom_font_context_trusted(),custom_font_override_requested(),custom_font_override_allowed(),
            custom_font_policy_tag_bytes,custom_font_policy_check_us};
    }
    void custom_font_policy_map_changed() noexcept {
        custom_font_policy_state.new_map();custom_font_policy_checks=0;
        custom_font_policy_tag_bytes=0;custom_font_policy_check_us=0;
        custom_font_policy_reason="Checking map fonts";++custom_font_policy_generation;
        text_list.clear();
    }
    void set_custom_font_override_allowed(bool allowed) noexcept {
        if(!SettingsPanels::world_ready())return;
        custom_font_policy_state.opt_in(allowed);
        custom_font_policy_reason=custom_font_policy_state.trusted?"Verified Restored map fonts":
            custom_font_policy_state.requested?"Custom map: manual font override":"Custom map: original fonts protected";
        // No stale queued override or native-menu transform may survive a switch.
        text_list.clear();
    }
    void refresh_custom_font_policy() noexcept {
        if(!SettingsPanels::world_ready() || !custom_font_policy_state.pending)return;
        LARGE_INTEGER start{},end{},frequency{};QueryPerformanceCounter(&start);
        bool known=false;std::size_t hashed_bytes=0;
        try {
            const auto &active=get_map_header();
            if(!active.is_valid() || !std::memchr(active.name,0,sizeof(active.name)))return;
            auto *loaded=get_loaded_map(active.name);
            if(!loaded || loaded->name!=active.name)return;
            ++custom_font_policy_checks;
            MapHeader source{};
            std::ifstream file;
            if(loaded->memory_location) {
                if(!*loaded->memory_location || loaded->loaded_size<sizeof(source))throw std::runtime_error("Font-policy cache header unavailable");
                std::memcpy(&source,*loaded->memory_location,sizeof(source));
            } else {
                file.open(loaded->path,std::ios::binary);
                if(!file.read(reinterpret_cast<char *>(&source),sizeof(source)))throw std::runtime_error("Font-policy cache header unreadable");
            }
            // The map-load callback invalidates this policy before unloading.
            // Wait for SettingsPanels' completed-tick barrier and verify that
            // the immutable cache belongs to the active engine header.
            if(!normalize_policy_header(source) || std::strcmp(source.name,active.name)!=0 ||
               source.game_type!=active.game_type || source.tag_data_offset!=active.tag_data_offset ||
               source.tag_data_size!=active.tag_data_size || source.crc32!=active.crc32)throw std::runtime_error("Font-policy cache does not match active map");
            const auto header_hash=policy_sha256(&source,sizeof(source));
            const auto end_offset=std::uint64_t(source.tag_data_offset)+source.tag_data_size;
            const auto candidate=std::find_if(std::begin(font_policy_references),std::end(font_policy_references),
                [&](const auto &ref){return ref.header_sha256==header_hash && ref.name==source.name &&
                    ref.tag_offset==source.tag_data_offset && ref.tag_size==source.tag_data_size;});
            if(candidate!=std::end(font_policy_references) && source.tag_data_size &&
               source.tag_data_size<=font_policy_max_tags && end_offset<=loaded->decompressed_size) {
                std::string tags_hash;
                if(loaded->memory_location && end_offset<=loaded->loaded_size) {
                    tags_hash=policy_sha256(*loaded->memory_location+source.tag_data_offset,source.tag_data_size);
                } else if(file) {
                    std::vector<std::byte> tags(source.tag_data_size);
                    file.seekg(source.tag_data_offset,std::ios::beg);
                    if(file.read(reinterpret_cast<char *>(tags.data()),tags.size()))tags_hash=policy_sha256(tags.data(),tags.size());
                }
                hashed_bytes=source.tag_data_size;
                known=std::any_of(std::begin(font_policy_references),std::end(font_policy_references),
                    [&](const auto &ref){return FontPolicy::same_reference(ref,header_hash,tags_hash,source.name,
                        source.tag_data_offset,source.tag_data_size);});
            }
            custom_font_policy_state.identify(known);
            custom_font_policy_reason=known?"Verified Restored map fonts":"Custom map: original fonts protected";
        } catch(...) {
            custom_font_policy_state.identify(false);custom_font_policy_reason="Custom map: original fonts protected";
        }
        QueryPerformanceCounter(&end);QueryPerformanceFrequency(&frequency);
        const auto elapsed=frequency.QuadPart>0?(end.QuadPart-start.QuadPart)*1000000/frequency.QuadPart:0;
        custom_font_policy_tag_bytes=static_cast<std::uint32_t>(hashed_bytes);
        custom_font_policy_check_us=static_cast<std::uint64_t>(std::max<LONGLONG>(0,elapsed));
        try {category_font_runtime_status(std::string("FONT_POLICY generation=")+std::to_string(custom_font_policy_generation)+
            " trusted="+(known?"1":"0")+" tag_bytes="+std::to_string(hashed_bytes)+" check_us="+std::to_string(elapsed));}catch(...){}
    }
}
