// SPDX-License-Identifier: GPL-3.0-only
// Internal renderer integration fragment. Included once by output/draw_text.cpp
// INSIDE namespace Chimera, after the original font/measurement helpers. This
// deliberately shares Chimera's private D3DX font/device state without adding a
// public plugin ABI or copying ownership of the original fonts. See render.hpp
// for the narrow interface consumed by runtime.cpp.

    // These resources are used only by explicitly classified original menu
    // draws. They never replace Chimera's shared fonts or queued Text objects.
    struct CalibrationFontResource {
        std::string key;
        LPD3DXFONT font = nullptr;
    };
    static std::vector<CalibrationFontResource> calibration_fonts;
    struct CalibrationMeasurement { double scale; TextCalibration::InkMetrics metrics; };
    static std::map<std::pair<LPD3DXFONT,std::wstring>, CalibrationMeasurement> calibration_measurements;
    // Automatic explicit-line blocks have a separate pitch-aware cache. The
    // existing single-line lookup/key/counters remain unchanged.
    struct CalibrationMultilineMeasurement {
        double scale=0;TextCalibration::InkMetrics metrics;
        std::vector<TextCalibration::NativeLine> lines;
    };
    using CalibrationMultilineKey=std::tuple<LPD3DXFONT,std::wstring,double>;
    static std::map<CalibrationMultilineKey,CalibrationMultilineMeasurement> calibration_multiline_measurements;
    static std::map<CalibrationMultilineKey,double> calibration_multiline_failed;
    static void clear_calibration_multiline_measurements() noexcept {
        calibration_multiline_measurements.clear();calibration_multiline_failed.clear();
    }
    static std::map<std::string,int> calibration_native_heights;
    static std::set<std::string> calibration_failed_variants;
    static std::map<std::pair<LPD3DXFONT,std::wstring>,double> calibration_failed_measurements;
    static std::map<std::pair<LPD3DXFONT,double>,std::string> calibration_identities;
    struct CalibrationCellFit {
        std::wstring displayed;TextCalibration::InkMetrics metrics;
        TextCalibration::ReferenceLayoutResult layout;bool valid=false,truncated=false;
        std::size_t retained=0;std::string reason;
    };
    static std::map<std::pair<std::string,std::wstring>,CalibrationCellFit> calibration_cell_fits;
    static std::size_t calibration_cell_fit_units=0;
    static void clear_calibration_cell_fits() noexcept {calibration_cell_fits.clear();calibration_cell_fit_units=0;}
    static LPD3DXSPRITE calibration_sprite=nullptr;
    static IDirect3DStateBlock9 *calibration_state=nullptr;

    static void clear_calibration_fonts() noexcept {
        for(auto &entry : calibration_fonts) {
            if(entry.font) entry.font->Release();
        }
        calibration_fonts.clear(); clear_native_menu_metrics();clear_calibration_cell_fits();
        calibration_identities.clear();calibration_failed_variants.clear();calibration_failed_measurements.clear();
        calibration_measurements.clear();clear_calibration_multiline_measurements(); calibration_native_heights.clear();
        if(calibration_sprite) { calibration_sprite->Release(); calibration_sprite=nullptr; }
        if(calibration_state) { calibration_state->Release(); calibration_state=nullptr; }
    }

    static std::string calibration_effective_face(LPD3DXFONT font, const D3DXFONT_DESCA &description) {
        char face[LF_FACESIZE] = {};
        auto dc = font->GetDC();
        if(dc && GetTextFaceA(dc, LF_FACESIZE, face) > 0 && face[0]) {
            return face;
        }
        // Be explicit if Windows does not disclose the resolved face.
        return std::string("requested:") + description.FaceName;
    }

    static std::string calibration_identity(LPD3DXFONT font, double scale) {
        const auto key=std::make_pair(font,scale);
        if(auto it=calibration_identities.find(key);it!=calibration_identities.end())return it->second;
        D3DXFONT_DESCA description{};
        TEXTMETRICA metrics{};
        if(!font || FAILED(font->GetDescA(&description)) || !font->GetTextMetricsA(&metrics) || scale <= 0.0) {
            return "unavailable";
        }
        std::ostringstream identity;
        identity.imbue(std::locale::classic());
        // Font size is quantized to a tenth of a virtual pixel. Resolution and
        // aspect context are separately managed by the profile store.
        identity << calibration_effective_face(font, description) << ':'
                 << std::fixed << std::setprecision(0) << std::abs(description.Height) / scale
                 << ':' << metrics.tmWeight << ':' << static_cast<unsigned>(metrics.tmItalic);
        if(calibration_identities.size()>=128)calibration_identities.clear();
        calibration_identities[key]=identity.str();return identity.str();
    }

    std::string calibration_font_identity(const std::variant<TagID, GenericFont> &font) {
        PerfTrace::Scope perf_scope(PerfTrace::font_identity);
        auto resolution = get_resolution();
        auto *override_font = get_override_font(font);
        std::string identity;
        if(auto *generic = std::get_if<GenericFont>(&font)) {
            identity = "generic:" + std::to_string(static_cast<int>(*generic));
        }
        else {
            auto *tag = get_tag(std::get<TagID>(font));
            identity = std::string("tag:") + (tag && tag->path ? tag->path : "unknown");
        }
        return identity + ':' + calibration_identity(override_font, resolution.height / 480.0);
    }

    static void calibration_legacy_offsets(LPD3DXFONT font, std::pair<int, int> &offset, std::pair<int, int> &shadow) {
        if(font == system_font_override) {
            offset = system_font_offset; shadow = system_font_shadow;
        }
        else if(font == small_font_override) {
            offset = small_font_offset; shadow = small_font_shadow;
        }
        else if(font == large_font_override) {
            offset = large_font_offset; shadow = large_font_shadow;
        }
        else if(font == smaller_font_override) {
            offset = smaller_font_offset; shadow = smaller_font_shadow;
        }
        else if(font == ticker_font_override) {
            offset = ticker_font_offset; shadow = ticker_font_shadow;
        }
        else if(font == console_font_override) {
            offset = console_font_offset; shadow = console_font_shadow;
        }
        else {
            for(auto &custom : map_custom_overrides) {
                if(custom.override == font) {
                    offset = custom.offset; shadow = custom.shadow;
                    break;
                }
            }
        }
    }

    static LPD3DXFONT calibration_font_variant(LPD3DXFONT original, const D3DXFONT_DESCA &base,
                                             const TextCalibration::Adjustment &adjustment,
                                             int requested_height) {
        D3DXFONT_DESCA description = base;
        description.Height = base.Height < 0 ? -requested_height : requested_height;
        if(base.Width && base.Height) {
            description.Width = std::max(1, static_cast<int>(std::lround(base.Width *
                static_cast<double>(requested_height) / std::abs(base.Height))));
        }
        if(adjustment.weight) description.Weight = static_cast<UINT>(adjustment.weight);
        if(!adjustment.family.empty()) {
            if(adjustment.family.size() >= LF_FACESIZE) return nullptr;
            std::memset(description.FaceName, 0, sizeof(description.FaceName));
            std::memcpy(description.FaceName, adjustment.family.data(), adjustment.family.size());
        }
        if(description.Height == base.Height && description.Weight == base.Weight &&
           description.Width == base.Width && std::strcmp(description.FaceName, base.FaceName) == 0) {
            if(!adjustment.family.empty()) {
                char actual[LF_FACESIZE]{};
                if(!GetTextFaceA(original->GetDC(),LF_FACESIZE,actual) || _stricmp(actual,adjustment.family.c_str())) return nullptr;
            }
            return original;
        }
        std::ostringstream cache_key;
        cache_key.imbue(std::locale::classic());
        cache_key << description.FaceName << ':' << description.Height << ':' << description.Width
                  << ':' << description.Weight << ':' << description.MipLevels << ':' << description.Italic
                  << ':' << static_cast<unsigned>(description.CharSet)
                  << ':' << static_cast<unsigned>(description.OutputPrecision)
                  << ':' << static_cast<unsigned>(description.Quality)
                  << ':' << static_cast<unsigned>(description.PitchAndFamily);
        auto key = cache_key.str();
        for(auto &entry : calibration_fonts) {
            if(entry.key == key) return entry.font;
        }
        if(calibration_failed_variants.count(key))return nullptr;
        auto failure=[&](){if(calibration_failed_variants.size()<256)calibration_failed_variants.insert(key);};
        LPD3DXFONT created = nullptr; PerfTrace::count(PerfTrace::font_creates);
        if(FAILED(D3DXCreateFontA(dev, description.Height, description.Width, description.Weight,
                                description.MipLevels, description.Italic, description.CharSet,
                                description.OutputPrecision, description.Quality,
                                description.PitchAndFamily, description.FaceName, &created)) || !created) {
            failure();return nullptr;
        }
        if(!adjustment.family.empty()) {
            char actual[LF_FACESIZE]{};
            if(!GetTextFaceA(created->GetDC(),LF_FACESIZE,actual) || _stricmp(actual,adjustment.family.c_str())) {
                created->Release();failure(); return nullptr;
            }
        }
        // Immediate draws hold no pointer after this call. FIFO eviction cannot
        // invalidate an original shared font or a queued engine text object.
        if(calibration_fonts.size() >= 64) {
            calibration_measurements.clear();clear_calibration_multiline_measurements(); calibration_native_heights.clear();clear_calibration_cell_fits();
            calibration_identities.clear();calibration_failed_variants.clear();calibration_failed_measurements.clear();
            calibration_fonts.front().font->Release();
            calibration_fonts.erase(calibration_fonts.begin());
        }
        try {
            calibration_fonts.push_back({std::move(key), created});
        }
        catch(...) {
            created->Release();
            throw;
        }
        return created;
    }

    static bool calibration_measure(LPD3DXFONT font, const std::wstring &text, double scale,
                                    TextCalibration::InkMetrics &metrics) {
        PerfTrace::Scope perf_scope(PerfTrace::measure);
        const auto key=std::make_pair(font,text);
        if(auto it=calibration_failed_measurements.find(key);it!=calibration_failed_measurements.end()&&it->second==scale)return false;
        auto failed=[&](){if(calibration_failed_measurements.size()>=2048)calibration_failed_measurements.clear();calibration_failed_measurements[key]=scale;return false;};
        const auto cached=calibration_measurements.find(key);
        if(cached!=calibration_measurements.end() && cached->second.scale==scale) { PerfTrace::count(PerfTrace::measure_hits); metrics=cached->second.metrics; return true; }
        PerfTrace::count(PerfTrace::measure_misses);
        TEXTMETRICW tm{}; RECT rect{0,0,32767,32767};
        if(!font || !font->GetTextMetricsW(&tm) || tm.tmHeight<=0 || scale<=0) return failed();
        const auto dc=font->GetDC();
        std::vector<WORD> glyphs(text.size());
        if(!dc || GetGlyphIndicesW(dc,text.data(),static_cast<int>(text.size()),glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS)==GDI_ERROR) return failed();
        const bool multiline=text.find(L'\n')!=std::wstring::npos;
        for(std::size_t i=0;i<glyphs.size();++i) if(text[i]!=L'\n' && glyphs[i]==0xffff) return failed();
        // Do not reintroduce DT_NOPREFIX: native D3DX9 rejects it.
        if(font->DrawTextW(nullptr,text.data(),static_cast<int>(text.size()),&rect,DT_CALCRECT|(multiline?0:DT_SINGLELINE),0xffffffff)<=0) return failed();
        MAT2 transform{}; transform.eM11.value=transform.eM22.value=1;
        TextCalibration::Rect ink{1e9,1e9,-1e9,-1e9};
        std::size_t line_start=0;unsigned line=0;double max_advance=0;
        for(std::size_t i=0;i<=text.size();++i) {
            SIZE prefix{};
            if(i>line_start && !GetTextExtentPoint32W(dc,text.data()+line_start,static_cast<int>(i-line_start),&prefix)) return failed();
            if(i==text.size() || text[i]==L'\n') { max_advance=std::max(max_advance,double(prefix.cx));line_start=i+1;++line;continue; }
            GLYPHMETRICS gm{};
            if(GetGlyphOutlineW(dc,glyphs[i],GGO_METRICS|GGO_GLYPH_INDEX,&gm,0,nullptr,&transform)==GDI_ERROR) return failed();
            if(!gm.gmBlackBoxX || !gm.gmBlackBoxY) continue;
            double x=prefix.cx+gm.gmptGlyphOrigin.x, y=line*tm.tmHeight+tm.tmAscent-gm.gmptGlyphOrigin.y;
            ink.left=std::min(ink.left,x); ink.top=std::min(ink.top,y);
            ink.right=std::max(ink.right,x+gm.gmBlackBoxX); ink.bottom=std::max(ink.bottom,y+gm.gmBlackBoxY);
        }
        if(ink.right<ink.left) ink={0,0,std::max(1.0,max_advance),double(tm.tmHeight)};
        metrics.line={max_advance/scale,double(tm.tmAscent)/scale,double(std::max(0L,rect.bottom-tm.tmAscent))/scale,double(tm.tmExternalLeading)/scale};
        metrics.ink={ink.left/scale,ink.top/scale,ink.right/scale,ink.bottom/scale};
        if(calibration_measurements.size()>=2048) calibration_measurements.clear();
        calibration_measurements[key]={scale,metrics};
        return TextCalibration::usable(metrics.ink);
    }

    static bool calibration_measure_multiline(LPD3DXFONT font,const std::wstring &text,double scale,double pitch,
            TextCalibration::InkMetrics &metrics,std::vector<TextCalibration::NativeLine> &lines) {
        PerfTrace::Scope perf_scope(PerfTrace::measure);
        if(!font||!std::isfinite(scale)||scale<=0||!std::isfinite(pitch)||pitch<=0||pitch>1024||text.empty()||text.size()>1024)return false;
        const auto key=std::make_tuple(font,text,pitch);
        if(auto it=calibration_multiline_failed.find(key);it!=calibration_multiline_failed.end()&&it->second==scale)return false;
        auto failed=[&](){if(calibration_multiline_failed.size()>=256)calibration_multiline_failed.clear();calibration_multiline_failed[key]=scale;return false;};
        if(auto it=calibration_multiline_measurements.find(key);it!=calibration_multiline_measurements.end()&&it->second.scale==scale) {
            PerfTrace::count(PerfTrace::measure_hits);metrics=it->second.metrics;lines=it->second.lines;return true;
        }
        PerfTrace::count(PerfTrace::measure_misses);
        TEXTMETRICW tm{};if(!font->GetTextMetricsW(&tm)||tm.tmHeight<=0||tm.tmAscent<=0)return failed();
        CalibrationMultilineMeasurement entry;entry.scale=scale;
        TextCalibration::Rect ink{1e9,1e9,-1e9,-1e9};double width=0;
        std::size_t start=0;unsigned index=0;
        for(;;) {
            const auto end=text.find(L'\n',start);const auto stop=end==std::wstring::npos?text.size():end;
            TextCalibration::NativeLine line;
            line.metrics.line={0,double(tm.tmAscent)/scale,double(tm.tmHeight-tm.tmAscent)/scale,double(tm.tmExternalLeading)/scale};
            if(stop>start) {
                const auto value=text.substr(start,stop-start);
                if(!calibration_measure(font,value,scale,line.metrics))return failed();
                // The legacy measure synthesizes a cell for space-only text.
                // Explicit empty-ink lines must advance pitch without becoming
                // a visible rectangle. Query only on this multiline cache miss.
                auto dc=font->GetDC();std::vector<WORD> glyphs(value.size());
                if(!dc||GetGlyphIndicesW(dc,value.data(),static_cast<int>(value.size()),glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS)==GDI_ERROR)return failed();
                MAT2 transform{};transform.eM11.value=transform.eM22.value=1;
                line.empty_ink=true;line.glyph_count=value.size();
                for(auto glyph:glyphs) {
                    GLYPHMETRICS gm{};
                    if(glyph==0xffff||GetGlyphOutlineW(dc,glyph,GGO_METRICS|GGO_GLYPH_INDEX,&gm,0,nullptr,&transform)==GDI_ERROR)return failed();
                    if(gm.gmBlackBoxX&&gm.gmBlackBoxY){line.empty_ink=false;break;}
                }
                if(line.empty_ink)line.metrics.ink={};
                if(!line.empty_ink) {
                    const auto placed=TextCalibration::translate(line.metrics.ink,0,index*pitch);
                    ink.left=std::min(ink.left,placed.left);ink.top=std::min(ink.top,placed.top);
                    ink.right=std::max(ink.right,placed.right);ink.bottom=std::max(ink.bottom,placed.bottom);
                }
                width=std::max(width,line.metrics.line.width);
            }
            entry.lines.push_back(line);++index;
            if(index>128)return failed();
            if(end==std::wstring::npos)break;
            start=end+1;
        }
        if(!TextCalibration::usable(ink))return failed();
        entry.metrics.line={width,double(tm.tmAscent)/scale,(index-1)*pitch+double(tm.tmHeight-tm.tmAscent)/scale,double(tm.tmExternalLeading)/scale};
        entry.metrics.ink=ink;
        if(calibration_multiline_measurements.size()>=256)calibration_multiline_measurements.clear();
        metrics=entry.metrics;lines=entry.lines;calibration_multiline_measurements[key]=std::move(entry);return true;
    }

    // Fixed font-level sample: changing an ON/OFF value cannot resize its group.
    static int calibration_reference_height(LPD3DXFONT original,const D3DXFONT_DESCA &base,
            const TextCalibration::Adjustment &a,const TextCalibration::NativeMetrics &native,double scale) {
        std::ostringstream id; id.imbue(std::locale::classic());
        id<<original<<':'<<base.Height<<':'<<base.Weight<<':'<<a.family<<':'<<a.weight<<':'<<native.font_tag<<':'<<native.style<<':'<<scale;
        if(auto it=calibration_native_heights.find(id.str());it!=calibration_native_heights.end())return it->second;
        std::wstring sample;for(auto c:native.sizing_sample)sample+=static_cast<wchar_t>(c);
        TextCalibration::InkMetrics m;
        double target_ink=native.reference_ink_height;
        // Measure the same fixed sample using the existing shared override,
        // before applying a manual family/weight. The configured reference is a
        // ceiling when native bitmap ink is larger. No per-text, per-language
        // offset or hover-dependent size enters the group target.
        if(native.sizing_reference_available && !sample.empty() &&
           calibration_measure(original,sample,scale,m)) {
            target_ink=TextCalibration::reference_ink_target(target_ink,m.ink.bottom-m.ink.top);
        }
        auto *font=calibration_font_variant(original,base,a,std::abs(base.Height));
        int height=std::abs(base.Height);
        if(native.sizing_reference_available && !sample.empty() && font && calibration_measure(font,sample,scale,m)) {
            height=static_cast<int>(std::lround(height*target_ink/(m.ink.bottom-m.ink.top)));
        } else if(font && calibration_measure(font,L"Hg",scale,m)) {
            height=static_cast<int>(std::lround(height*native.line_height/(m.line.ascent+m.line.descent)));
        }
        height=std::clamp(height,4,2048);
        int best=height;double error=1e9;
        if(native.sizing_reference_available && !sample.empty())for(int h=std::max(4,height-2);h<=std::min(2048,height+2);++h) {
            auto *candidate=calibration_font_variant(original,base,a,h);
            if(candidate && calibration_measure(candidate,sample,scale,m)) {
                const double e=std::abs(m.ink.bottom-m.ink.top-target_ink);
                if(e<error || (e==error && std::abs(h-height)<std::abs(best-height))) {error=e;best=h;}
            }
        }
        if(calibration_native_heights.size()>=256)calibration_native_heights.clear();
        calibration_native_heights[id.str()]=best;return best;
    }

    static D3DCOLOR calibration_color(const ColorARGB &color) noexcept {
        auto channel = [](float c) { return static_cast<int>(std::clamp(c, 0.0F, 1.0F) * 255.0F); };
        return D3DCOLOR_ARGB(channel(color.alpha), channel(color.red), channel(color.green), channel(color.blue));
    }

    bool draw_calibrated_menu_text(const std::wstring &text, const TextCalibration::Rect &bounds,
                                  const ColorARGB &color, const std::variant<TagID, GenericFont> &font,
                                  FontAlignment alignment, bool automatic, bool center_vertical,
                                  const TextCalibration::Adjustment &adjustment,
                                  TextCalibrationRenderInfo &info, const TextCalibration::Rect &native_bounds,
                                  const TextCalibration::Rect &dispatch_clip, bool dispatch_clip_verified,
                                  const TextCalibration::ServerCellRoleProof &dynamic_proof, unsigned generation,
                                  bool capture_line_proof, const TextCalibration::Rect &label_component,
                                  bool exact_leaf_label_proof) noexcept {
        PerfTrace::Scope perf_scope(PerfTrace::render);
        try {
            using namespace TextCalibration;
            info={}; info.container=bounds;info.native_bounds=native_bounds;
            std::wstring displayed;
            for(std::size_t i=0;i<text.size();++i) {
                auto c=text[i];
                if(c==L'|' && i+1<text.size()) {
                    const auto next=text[i+1];
                    if(next==L'n') {++i;c=L'\n';}
                    else if(next==L't' || next==L'r' || next==L'l' || next==L'c') {
                        info.reason="Original: mixed icon/tab/alignment run adapter incomplete";return false;
                    }
                }
                if(c==L'\r') {if(i+1<text.size()&&text[i+1]==L'\n')++i;c=L'\n';}
                if((c<32&&c!=L'\n') || (c>=0xe000&&c<=0xf8ff)) {info.reason="Original: icon/control run adapter incomplete";return false;}
                displayed+=c;
            }
            const bool multiline=displayed.find(L'\n')!=std::wstring::npos;
            const double scale=get_resolution().height/480.0;
            if(!dev || scale<=0 || !usable(bounds)) { info.reason="Original: invalid device/geometry"; return false; }
            NativeMetrics native;std::string native_reason;
            info.native_available=native_menu_metrics(text,font,native,native_reason) && !native.empty_ink;
            if(automatic && !info.native_available) {info.reason="Original: "+native_reason;return false;}
            const bool native_multiline=automatic&&multiline;
            std::vector<NativeLine> replacement_lines;
            if(native_multiline) {
                if(native.explicit_lines.size()<2 || native.explicit_lines.size()!=native.lines || native.line_height<=0) {
                    info.reason="Original: explicit native line metrics unavailable";return false;
                }
                info.native_line_pitch=native.line_height;info.explicit_line_count=native.lines;
            }
            auto measure_selected=[&](LPD3DXFONT selected,InkMetrics &measured) {
                return native_multiline?calibration_measure_multiline(selected,displayed,scale,native.line_height,measured,replacement_lines):
                                        calibration_measure(selected,displayed,scale,measured);
            };
            auto *original=get_override_font(font);
            D3DXFONT_DESCA base{};
            if(!original || FAILED(original->GetDescA(&base)) || !base.Height || std::abs(base.Height)>4096) {
                info.reason="Original: measurable override font required";return false;
            }
            auto a=adjustment;
            if(!(a.mask&X))a.dx=0;
            if(!(a.mask&Y))a.dy=0;
            if(!(a.mask&SIZE))a.size_scale=1;
            if(!(a.mask&FAMILY))a.family.clear();
            if(!(a.mask&WEIGHT))a.weight=0;
            int height=std::abs(base.Height);
            // Old v2 SIZE profiles continue to mean configured override scale.
            if(automatic && !(a.mask&SIZE))height=calibration_reference_height(original,base,a,native,scale);
            else if((a.mask&SIZE) && a.native_scale && info.native_available)height=calibration_reference_height(original,base,a,native,scale);
            if(a.mask&SIZE)height=std::clamp(static_cast<int>(std::lround(height*a.size_scale)),1,4096);
            auto *chosen=calibration_font_variant(original,base,a,height);
            InkMetrics metrics;bool font_fallback=false;
            if(!chosen || !measure_selected(chosen,metrics)) {
                if(a.mask&FAMILY) {info.reason="Missing requested font/glyph; manual choice preserved";return false;}
                const auto lang=loaded_ui_language();
                const std::vector<std::string> candidates=lang=="ja"?std::vector<std::string>{"Yu Gothic","Meiryo","MS Gothic","Noto Sans CJK JP"}:
                    lang=="ko"?std::vector<std::string>{"Malgun Gothic","Gulim","Noto Sans CJK KR"}:
                    lang=="zh"?std::vector<std::string>{"Microsoft JhengHei","PMingLiU","MingLiU","Noto Sans CJK TC"}:std::vector<std::string>{"Arial","Tahoma"};
                chosen=nullptr;
                for(const auto &face:candidates) {
                    a.family=face;
                    if(automatic && !(a.mask&SIZE))height=calibration_reference_height(original,base,a,native,scale);
                    auto *candidate=calibration_font_variant(original,base,a,height);
                    if(candidate && measure_selected(candidate,metrics)) {chosen=candidate;font_fallback=true;break;}
                }
                if(!chosen) {info.reason="Missing language font/glyphs; original retained";return false;}
            }
            // A later fit attempt may create the 65th variant and retire the
            // cache's ownership of chosen. Hold a draw-scoped COM reference.
            ScopedComReference<ID3DXFont> chosen_lease(chosen,[](LPD3DXFONT value,void *shared) noexcept {
                if(value==static_cast<LPD3DXFONT>(shared))return;
                for(const auto &entry:calibration_fonts)if(entry.font==value)return;
                // A pinned, retired variant may have been measured again AFTER
                // FIFO eviction. Remove pointer keys before its final Release.
                calibration_measurements.clear();clear_calibration_multiline_measurements();calibration_identities.clear();
                calibration_failed_measurements.clear();calibration_native_heights.clear();
                clear_calibration_cell_fits();
            },original);
            const auto align=alignment==ALIGN_CENTER?Alignment::center:alignment==ALIGN_RIGHT?Alignment::right:Alignment::left;
            ReferenceMultilineLayoutResult multiline_layout;
            Layout position;Rect scissor_bounds=bounds;
            std::pair<int,int> offset{},shadow{};calibration_legacy_offsets(original,offset,shadow);
            if(automatic) {
                PerfTrace::Scope fit_scope(PerfTrace::reference_fit);
                ReferenceLayoutResult result;
                const auto dynamic_kind=verified_dynamic_server_cell(dynamic_proof);
                const bool leaf_label_fit=exact_leaf_label_proof && !native_multiline && !multiline &&
                                          !center_vertical && dynamic_kind==DynamicServerCell::none;
                if(native_multiline) {
                    multiline_layout=reference_multiline_layout({bounds,native_bounds,&native,replacement_lines,align,a,scale,1,
                                                                dispatch_clip,dispatch_clip_verified,native.line_height,center_vertical});
                    result=multiline_layout.block;
                    if(multiline_layout.valid&&capture_line_proof) {
                        info.multiline_boxed=center_vertical;info.explicit_line_layout.reserve(multiline_layout.lines.size());
                        for(std::size_t i=0;i<multiline_layout.lines.size();++i) {
                            const auto &nm=native.explicit_lines[i];const auto &rm=replacement_lines[i];
                            const auto &placed=multiline_layout.lines[i];
                            info.explicit_line_layout.push_back({placed.text,nm.metrics.ink,rm.metrics.ink,placed.baseline,
                                                                nm.metrics.line.width,nm.empty_ink,rm.empty_ink});
                        }
                    }
                } else result=reference_layout({bounds,native_bounds,native.metrics,metrics,align,center_vertical&&!multiline,a,scale,1,dispatch_clip,dispatch_clip_verified,label_component,leaf_label_fit});
                info.dynamic_kind=static_cast<unsigned>(dynamic_kind);
                std::string dynamic_reason;
                if(!result.layout.fit && !multiline && server_cell_ellipsis_allowed(dynamic_kind)) {
                    // Cache only after verifying the live semantic chain. The
                    // full native text metrics continue to define its anchor.
                    std::ostringstream cell_id;cell_id.imbue(std::locale::classic());cell_id<<std::setprecision(17);
                    cell_id<<chosen<<':'<<generation<<':'<<native.font_tag<<':'<<native.style<<':'<<scale<<':'<<unsigned(dynamic_kind)
                           <<':'<<a.mask<<':'<<a.dx<<':'<<a.dy<<':'<<a.size_scale<<':'<<a.horizontal<<':'<<a.vertical;
                    auto append_box=[&](const Rect &r){cell_id<<':'<<r.left<<':'<<r.top<<':'<<r.right<<':'<<r.bottom;};
                    append_box(bounds);append_box(native_bounds);append_box(native.metrics.ink);append_box(dispatch_clip);
                    cell_id<<':'<<native.metrics.line.width<<':'<<native.metrics.line.ascent<<':'<<native.metrics.line.descent<<':'<<dispatch_clip_verified;
                    const auto cache_key=std::make_pair(cell_id.str(),displayed);
                    auto found=calibration_cell_fits.find(cache_key);
                    if(found==calibration_cell_fits.end()) {
                        CalibrationCellFit entry;
                        std::u16string utf16;for(wchar_t c:displayed)utf16+=static_cast<char16_t>(c);
                        auto fitted=fit_dynamic_server_cell(dynamic_proof,utf16,[&](std::u16string_view candidate){
                            std::wstring trial;for(auto c:candidate)trial+=static_cast<wchar_t>(c);
                            InkMetrics measured;if(!calibration_measure(chosen,trial,scale,measured))return false;
                            auto checked=reference_layout({bounds,native_bounds,native.metrics,measured,align,center_vertical,a,scale,1,dispatch_clip,dispatch_clip_verified});
                            if(!checked.valid || !checked.layout.fit)return false;
                            entry.displayed=std::move(trial);entry.metrics=measured;entry.layout=checked;return true;
                        });
                        entry.valid=fitted.valid;entry.truncated=fitted.truncated;entry.retained=fitted.retained_code_units;entry.reason=fitted.reason;
                        // Two UTF16 payloads per entry. Bound both count and bytes.
                        const auto units=cache_key.second.size()+entry.displayed.size();
                        if(calibration_cell_fits.size()>=256 || calibration_cell_fit_units+units>65536)clear_calibration_cell_fits();
                        calibration_cell_fit_units+=units;
                        found=calibration_cell_fits.emplace(cache_key,std::move(entry)).first;
                    }
                    const auto &entry=found->second;dynamic_reason=entry.reason;
                    if(entry.valid) {displayed=entry.displayed;metrics=entry.metrics;result=entry.layout;
                        info.dynamic_truncated=entry.truncated;info.retained_code_units=entry.retained;}
                }
                if(!result.layout.fit && dynamic_kind==DynamicServerCell::none && !(a.mask&SIZE) && plain_single_line(text) && native.sizing_reference_available && !center_vertical) {
                    const auto target=native.reference_ink_height;
                    std::wstring sample;for(auto c:native.sizing_sample)sample+=static_cast<wchar_t>(c);
                    const int limit=std::max(4,height-3);
                    for(int h=height-1;h>=limit;--h) {
                        auto *candidate=calibration_font_variant(original,base,a,h);InkMetrics sample_metrics,actual;
                        if(!candidate||!calibration_measure(candidate,sample,scale,sample_metrics))continue;
                        if(sample_metrics.ink.bottom-sample_metrics.ink.top<target*.95-1.0/scale)break;
                        if(!calibration_measure(candidate,displayed,scale,actual))continue;
                        auto fit=reference_layout({bounds,native_bounds,native.metrics,actual,align,false,a,scale,1,dispatch_clip,dispatch_clip_verified,label_component,leaf_label_fit});
                        if(fit.valid&&fit.layout.fit){chosen_lease.reset(candidate);chosen=candidate;metrics=actual;result=fit;height=h;break;}
                    }
                }
                info.native_text=result.native_ink;info.native_baseline=result.native_baseline;
                info.fit_bounds=result.fit_envelope.bounds;info.dispatch_clip=result.fit_envelope.hard_clip;
                info.dispatch_clip_verified=result.fit_envelope.hard_clip_verified;
                info.native_left_envelope=result.fit_envelope.left_extended;
                info.label_component_verified=result.fit_envelope.label_component_verified;
                info.label_vertical_envelope=result.fit_envelope.vertical_extended;
                if(info.label_component_verified)info.label_component=label_component;
                info.text=result.ink;info.fits=result.layout.fit;
                info.pixel_height=height;info.font_identity=calibration_identity(chosen,scale);
                if(result.fit_envelope.valid) {
                    const double t=1.0/scale;const auto &fit=result.fit_envelope.bounds;
                    scissor_bounds={fit.left-t,fit.top-t,fit.right+t,fit.bottom+t};
                    if(result.fit_envelope.hard_clip_verified)scissor_bounds=intersection(scissor_bounds,result.fit_envelope.hard_clip);
                }
                info.reason=result.reason;position=result.layout;
                if(!dynamic_reason.empty())info.reason+="; "+dynamic_reason;
                if(result.fit_envelope.left_extended)info.reason+="; native left bearing/integer transform inside verified dispatch clip";
                if(!result.valid) return false;
                // A static label is never silently shortened or accepted only
                // because the scissor hid overflow. Manual conflicts are visible.
                if(!position.fit && !(a.mask&127)) {info.reason="INCOMPLETE: native-sized replacement exceeds cell; legacy override retained";info.text=result.ink;return false;}
            } else {
                position=layout(native_bounds,metrics.line,align,false,a,offset.first/scale,offset.second/scale);
                if(a.mask&(HORIZONTAL|VERTICAL)) {
                    auto manual=geometry_layout(bounds,metrics,align,false,a);
                    if(a.mask&HORIZONTAL) {position.text.left=manual.text.left;position.text.right=manual.text.right;}
                    if(a.mask&VERTICAL) {position.text.top=manual.text.top;position.text.bottom=manual.text.bottom;position.baseline=manual.baseline;}
                }
                info.reason="Manual v2 override placement; legacy offsets once";
            }
            if(!usable(position.text))return false;
            if(!native_multiline)info.text=translate(metrics.ink,position.text.left,position.text.top);
            info.baseline=position.baseline;info.pixel_height=height;info.fits=position.fit;
            info.font_identity=calibration_identity(chosen,scale);info.available=true;info.automatic_applied=automatic;
            if(font_fallback)info.reason+="; verified language fallback";
            if(!automatic && !(a.mask&127))return false;
            // Device scissor clips both the text and its shadow to this component.
            // Do not change the engine's clickable rectangle in Text Only mode.
            // Reuse the state object; still capture/apply around EACH immediate
            // draw so interleaved Halo quads, clipping and z-order stay intact.
            { PerfTrace::Scope perf_state(PerfTrace::state_block);
            if(!calibration_state) {
                PerfTrace::count(PerfTrace::state_blocks);
                if(FAILED(dev->CreateStateBlock(D3DSBT_ALL,&calibration_state)) || !calibration_state) return false;
            }
            if(FAILED(calibration_state->Capture())) return false; }
            struct RestoreState {
                IDirect3DStateBlock9 *state;LPD3DXSPRITE sprite=nullptr;bool begun=false;
                ~RestoreState(){if(begun&&sprite)sprite->End();state->Apply();}
            } restore_state{calibration_state};
            RECT clip{static_cast<LONG>(std::max(0.0,std::floor(scissor_bounds.left*scale))),static_cast<LONG>(std::max(0.0,std::floor(scissor_bounds.top*scale))),
                static_cast<LONG>(std::min(double(get_resolution().width),std::ceil(scissor_bounds.right*scale))),static_cast<LONG>(std::min(double(get_resolution().height),std::ceil(scissor_bounds.bottom*scale)))};
            if(clip.right<=clip.left || clip.bottom<=clip.top) return false;
            if(!calibration_sprite) {
                using CreateSprite=HRESULT (WINAPI *)(LPDIRECT3DDEVICE9,LPD3DXSPRITE *);
                auto module=GetModuleHandleW(L"d3dx9_43.dll"); // Already loaded by the official font renderer.
                auto create=module?reinterpret_cast<CreateSprite>(GetProcAddress(module,"D3DXCreateSprite")):nullptr;
                if(!create || FAILED(create(dev,&calibration_sprite))) return false;
            }
            PerfTrace::count(PerfTrace::sprite_begins);
            { PerfTrace::Scope perf_sprite(PerfTrace::sprite);
            if(!calibration_sprite || FAILED(calibration_sprite->Begin(D3DXSPRITE_ALPHABLEND|D3DXSPRITE_DONOTSAVESTATE))) return false; }
            restore_state.sprite=calibration_sprite;restore_state.begun=true;
            dev->SetScissorRect(&clip); dev->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE);
            int drawn=0;
            if(native_multiline) {
                // One sprite/state boundary for the block. DrawText never gets
                // a newline or auto-wrap flag: each origin has been computed
                // from that original line's advance/bearing and native pitch.
                std::size_t start=0,index=0;bool line_draw_failed=false;
                for(;;) {
                    const auto end=displayed.find(L'\n',start);const auto stop=end==std::wstring::npos?displayed.size():end;
                    if(index>=multiline_layout.lines.size() || index>=replacement_lines.size()) {line_draw_failed=true;break;}
                    if(stop>start && !replacement_lines[index].empty_ink) {
                        const auto &placed=multiline_layout.lines[index].text;
                        RECT draw{static_cast<LONG>(std::lround(placed.left*scale)),static_cast<LONG>(std::lround(placed.top*scale)),
                            static_cast<LONG>(std::ceil(placed.right*scale))+2,static_cast<LONG>(std::ceil(placed.bottom*scale))+2};
                        constexpr auto flags=DT_LEFT|DT_SINGLELINE|DT_NOCLIP;
                        if(shadow.first || shadow.second) {
                            auto r=draw;OffsetRect(&r,shadow.first,shadow.second);
                            ColorARGB color_shadow(color.alpha*.75F,color.red*.15F,color.green*.15F,color.blue*.15F);
                            chosen->DrawTextW(calibration_sprite,displayed.data()+start,static_cast<int>(stop-start),&r,flags,calibration_color(color_shadow));
                        }
                        int line_drawn;
                        {PerfTrace::Scope perf_draw(PerfTrace::text_draw);
                         line_drawn=chosen->DrawTextW(calibration_sprite,displayed.data()+start,static_cast<int>(stop-start),&draw,flags,calibration_color(color));}
                        if(line_drawn>0)drawn+=line_drawn;else line_draw_failed=true;
                    }
                    ++index;if(end==std::wstring::npos)break;start=end+1;
                }
                if(line_draw_failed){info.fits=false;info.reason+="; INCOMPLETE explicit-line draw failure";}
            } else {
                // Preserve the original single-line and legacy manual path.
                RECT draw{static_cast<LONG>(std::lround(position.text.left*scale)),static_cast<LONG>(std::lround(position.text.top*scale)),
                    static_cast<LONG>(std::ceil(position.text.right*scale))+2,static_cast<LONG>(std::ceil(position.text.bottom*scale))+2};
                const auto flags=DT_LEFT|(multiline?0:DT_SINGLELINE)|DT_NOCLIP;
                if(shadow.first || shadow.second) {
                    auto r=draw; OffsetRect(&r,shadow.first,shadow.second);
                    ColorARGB color_shadow(color.alpha*.75F,color.red*.15F,color.green*.15F,color.blue*.15F);
                    chosen->DrawTextW(calibration_sprite,displayed.data(),static_cast<int>(displayed.size()),&r,flags,calibration_color(color_shadow));
                }
                { PerfTrace::Scope perf_draw(PerfTrace::text_draw);
                  drawn=chosen->DrawTextW(calibration_sprite,displayed.data(),static_cast<int>(displayed.size()),&draw,flags,calibration_color(color)); }
            }
            calibration_sprite->End();
            restore_state.begun=false;
            if(!position.fit && automatic) info.reason+="; MANUAL CONFLICT (not a fit PASS)";
            return drawn>0;
        } catch(...) { return false; }
    }

    struct CalibrationPanelVertex { float x, y, z, rhw; D3DCOLOR color; };

    static void draw_calibration_panel_primitive(D3DPRIMITIVETYPE type, UINT count,
                                                 const CalibrationPanelVertex *vertices) noexcept {
        if(!dev) return;
        // Reuse the state block for the panel's solid shapes.
        if(!calibration_state) {
            PerfTrace::count(PerfTrace::state_blocks);
            if(FAILED(dev->CreateStateBlock(D3DSBT_ALL,&calibration_state)) || !calibration_state)return;
        }
        auto *state=calibration_state;state->AddRef();
        if(FAILED(state->Capture())) { state->Release(); return; }
        dev->SetVertexShader(nullptr);
        dev->SetPixelShader(nullptr);
        dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        dev->SetTexture(0, nullptr);
        dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        dev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        dev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        dev->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        dev->SetRenderState(D3DRS_ZENABLE, FALSE);
        dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        dev->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        dev->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        dev->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
        dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        dev->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        dev->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
        dev->SetRenderState(D3DRS_FOGENABLE, FALSE);
        dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
        dev->DrawPrimitiveUP(type, count, vertices, sizeof(CalibrationPanelVertex));
        state->Apply();
        state->Release();
    }

    void draw_text_calibration_panel_rect(const TextCalibration::Rect &bounds, const ColorARGB &color) noexcept {
        if(!dev || !std::isfinite(bounds.left) || !std::isfinite(bounds.top) ||
           !std::isfinite(bounds.right) || !std::isfinite(bounds.bottom) ||
           bounds.right <= bounds.left || bounds.bottom <= bounds.top) return;
        const double scale = get_resolution().height / 480.0;
        const auto argb = calibration_color(color);
        const float left = static_cast<float>(bounds.left * scale - 0.5);
        const float top = static_cast<float>(bounds.top * scale - 0.5);
        const float right = static_cast<float>(bounds.right * scale - 0.5);
        const float bottom = static_cast<float>(bounds.bottom * scale - 0.5);
        const CalibrationPanelVertex vertices[] = {{left, top, 0.0F, 1.0F, argb}, {right, top, 0.0F, 1.0F, argb},
                                                   {left, bottom, 0.0F, 1.0F, argb}, {right, bottom, 0.0F, 1.0F, argb}};
        draw_calibration_panel_primitive(D3DPT_TRIANGLESTRIP, 2, vertices);
    }

    void draw_text_calibration_panel_triangles(std::span<const PanelTriangleVertex> input) noexcept {
        if(!dev || input.empty() || input.size() % 3 || input.size() > panel_triangle_vertex_limit) return;
        const double scale = get_resolution().height / 480.0;
        if(scale <= 0.0) return;
        CalibrationPanelVertex vertices[panel_triangle_vertex_limit];
        for(std::size_t i = 0; i < input.size(); ++i) {
            const auto &source = input[i];
            if(!std::isfinite(source.x) || !std::isfinite(source.y)) return;
            vertices[i] = {static_cast<float>(source.x * scale - 0.5),
                           static_cast<float>(source.y * scale - 0.5), 0.0F, 1.0F,
                           calibration_color(source.color)};
        }
        draw_calibration_panel_primitive(D3DPT_TRIANGLELIST, static_cast<UINT>(input.size() / 3), vertices);
    }

    void draw_text_calibration_panel_arrow(double x, double y, double units,
                                          const ColorARGB &fill, const ColorARGB &outline) noexcept {
        if(!dev || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(units) || units <= 0) return;
        struct Point { double x, y; };
        constexpr unsigned corners = 7;
        // Clockwise up-left arrow and its inset silhouette. Each polygon can
        // be triangulated from its tip, including the two corners of the tail.
        constexpr Point outer[corners] = {{0, 0}, {14, 12}, {8.7, 12}, {11.9, 18.5},
                                          {8.2, 20.3}, {5.1, 13.9}, {0, 18}};
        constexpr Point inner[corners] = {{1.05, 2.28}, {11.16, 10.95}, {7.01, 10.95}, {10.49, 18.02},
                                          {8.69, 18.9}, {5.47, 12.26}, {1.05, 15.81}};
        constexpr UINT triangles = 2 * (corners - 2);
        CalibrationPanelVertex vertices[triangles * 3];
        auto *next = vertices;
        const double scale = get_resolution().height / 480.0;
        const auto append_polygon = [&](const Point (&shape)[corners], D3DCOLOR color) noexcept {
            const auto vertex = [&](Point point) noexcept -> CalibrationPanelVertex {
                return {static_cast<float>((x + units * point.x) * scale - 0.5),
                        static_cast<float>((y + units * point.y) * scale - 0.5), 0.0F, 1.0F, color};
            };
            const auto tip = vertex(shape[0]);
            for(unsigned i = 1; i + 1 < corners; ++i) {
                *next++ = tip;
                *next++ = vertex(shape[i]);
                *next++ = vertex(shape[i + 1]);
            }
        };
        append_polygon(outer, calibration_color(outline));
        append_polygon(inner, calibration_color(fill));
        draw_calibration_panel_primitive(D3DPT_TRIANGLELIST, triangles, vertices);
    }

