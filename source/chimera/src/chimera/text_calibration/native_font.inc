// SPDX-License-Identifier: GPL-3.0-only
// Included in draw_text.cpp INSIDE namespace Chimera, after original helpers.
// Before namespace Chimera include halo_data/font.hpp, native_metrics.hpp,
// validation_cache.hpp and <tuple>. No ownership of live tag pointers escapes.

    struct NativeGlyphSnapshot {
        TextCalibration::NativeGlyph measured;
        std::int16_t width=0,height=0,origin_x=0,origin_y=0;
        std::int16_t raw_width=0,raw_height=0;
        std::uint32_t pixel_offset=0;
        bool empty_sentinel=false;
        bool measured_ink=false;
    };
    struct NativeFontSnapshot {
        std::uint32_t tag=UINT32_MAX;
        int style=0;
        double ascent=0,descent=0,leading=0;
        std::vector<TextCalibration::NativeGlyph> glyphs;
        std::vector<std::uint16_t> glyph_indices;
        std::vector<NativeGlyphSnapshot> records;
        std::vector<unsigned char> pixels;
        std::wstring sizing_sample;
        double reference_ink_height=0;
        bool sizing_reference_available=false;
    };
    struct NativeTextCacheKey {
        std::uint32_t tag;
        int style;
        std::array<double,18> tabs;
        std::wstring text;
        bool operator<(const NativeTextCacheKey &b) const noexcept {
            return std::tie(tag,style,tabs,text)<std::tie(b.tag,b.style,b.tabs,b.text);
        }
    };
    static std::map<std::pair<std::uint32_t,int>,NativeFontSnapshot> native_font_snapshots;
    static std::map<NativeTextCacheKey,std::pair<TextCalibration::NativeMetrics,std::string>> native_text_measurements;

    void clear_native_menu_metrics() noexcept {
        native_text_measurements.clear();native_font_snapshots.clear();
    }

    static bool build_native_font_snapshot(TagID requested,int style,NativeFontSnapshot &out,std::string &reason) {
        using namespace TextCalibration;
        if(style==-1)style=0; // CE menu regular/default sentinel, observed in the live FontData
        ValidationCache<32> checked;
        struct Scope { ValidationCache<32> &cache; Scope(ValidationCache<32> &c):cache(c){cache.enter();} ~Scope(){cache.leave();} } scope(checked);
        auto readable=[&](const void *p,std::size_t bytes) noexcept {
            return checked.check(reinterpret_cast<std::uintptr_t>(p),bytes,[](std::uintptr_t address) noexcept {
                MEMORY_BASIC_INFORMATION info{};
                PerfTrace::count(PerfTrace::virtual_queries);
                if(!VirtualQuery(reinterpret_cast<const void *>(address),&info,sizeof(info)) || info.State!=MEM_COMMIT ||
                   !info.Protect || (info.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return MemoryRegion{};
                auto begin=reinterpret_cast<std::uintptr_t>(info.BaseAddress);
                if(info.RegionSize>UINTPTR_MAX-begin)return MemoryRegion{};
                return MemoryRegion{begin,begin+info.RegionSize,true};
            });
        };
        auto tag_for=[&](TagID id) -> Tag * {
            auto *h=reinterpret_cast<TagDataHeader *>(get_tag_data_address());
            if(id.is_null() || !readable(h,sizeof(*h)) || h->tag_count>65535 ||
               id.index.index>=h->tag_count || !readable(h->tag_array,h->tag_count*sizeof(Tag)))return nullptr;
            auto *tag=h->tag_array+id.index.index;
            return tag->id==id && tag->primary_class==TagClassInt::TAG_CLASS_FONT?tag:nullptr;
        };
        auto *tag=tag_for(requested);
        if(!tag || !readable(tag->data,sizeof(Font))) {reason="Native font tag not loaded/readable";return false;}
        Font font;std::memcpy(&font,tag->data,sizeof(font));
        if(style<0 || style>4) {reason="Native style adapter unavailable";return false;}
        if(style) {
            auto styled=font.style_fonts[style-1].tag_id;
            // A null style reference follows the engine's regular-font fallback.
            if(!styled.is_null()) {
                tag=tag_for(styled);
                if(!tag || !readable(tag->data,sizeof(Font))) {reason="Native style font not loaded/readable";return false;}
                std::memcpy(&font,tag->data,sizeof(font));
            }
        }
        if(font.ascending_height<=0 || font.ascending_height>512 || font.descending_height<0 || font.descending_height>512 ||
           font.leading_height<0 || font.leading_height>512 || !font.characters.count || font.characters.count>32767 ||
           font.character_tables.count>256 || font.pixels.size>8*1024*1024 ||
           !readable(font.characters.address,font.characters.count*sizeof(FontCharacter)) ||
           !font.character_tables.count || !readable(font.character_tables.address,font.character_tables.count*sizeof(FontCharacterTablesEntry))) {
            reason="Native font block dimensions/metrics invalid";return false;
        }
        if(font.pixels.size && !readable(font.pixels.address,font.pixels.size)) {reason="Native font pixels unavailable";return false;}
        auto *chars=reinterpret_cast<const FontCharacter *>(font.characters.address);
        out.records.reserve(font.characters.count);
        if(font.pixels.size) {
            auto *begin=reinterpret_cast<const unsigned char *>(font.pixels.address);
            out.pixels.assign(begin,begin+font.pixels.size);
        }
        for(std::size_t i=0;i<font.characters.count;++i) {
            FontCharacter c;std::memcpy(&c,chars+i,sizeof(c));
            if(c.bitmap_height<0 || c.bitmap_height>512 || c.bitmap_width < -512 || c.bitmap_width>512 ||
               (c.bitmap_width<0 && c.bitmap_height!=0) ||
               std::abs(int(c.bitmap_origin.x))>1024 || std::abs(int(c.bitmap_origin.y))>1024 || std::abs(int(c.character_width))>1024) {
                reason="Native glyph dimensions invalid";return false;
            }
            NativeGlyphSnapshot record;record.measured.codepoint=c.character;record.measured.advance=c.character_width;
            const bool empty=c.bitmap_height==0 || c.bitmap_width==0;
            const std::size_t bytes=empty?0:std::size_t(c.bitmap_width)*c.bitmap_height;
            if(bytes && (c.pixels_offset>font.pixels.size || bytes>font.pixels.size-c.pixels_offset)) {reason="Native glyph pixels outside block";return false;}
            record.raw_width=c.bitmap_width;record.raw_height=c.bitmap_height;
            record.empty_sentinel=c.bitmap_width<0 && c.bitmap_height==0;
            record.width=empty?0:c.bitmap_width;record.height=empty?0:c.bitmap_height;
            record.origin_x=c.bitmap_origin.x;record.origin_y=c.bitmap_origin.y;record.pixel_offset=c.pixels_offset;
            out.records.push_back(record);
        }
        auto *pages=reinterpret_cast<const FontCharacterTablesEntry *>(font.character_tables.address);
        out.glyphs.reserve(out.records.size());out.glyph_indices.reserve(out.records.size());
        for(std::size_t high=0;high<font.character_tables.count;++high) {
            const auto table=pages[high].table;
            if(!table.count)continue;
            if(table.count!=256 || !readable(table.address,table.count*sizeof(FontCharacterTableEntry))) {reason="Native character page invalid";return false;}
            auto *indices=reinterpret_cast<const FontCharacterTableEntry *>(table.address);
            for(std::size_t low=0;low<256;++low) {
                auto index=indices[low].character_index;
                if(index==0xffff)continue;
                if(index>=out.records.size()) {reason="Native character index outside glyph block";return false;}
                auto glyph=out.records[index].measured;glyph.codepoint=static_cast<std::uint16_t>(high*256+low);
                out.glyphs.push_back(glyph);out.glyph_indices.push_back(index);
            }
        }
        if(out.glyphs.empty()) {reason="Native font has no resolved glyphs";return false;}
        out.ascent=font.ascending_height;out.descent=font.descending_height;out.leading=font.leading_height;
        auto contains=[&](wchar_t c) {
            auto found=std::lower_bound(out.glyphs.begin(),out.glyphs.end(),c,
                [](const NativeGlyph &g,wchar_t value){return g.codepoint<value;});
            if(found==out.glyphs.end() || found->codepoint!=c)return false;
            auto &record=out.records[out.glyph_indices[static_cast<std::size_t>(found-out.glyphs.begin())]];
            return record.width>0 && record.height>0;
        };
        // Font-level reference, never selected from the current ON/OFF/name.
        for(const auto *sample:{L"Hgj\u00c9",L"Hgj",L"\u56fd\u8a9e",L"\u4e2d\u6587",L"\ud55c\uae00",L"Hnm"}) {
            bool covered=true;for(const auto *c=sample;*c;++c)covered&=contains(*c);
            if(covered) {out.sizing_sample=sample;break;}
        }
        if(out.sizing_sample.empty()) for(const auto &glyph:out.glyphs) {
            if(glyph.codepoint>32 && glyph.codepoint<0xe000 && contains(glyph.codepoint)) {
                out.sizing_sample+=static_cast<wchar_t>(glyph.codepoint);
                if(out.sizing_sample.size()==3)break;
            }
        }
        // A CJK font usually also contains Latin. Fit a stable mixed-script
        // representative so a Latin-only sample cannot dictate CJK proportions.
        // Prefer two Han and (where covered) two Hangul before further Han.
        unsigned appended=0;
        for(auto c:std::wstring(L"\u65e5\u4e2d\ud55c\uae00\u8a9e\u6587\u570b")) {
            if(out.sizing_sample.find(c)==std::wstring::npos && contains(c)) {
                out.sizing_sample+=c;if(++appended==4)break;
            }
        }
        out.reference_ink_height=out.ascent+out.descent; // explicit fallback if sample unavailable
        out.tag=tag->id.whole_id;out.style=style;return true;
    }

    static bool resolve_native_used_ink(NativeFontSnapshot &font,const std::wstring &text,std::string &reason) {
        // A large custom font must not produce an unbounded first-draw scan.
        // Completed glyph crops remain owned/cached if a later glyph exhausts
        // the budget, allowing bounded progress without guessing its ink.
        std::size_t pixel_budget=128*1024;
        for(auto c:text) {
            if(c<32 || static_cast<std::uint32_t>(c)>0xffff)continue;
            auto found=std::lower_bound(font.glyphs.begin(),font.glyphs.end(),c,
                [](const TextCalibration::NativeGlyph &g,wchar_t value){return g.codepoint<value;});
            if(found==font.glyphs.end() || found->codepoint!=c)continue;
            const auto mapped=static_cast<std::size_t>(found-font.glyphs.begin());
            auto &record=font.records[font.glyph_indices[mapped]];
            if(!record.measured_ink) {
                const std::size_t bytes=std::size_t(record.width)*record.height;
                if(bytes>pixel_budget) {reason="Native glyph pixel-scan budget exhausted";return false;}
                pixel_budget-=bytes;
                // Invader generator: origin.x=-bitmap_left, origin.y=bitmap_top.
                if(!TextCalibration::native_bitmap_ink(font.pixels,record.pixel_offset,record.width,record.height,
                     record.origin_x,record.origin_y,record.measured.ink,record.measured.ink_present)) {
                    reason="Native glyph bitmap bounds invalid";return false;
                }
                record.measured_ink=true;
            }
            found->ink=record.measured.ink;found->ink_present=record.measured.ink_present;
        }
        return true;
    }

    bool native_menu_metrics(const std::wstring &text,const std::variant<TagID,GenericFont> &font,
                             TextCalibration::NativeMetrics &out,std::string &reason) noexcept {
        using namespace TextCalibration;
        PerfTrace::Scope native_scope(PerfTrace::native_measure);
        out={};
        try {
            auto &fd=get_current_font_data();
            // The draw wrapper may map fd.font to a replacement GenericFont;
            // the original tag/state is authoritative for the reference.
            const TagID original=fd.font.is_null()?get_generic_font_if_generic(font):fd.font;
            std::array<double,18> tabs{};
            for(std::size_t i=0;i<tabs.size();++i)tabs[i]=fd.tabs[i];
            NativeTextCacheKey key{original.whole_id,fd.style,tabs,text};
            if(auto found=native_text_measurements.find(key);found!=native_text_measurements.end()) {
                PerfTrace::count(PerfTrace::native_hits);
                out=found->second.first;reason=found->second.second;return out.valid;
            }
            PerfTrace::count(PerfTrace::native_misses);
            const auto font_key=std::make_pair(original.whole_id,int(fd.style));
            auto found=native_font_snapshots.find(font_key);
            if(found==native_font_snapshots.end()) {
                NativeFontSnapshot snapshot;
                if(!build_native_font_snapshot(original,fd.style,snapshot,reason))return false;
                std::size_t owned_pixels=snapshot.pixels.size();
                for(const auto &entry:native_font_snapshots)owned_pixels+=entry.second.pixels.size();
                if(native_font_snapshots.size()>=16 || owned_pixels>64*1024*1024)clear_native_menu_metrics();
                found=native_font_snapshots.emplace(font_key,std::move(snapshot)).first;
            }
            auto &snapshot=found->second;
            if(!resolve_native_used_ink(snapshot,snapshot.sizing_sample+text,reason))return false;
            if(!snapshot.sizing_reference_available && !snapshot.sizing_sample.empty()) {
                NativeMetrics sizing;std::u16string sample;
                for(auto c:snapshot.sizing_sample)sample+=static_cast<char16_t>(c);
                std::string sizing_reason;std::array<double,18> no_tabs{};
                if(measure_native_text(sample,{snapshot.ascent,snapshot.descent,snapshot.leading,snapshot.glyphs},no_tabs,sizing,sizing_reason) && !sizing.empty_ink) {
                    snapshot.reference_ink_height=sizing.metrics.ink.bottom-sizing.metrics.ink.top;
                    snapshot.sizing_reference_available=true;
                }
            }
            std::u16string utf16;utf16.reserve(text.size());
            for(auto c:text) {
                if(static_cast<std::uint32_t>(c)>0xffff) {reason="Native UTF-16 code unit exceeds BMP";return false;}
                utf16.push_back(static_cast<char16_t>(c));
            }
            if(!measure_native_text(utf16,{snapshot.ascent,snapshot.descent,snapshot.leading,snapshot.glyphs},tabs,out,reason))return false;
            out.font_tag=snapshot.tag;out.style=snapshot.style;
            out.reference_ink_height=snapshot.reference_ink_height;
            out.sizing_reference_available=snapshot.sizing_reference_available;
            for(auto c:snapshot.sizing_sample)out.sizing_sample+=static_cast<char16_t>(c);
            if(native_text_measurements.size()>=1024)native_text_measurements.clear();
            native_text_measurements.emplace(std::move(key),std::make_pair(out,reason));return true;
        } catch(...) {out={};return false;}
    }
