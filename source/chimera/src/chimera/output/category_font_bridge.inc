// SPDX-License-Identifier: GPL-3.0-only
// Included inside namespace Chimera after the existing cached D3DX resources.
namespace {
    using CategorySpec=FontCategories::FontSpec;
    std::array<CategorySpec,6> category_requested{},category_applied{};
    bool category_requested_enabled=false,category_dirty=false,category_have_applied=false;
    bool category_applied_enabled=false;
    bool category_any_family_match=false;
    std::string category_rejected_error;
    unsigned category_applied_height=0;
    unsigned category_attempted_height=0;
    LPD3DXFONT category_panel_font=nullptr;
    std::string category_panel_family;
    LPD3DXFONT category_sample_font=nullptr;
    std::string category_sample_family;
    int category_sample_weight=-1;
    unsigned category_sample_height=0;
    std::map<LPD3DXFONT,CategoryMetrics> category_metric_cache;
    struct PanelInk {int top=0,bottom=0,line_height=0;};
    std::map<std::wstring,PanelInk> category_panel_ink_cache;
    std::map<std::pair<LPD3DXFONT,std::wstring>,int> category_width_cache;
    std::size_t category_width_units=0;
    unsigned category_generation=0;
    std::map<std::tuple<LPD3DXFONT,int,std::wstring>,std::wstring> category_server_fits;
    std::size_t category_server_fit_units=0;
    void clear_category_server_fits() noexcept {category_server_fits.clear();category_server_fit_units=0;}
    std::map<std::tuple<LPD3DXFONT,LONG,DWORD,std::wstring>,SIZE> category_highlight_layouts;
    std::map<std::uint32_t,const FontCategories::FontFamilyMatch *> known_native_families;
    std::set<std::uint32_t> pending_safety_fonts;
    bool safety_fonts_primed=false;
    std::map<std::uint32_t,int> known_native_categories;
    std::map<std::pair<int,std::uint32_t>,LPD3DXFONT> matched_category_fonts;
    std::set<std::pair<int,std::uint32_t>> pending_category_fonts;
    using CategoryFontKey=std::pair<int,std::uint32_t>;
    constexpr std::size_t max_matched_fonts=64;

    bool category_matches_families() noexcept {
        return category_applied_enabled && category_any_family_match;
    }
    bool category_uses_matched_family(int category) noexcept {
        return category_matches_families() && category>=0 && category<static_cast<int>(category_applied.size())
            && category_applied[category].enabled && category_applied[category].match_family;
    }
    bool matched_menu_keeps_clip_bottom(TagID id) noexcept {
        const auto match=known_native_families.find(id.whole_id);
        return match!=known_native_families.end() && match->second && match->second->keep_menu_clip_bottom;
    }
    void matched_category_offsets(int category,std::pair<int,int> &offset,std::pair<int,int> &shadow) noexcept {
        const auto &spec=category_applied[category];
        const double unit=get_resolution().height/960.0;
        offset={static_cast<int>(spec.offset_x*unit),static_cast<int>(spec.offset_y*unit)};
        shadow={static_cast<int>(spec.shadow_x*unit),static_cast<int>(spec.shadow_y*unit)};
    }
    bool readable_font_data(const void *data,std::size_t bytes) noexcept {
        TextCalibration::ValidationCache<4> validation;
        return validation.check(reinterpret_cast<std::uintptr_t>(data),bytes,[](std::uintptr_t address) {
            MEMORY_BASIC_INFORMATION info{};
            PerfTrace::count(PerfTrace::virtual_queries);
            if(!VirtualQuery(reinterpret_cast<const void *>(address),&info,sizeof(info)) || info.State!=MEM_COMMIT ||
               !info.Protect || (info.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return TextCalibration::MemoryRegion{};
            const auto base=reinterpret_cast<std::uintptr_t>(info.BaseAddress);
            if(info.RegionSize>UINTPTR_MAX-base)return TextCalibration::MemoryRegion{};
            return TextCalibration::MemoryRegion{base,base+info.RegionSize,true};
        });
    }
    const Tag *category_font_tag(TagID id) noexcept {
        if(id.is_null())return nullptr;
        const auto &header=get_tag_data_header();
        if(!readable_font_data(&header,sizeof(header)) || header.tag_count>65535 ||
           id.index.index>=header.tag_count || !header.tag_array)return nullptr;
        const auto *tag=header.tag_array+id.index.index;
        return readable_font_data(tag,sizeof(*tag)) && tag->id==id && tag->primary_class==TAG_CLASS_FONT?tag:nullptr;
    }
    const char *category_native_tag_path(TagID id) noexcept {
        if(id.is_null())return nullptr;
        if(auto found=known_native_categories.find(id.whole_id);found!=known_native_categories.end())
            return found->second<0?nullptr:category_font_paths[found->second];
        int category=-1;
        if(const auto *tag=category_font_tag(id);tag && readable_font_data(tag->path,32)) {
            for(int i=0;i<6;++i)if(std::strcmp(tag->path,category_font_paths[i])==0) {
                category=i;
                break;
            }
        }
        if(known_native_categories.size()<max_matched_fonts*2) {
            try {known_native_categories.emplace(id.whole_id,category);}catch(...){}
        }
        return category<0?nullptr:category_font_paths[category];
    }
    const FontCategories::FontFamilyMatch *identify_native_family(TagID id) noexcept {
        const auto *tag=category_font_tag(id);
        if(!tag || !readable_font_data(tag->data,sizeof(Font)))return nullptr;
        const auto &font=*reinterpret_cast<const Font *>(tag->data);
        if(font.flags & (1U<<FONT_FLAGS_DISABLE_FONT_OVERRIDE_BIT))return nullptr;
        const auto signature=[&](const FontCategories::FontFamilyMatch &m) {
            return m.pixel_bytes==font.pixels.size && m.character_count==font.characters.count &&
                m.ascent==font.ascending_height && m.descent==font.descending_height;
        };
        if(!std::any_of(std::begin(FontCategories::font_family_matches),std::end(FontCategories::font_family_matches),signature) ||
           !readable_font_data(font.pixels.address,font.pixels.size))return nullptr;
        std::array<BYTE,32> digest{};
        DWORD bytes=digest.size();
        if(!CryptHashCertificate2(L"SHA256",0,nullptr,reinterpret_cast<const BYTE *>(font.pixels.address),
                                 font.pixels.size,digest.data(),&bytes) || bytes!=digest.size())return nullptr;
        std::array<char,64> hash{};
        constexpr char hex[]="0123456789abcdef";
        for(std::size_t i=0;i<digest.size();++i) {
            hash[2*i]=hex[digest[i]>>4];
            hash[2*i+1]=hex[digest[i]&15];
        }
        return FontCategories::match_r220_font_family(std::string_view(hash.data(),hash.size()),font.characters.count,
                                                       font.pixels.size,font.ascending_height,font.descending_height);
    }
    bool category_policy_allows_font(int category,TagID original) noexcept {
        // The console is an independent command surface, not a map widget.
        if(category==category_index(FONT_CONSOLE) && get_console_open())return true;
        if(!FontCategories::custom_font_override_allowed())return false;
        if(FontCategories::custom_font_override_requested())return true;
        if(original.is_null())return false;
        if(auto found=known_native_families.find(original.whole_id);found!=known_native_families.end())
            return FontCategories::FontPolicy::font_allowed(true,false,found->second!=nullptr);
        // Hashing is deferred to preframe; a draw call only does bounded cache
        // lookups and queues an ID. Unknown signatures keep the original font.
        try {if(pending_safety_fonts.size()<max_matched_fonts)pending_safety_fonts.insert(original.whole_id);}catch(...){}
        return false;
    }
    void refresh_category_safety_fonts() {
        if(!FontCategories::custom_font_context_trusted())return;
        if(!safety_fonts_primed) {
            const auto &header=get_tag_data_header();
            if(!header.tag_count || header.tag_count>65535 || !header.tag_array ||
               !readable_font_data(header.tag_array,header.tag_count*sizeof(Tag)))return;
            for(const auto *path:category_font_paths)
                if(const auto *tag=get_tag(path,TAG_CLASS_FONT))pending_safety_fonts.insert(tag->id.whole_id);
            safety_fonts_primed=true;
        }
        auto pending=std::move(pending_safety_fonts);pending_safety_fonts.clear();
        for(auto id:pending)if(!known_native_families.count(id) && known_native_families.size()<max_matched_fonts)
            known_native_families.emplace(id,identify_native_family(TagID{id}));
    }
    LPD3DXFONT matched_category_override(int category,TagID original) noexcept {
        const CategoryFontKey key{category,original.whole_id};
        if(auto found=matched_category_fonts.find(key);found!=matched_category_fonts.end())return found->second;
        if(!original.is_null() && matched_category_fonts.size()+pending_category_fonts.size()<max_matched_fonts) {
            try {pending_category_fonts.insert(key);}catch(...){}
        }
        return nullptr;
    }
    LPD3DXFONT matched_explicit_tag_override(TagID original) noexcept {
        if(!category_matches_families() || !category_widescreen_ready())return nullptr;
        const auto *path=category_native_tag_path(original);
        if(!path)return nullptr;
        for(int i=0;i<6;++i)if(path==category_font_paths[i] && category_uses_matched_family(i))
            return category_policy_allows_font(i,original)?matched_category_override(i,original):nullptr;
        return nullptr;
    }
    void clear_matched_category_fonts() noexcept {
        if(!matched_category_fonts.empty()) {
            text_list.clear();
            category_width_cache.clear();
            category_width_units=0;
            category_highlight_layouts.clear();
            clear_category_server_fits();
            for(const auto &entry:matched_category_fonts)if(entry.second) {
                category_metric_cache.erase(entry.second);
                entry.second->Release();
            }
        }
        matched_category_fonts.clear();
        pending_category_fonts.clear();
    }
    void category_font_map_changed() noexcept {
        clear_matched_category_fonts();
        known_native_families.clear();
        pending_safety_fonts.clear();safety_fonts_primed=false;
        known_native_categories.clear();
        if(category_any_family_match) {
            category_dirty=true;
        }
    }

    const CategorySpec *native_menu_spec(int category,TagID original) noexcept {
        if(!category_applied_enabled || category<0 || category>=static_cast<int>(category_applied.size()))return nullptr;
        if(!category_policy_allows_font(category,original))return nullptr;
        const auto &spec=category_applied[category];
        return spec.enabled && spec.native_menu && native_menu_transform_available()?&spec:nullptr;
    }

    void draw_native_menu_text(const Text &text) noexcept {
        const auto *value=std::get_if<std::wstring>(&text.text);
        if(!value || value->empty() || text.width<=text.x || text.height<=text.y)return;
        const auto &spec=*text.native_menu;
        const auto &res=get_resolution();
        const float sy=spec.native_size/100.0F;
        const float sx=spec.native_width?spec.native_width/100.0F:sy;
        const float x=text.alignment==ALIGN_CENTER?(text.x+text.width)*.5F:
                      text.alignment==ALIGN_RIGHT?text.width:text.x;
        const NativeMenuTransform transform{sx,sy,x,static_cast<float>(text.y),spec.native_offset_x*.5F,spec.native_offset_y*.5F};
        const auto old=*font_data;
        font_data->font=text.font;
        font_data->alignment=text.alignment;
        font_data->color=text.color;
        const auto packed = [](std::int16_t x,std::int16_t y) {
            return (std::uint32_t(std::uint16_t(x))<<16) | std::uint16_t(y);
        };
        // The stock renderer still chooses glyphs, anchors, line breaks and style.
        // Clip the transformed output to the current draw box and any server cell.
        DWORD old_scissor_enabled=FALSE;
        RECT old_scissor{};
        const bool transformed=sx!=1 || sy!=1 || spec.native_offset_x!=0 || spec.native_offset_y!=0;
        bool transform_ready=false, restore_clip=false, draw=true;
        if(transformed && dev && res.height && SUCCEEDED(dev->GetRenderState(D3DRS_SCISSORTESTENABLE,&old_scissor_enabled))
           && SUCCEEDED(dev->GetScissorRect(&old_scissor))) {
            const auto scale=res.height/480.0;
            TextCalibration::Rect cell;
            double left=text.x,right=text.width;
            if(TextCalibration::category_server_cell(cell)) {
                left=std::max(left,cell.left);
                right=std::min(right,cell.right-2.0);
            }
            RECT clip{
                std::max<LONG>(0,static_cast<LONG>(std::floor(left*scale))),
                std::max<LONG>(0,static_cast<LONG>(std::floor(text.y*scale))),
                std::min<LONG>(res.width,static_cast<LONG>(std::ceil(right*scale))),
                std::min<LONG>(res.height,static_cast<LONG>(std::ceil(text.height*scale)))
            };
            if(old_scissor_enabled) {
                clip.left=std::max(clip.left,old_scissor.left);clip.top=std::max(clip.top,old_scissor.top);
                clip.right=std::min(clip.right,old_scissor.right);clip.bottom=std::min(clip.bottom,old_scissor.bottom);
            }
            draw=clip.left<clip.right && clip.top<clip.bottom;
            if(draw && SUCCEEDED(dev->SetScissorRect(&clip))) {
                restore_clip=true;
                transform_ready=SUCCEEDED(dev->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE));
            }
        }
        if(draw) {
            if(category_highlight_selected(text))record_native_highlight(text);
            if(transform_ready)set_native_menu_transform(&transform);
            display_text(value->c_str(),packed(text.x,text.y),packed(text.width,text.height),draw_text_16_bit);
            if(transform_ready)set_native_menu_transform(nullptr);
        }
        if(restore_clip) {
            dev->SetScissorRect(&old_scissor);
            dev->SetRenderState(D3DRS_SCISSORTESTENABLE,old_scissor_enabled);
        }
        *font_data=old;
    }

    bool highlightable_text(const std::wstring &value) noexcept {
        return !value.empty() && value.size() <= 1024 &&
            std::any_of(value.begin(), value.end(), [](wchar_t c) { return c > L' '; });
    }

    void record_native_highlight(const Text &text) noexcept {
        try {
            const double scale=get_resolution().height/480.0;
            if(scale<=0 || text.width<=text.x || text.height<=text.y)return;
            const auto *wide=std::get_if<std::wstring>(&text.text);
            const auto converted=wide?std::wstring{}:category_wide(std::get<std::string>(text.text),CP_ACP);
            const auto &value=wide?*wide:converted;
            if(!highlightable_text(value))return;
            TextCalibration::NativeMetrics native;std::string reason;
            const auto previous=font_data->font;font_data->font=text.font;
            const bool measured=native_menu_metrics(value,text.font,native,reason);
            font_data->font=previous;
            if(!measured || native.empty_ink)return;
            const double left=static_cast<LONG>(text.x*scale)/scale;
            const double right=static_cast<LONG>(text.width*scale)/scale;
            const double top=static_cast<LONG>(text.y*scale)/scale;
            const double bottom=static_cast<LONG>(text.height*scale)/scale;
            double origin=left;
            if(text.alignment==ALIGN_CENTER)origin+=(right-left-native.advance_width)/2;
            else if(text.alignment==ALIGN_RIGHT)origin=right-native.advance_width;
            auto ink=TextCalibration::translate(native.metrics.ink,origin,top);
            if(text.native_menu) {
                const auto &spec=*text.native_menu;
                const auto sy=spec.native_size/100.0;
                const auto sx=spec.native_width?spec.native_width/100.0:sy;
                const auto anchor=text.alignment==ALIGN_CENTER?(left+right)/2:
                                  text.alignment==ALIGN_RIGHT?right:left;
                ink={anchor+(ink.left-anchor)*sx+spec.native_offset_x/2.0,top+(ink.top-top)*sy+spec.native_offset_y/2.0,
                     anchor+(ink.right-anchor)*sx+spec.native_offset_x/2.0,top+(ink.bottom-top)*sy+spec.native_offset_y/2.0};
            }
            auto b=TextCalibration::intersection(ink,{left,top,right,bottom});
            if(!TextCalibration::usable(b))return;
            // Small outer margin keeps the outline off the glyphs; this is text
            // ink, never a claim about a widget button or clickable hitbox.
            b.left-=1.5;b.top-=1;b.right+=1.5;b.bottom+=1;
            FontCategories::category_editor_record_highlight(b);
        }catch(...){}
    }

    void record_override_highlight(LPD3DXFONT font, const std::wstring &value, RECT rect,
                                   DWORD flags, const RECT *scissor) noexcept {
        try {
            const double scale = get_resolution().height / 480.0;
            if(scale <= 0 || rect.right <= rect.left || rect.bottom <= rect.top || !highlightable_text(value)) return;
            const auto scaled = [scale](const RECT &r) {
                return TextCalibration::Rect{r.left / scale, r.top / scale, r.right / scale, r.bottom / scale};
            };
            const auto draw = scaled(rect);
            const auto clip = scissor ? TextCalibration::intersection(draw, scaled(*scissor)) : draw;
            const double anchor = (flags & DT_RIGHT) ? 1.0 : (flags & DT_CENTER) ? 0.5 : 0.0;
            TextCalibration::InkMetrics metrics;
            if(value.find_first_of(L"\r\n") == std::wstring::npos &&
               calibration_measure(font, value, scale, metrics) && metrics.line.width <= draw.right - draw.left) {
                FontCategories::category_editor_record_highlight(
                    FontCategories::highlight_text_bounds(draw, clip, metrics.ink, metrics.line.width, anchor));
                return;
            }

            // The selected face may lack CJK glyphs that D3DX actually draws via
            // font fallback. Measure that layout with the same renderer and width.
            const DWORD layout_flags = (flags & ~(DT_CENTER | DT_RIGHT)) | DT_CALCRECT;
            auto key = std::make_tuple(font, rect.right - rect.left, layout_flags, value);
            auto cached = category_highlight_layouts.find(key);
            if(cached == category_highlight_layouts.end()) {
                RECT layout{0, 0, rect.right - rect.left, 32767};
                SIZE size{};
                if(font->DrawTextW(nullptr, value.data(), static_cast<int>(value.size()), &layout, layout_flags, 0xffffffff) > 0) {
                    size = {layout.right - layout.left, layout.bottom - layout.top};
                }
                if(category_highlight_layouts.size() >= 512) category_highlight_layouts.clear();
                cached = category_highlight_layouts.emplace(std::move(key), size).first;
            }
            const double width = cached->second.cx / scale;
            const double height = cached->second.cy / scale;
            FontCategories::category_editor_record_highlight(
                FontCategories::highlight_text_bounds(draw, clip, {0, 0, width, height}, width, anchor));
        } catch(...) {}
    }

    std::wstring category_wide(const std::string &text,UINT page=CP_UTF8) {
        if(text.empty())return {};
        auto length=MultiByteToWideChar(page,page==CP_UTF8?MB_ERR_INVALID_CHARS:0,text.data(),static_cast<int>(text.size()),nullptr,0);
        if(length<=0)return {};
        std::wstring result(length,0);
        MultiByteToWideChar(page,page==CP_UTF8?MB_ERR_INVALID_CHARS:0,text.data(),static_cast<int>(text.size()),result.data(),length);
        return result;
    }
    std::string category_utf8(const wchar_t *text) {
        auto count=WideCharToMultiByte(CP_UTF8,0,text,-1,nullptr,0,nullptr,nullptr);
        if(count<=1)return {};
        std::string out(count,0);WideCharToMultiByte(CP_UTF8,0,text,-1,out.data(),count,nullptr,nullptr);out.pop_back();return out;
    }
    std::wstring category_face_key(std::wstring text) {
        text.erase(std::remove_if(text.begin(),text.end(),[](wchar_t c){return c==L' ' || c==L'-' || c==L'_';}),text.end());
        for(auto &c:text)if(c>=L'A' && c<=L'Z')c+=L'a'-L'A';
        return text;
    }
    std::array<LPD3DXFONT *,6> category_slots() {
        return {&system_font_override,&large_font_override,&small_font_override,
                &smaller_font_override,&ticker_font_override,&console_font_override};
    }
    void category_cache_invalidate() noexcept {
        clear_category_server_fits();
        category_highlight_layouts.clear();
        if(category_sample_font) {
            category_sample_font->Release();
            category_sample_font=nullptr;
        }
        category_sample_family.clear();
        category_sample_height=0;
        category_metric_cache.clear();category_width_cache.clear();category_width_units=0;
        category_panel_ink_cache.clear();
    }
    bool category_font_metrics(LPD3DXFONT font,CategoryMetrics &result,bool include_face) {
        if(!font)return false;
        if(auto found=category_metric_cache.find(font);found!=category_metric_cache.end()){
            result.height=found->second.height;result.space=found->second.space;
            if(include_face)result.face=found->second.face;
            return true;
        }
        TEXTMETRICW metrics{};wchar_t face[LF_FACESIZE]{};
        if(!font->GetTextMetricsW(&metrics) || metrics.tmHeight<=0)return false;
        if(auto dc=font->GetDC())GetTextFaceW(dc,LF_FACESIZE,face);
        RECT one{},two{};
        font->DrawTextW(nullptr,L"_ _",3,&one,DT_CALCRECT,0xffffffff);
        font->DrawTextW(nullptr,L"__",2,&two,DT_CALCRECT,0xffffffff);
        result={metrics.tmAscent+metrics.tmDescent,double((one.right-one.left)-(two.right-two.left)),category_utf8(face)};
        if(category_metric_cache.size()>=128)category_metric_cache.clear();
        category_metric_cache[font]=result;
        return true;
    }
    int category_measure_width(LPD3DXFONT font,const std::wstring &text,bool conservative) {
        if(!font || text.size()>1024 || !get_resolution().height)return -1;
        auto convert=[conservative](int pixels) {
            const auto h=get_resolution().height;
            return static_cast<int>((static_cast<long long>(pixels)*480+(conservative?h-1:240))/h);
        };
        auto key=std::make_pair(font,text);
        PerfTrace::Scope measured(PerfTrace::measure);
        if(auto found=category_width_cache.find(key);found!=category_width_cache.end()) {
            PerfTrace::count(PerfTrace::measure_hits);return convert(found->second);
        }
        PerfTrace::count(PerfTrace::measure_misses);
        std::wstring measured_text=text;RECT box{};int suffix=0;
        if(text.size()>1 && text.back()==L' ') {
            RECT marker{};font->DrawTextW(nullptr,L"_",1,&marker,DT_CALCRECT,0xffffffff);
            suffix=marker.right-marker.left;measured_text+=L'_';
        }
        if(measured_text.empty())return 0;
        if(!font->DrawTextW(nullptr,measured_text.data(),static_cast<int>(measured_text.size()),&box,DT_CALCRECT,0xffffffff))return -1;
        int result=std::max<LONG>(0,box.right-box.left-suffix);
        if(category_width_cache.size()>=2048 || category_width_units+text.size()>131072) {
            category_width_cache.clear();category_width_units=0;
        }
        category_width_cache.emplace(std::move(key),result);category_width_units+=text.size();return convert(result);
    }
    bool category_d3d_resources() {
        if(!dev)return false;
        if(!calibration_state) {
            PerfTrace::count(PerfTrace::state_blocks);
            if(FAILED(dev->CreateStateBlock(D3DSBT_ALL,&calibration_state)))return false;
        }
        if(!calibration_sprite) {
            using CreateSprite=HRESULT(WINAPI *)(LPDIRECT3DDEVICE9,LPD3DXSPRITE *);
            auto module=GetModuleHandleW(L"d3dx9_43.dll");
            auto create=reinterpret_cast<CreateSprite>(module?GetProcAddress(module,"D3DXCreateSprite"):nullptr);
            if(!create || FAILED(calibration_state->Capture()))return false;
            const auto made=create(dev,&calibration_sprite);
            calibration_state->Apply();
            if(FAILED(made))return false;
        }
        return true;
    }
    bool category_create(const CategorySpec &spec,LPD3DXFONT &font,std::string &error,double font_scale=1.0) {
        using CreateCategoryFontW=HRESULT(WINAPI *)(LPDIRECT3DDEVICE9,INT,UINT,UINT,UINT,BOOL,DWORD,DWORD,DWORD,DWORD,LPCWSTR,LPD3DXFONT *);
        auto module=GetModuleHandleW(L"d3dx9_43.dll");
        auto create=reinterpret_cast<CreateCategoryFontW>(module?GetProcAddress(module,"D3DXCreateFontW"):nullptr);
        auto face=category_wide(spec.family);
        if(!create || face.empty() || face.size()>=LF_FACESIZE){error="Font family must fit GDI's 31 UTF-16 characters";return false;}
        double scale=get_resolution().height/480.0*font_scale;
        PerfTrace::count(PerfTrace::font_creates);
        if(FAILED(create(dev,std::max(1,static_cast<int>(spec.size*scale)),spec.width?std::max(1,static_cast<int>(spec.width*scale)):0,
                         spec.weight,1,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face.c_str(),&font))) {
            error="D3DX font creation failed: "+spec.family;
            if(font){font->Release();font=nullptr;}return false;
        }
        CategoryMetrics metrics;
        if(!category_font_metrics(font,metrics,true) || category_face_key(category_wide(metrics.face))!=category_face_key(face)) {
            error="Font unavailable/substituted: "+spec.family+" -> "+metrics.face;
            category_metric_cache.erase(font);font->Release();font=nullptr;return false;
        }
        return true;
    }
    bool category_same_resource(const CategorySpec &a,const CategorySpec &b) {
        return a.enabled==b.enabled && a.size==b.size && a.width==b.width && a.weight==b.weight && a.family==b.family;
    }
    bool create_manual_category_font(const CategorySpec &spec, LPD3DXFONT &font, std::string &error) {
        if(category_create(spec, font, error)) return true;
        const auto family = category_face_key(category_wide(spec.family));
        if(family != L"interstatebold" && family != L"interstatecompressedbold") return false;
        // Earlier INIs retain their chosen family. Use the shipped face only
        // when the legacy face is unavailable on this installation.
        auto fallback = spec;
        fallback.family = "Overpass ExtraBold";
        if(!category_create(fallback, font, error)) return false;
        FontCategories::category_font_runtime_status("FONT_FALLBACK " + spec.family + " -> " + fallback.family);
        return true;
    }
    void refresh_matched_category_fonts() {
        if(pending_category_fonts.empty() || !category_matches_families())return;
        if(!category_d3d_resources())return;
        if(FAILED(calibration_state->Capture()))return;
        struct RestoreState {~RestoreState(){calibration_state->Apply();}} restore_state;
        auto pending=std::move(pending_category_fonts);
        pending_category_fonts.clear();
        std::array<std::string,6> faces=FontCategories::effective_config().actual_faces;
        bool show_face=false;
        for(auto key:pending) {
            const auto [category,id]=key;
            if(!category_uses_matched_family(category))continue;
            auto match=known_native_families.find(id);
            if(match==known_native_families.end()) {
                const auto *family=identify_native_family(TagID{id});
                match=known_native_families.emplace(id,family).first;
            }
            auto *family=match->second;
            auto &override=matched_category_fonts.try_emplace(key,nullptr).first->second;
            const char *selected=nullptr;
            if(family && family->family) {
                auto spec=category_applied[category];
                spec.family=family->family;
                spec.weight=family->weight;
                std::string error;
                if(category_create(spec,override,error))selected=family->family;
                else if(family->alternate_family) {
                    spec.family=family->alternate_family;
                    spec.weight=family->alternate_weight;
                    if(category_create(spec,override,error))selected=family->alternate_family;
                }
            }
            const auto *path=category_native_tag_path(TagID{id});
            const auto tag=path?path:"unknown";
            const std::string face=selected?selected:"Native game font";
            FontCategories::category_font_runtime_status(std::string("FONT_MATCH ")+
                FontCategories::category_name(static_cast<FontCategories::Category>(category))+
                " tag="+tag+" face="+face+(selected?"":family && family->family?" (font unavailable)":" (no validated match)"));
            faces[category]=face;
            show_face=true;
        }
        if(show_face)FontCategories::category_font_actual_faces(faces);
    }
    void category_device_reset() noexcept {
        clear_matched_category_fonts();
        category_cache_invalidate();category_dirty=true;category_have_applied=false;category_applied_height=0;category_attempted_height=0;category_rejected_error.clear();
        if(category_panel_font){category_panel_font->Release();category_panel_font=nullptr;}
    }
    bool draw_category_text_now(const Text &text) {
        if(!text.override || !get_resolution().height || !category_d3d_resources())return false;
        TextCalibration::Rect server_bounds;
        const bool server_cell=TextCalibration::category_server_cell(server_bounds);
        DWORD old_scissor_enabled=FALSE;RECT old_scissor{};
        if(server_cell) {
            // Preserve an enclosing renderer's clip; Begin may reset this state.
            if(FAILED(dev->GetRenderState(D3DRS_SCISSORTESTENABLE,&old_scissor_enabled)))return false;
            if(old_scissor_enabled && FAILED(dev->GetScissorRect(&old_scissor)))return false;
        }
        PerfTrace::Scope calibration(PerfTrace::calibration),rendered(PerfTrace::render);
        // Match the historical trace scopes: state_block times Capture (not
        // Apply), sprite times Begin (not End), and text_draw the foreground
        // DrawText call. The inclusive render scope also contains restoration.
        {PerfTrace::Scope state(PerfTrace::state_block);
         if(FAILED(calibration_state->Capture()))return false;}
        struct Restore { bool begun=false;~Restore(){if(begun)calibration_sprite->End();calibration_state->Apply();} } restore;
        {PerfTrace::Scope sprite(PerfTrace::sprite);
         if(FAILED(calibration_sprite->Begin(D3DXSPRITE_ALPHABLEND|D3DXSPRITE_DONOTSAVESTATE)))return false;}
        restore.begun=true;PerfTrace::count(PerfTrace::sprite_begins);
        std::pair<int,int> offset{},shadow{};
        if(text.match_family)matched_category_offsets(text.category,offset,shadow);
        else calibration_legacy_offsets(text.override,offset,shadow);
        const double scale=get_resolution().height/480.0;
        RECT rect{static_cast<LONG>(text.x*scale+offset.first),static_cast<LONG>(text.y*scale+offset.second),
                  static_cast<LONG>(text.width*scale+offset.first),
                  static_cast<LONG>(text.height*scale+(text.keep_clip_bottom?0:offset.second))};
        const auto *wide=std::get_if<std::wstring>(&text.text);
        std::wstring converted;
        if(!wide)converted=category_wide(std::get<std::string>(text.text),CP_ACP);
        const auto &original_displayed=wide?*wide:converted;
        const std::wstring *selected=&original_displayed;
        RECT cell_clip{};
        if(server_cell) {
            PerfTrace::count(PerfTrace::server_cell_draws);
            // Fixed cell boundary: offsets and shadow never move it. Only the
            // horizontal column is restricted; existing vertical placement stays.
            // Match the renderer's pixel origin: ceil would cut the first glyph
            // column when a widescreen translation lands on a half pixel.
            cell_clip={static_cast<LONG>(std::floor(std::max<double>(text.x,server_bounds.left)*scale)),0,
                       static_cast<LONG>(std::floor(std::min<double>(text.width,server_bounds.right-2.0)*scale)),
                       static_cast<LONG>(get_resolution().height)};
            cell_clip.left=std::max<LONG>(0,cell_clip.left);cell_clip.right=std::min<LONG>(get_resolution().width,cell_clip.right);
            if(old_scissor_enabled) {
                cell_clip.left=std::max(cell_clip.left,old_scissor.left);cell_clip.right=std::min(cell_clip.right,old_scissor.right);
                cell_clip.top=std::max(cell_clip.top,old_scissor.top);cell_clip.bottom=std::min(cell_clip.bottom,old_scissor.bottom);
            }
            if(cell_clip.right<=cell_clip.left || cell_clip.bottom<=cell_clip.top)return true;
            if(FAILED(dev->SetScissorRect(&cell_clip)) || FAILED(dev->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE)))return true;
            if(text.alignment==ALIGN_LEFT && original_displayed.size()<=1024) {
                // Reserve positive shadow extent inside the same fixed boundary.
                const int budget=static_cast<int>(std::floor((cell_clip.right-rect.left-std::max(0,shadow.first))/scale));
                auto key=std::make_tuple(text.override,budget,original_displayed);
                auto found=category_server_fits.find(key);
                if(found==category_server_fits.end()) {
                    PerfTrace::count(PerfTrace::server_fit_misses);
                    auto fitted=FontCategories::fit_server_text(original_displayed,budget,[&](std::wstring_view part){
                        return category_measure_width(text.override,std::wstring(part),true);
                    });
                    const auto units=original_displayed.size()+fitted.text.size();
                    if(category_server_fits.size()>=512 || category_server_fit_units+units>65536)clear_category_server_fits();
                    category_server_fit_units+=units;
                    found=category_server_fits.emplace(std::move(key),std::move(fitted.text)).first;
                } else PerfTrace::count(PerfTrace::server_fit_hits);
                selected=&found->second;
            }
        }
        const auto &displayed=*selected;
        if(displayed.empty())return true;
        auto flags=text.alignment==ALIGN_RIGHT?DT_RIGHT:text.alignment==ALIGN_CENTER?DT_CENTER:DT_LEFT;
        if(server_cell)flags|=DT_SINGLELINE;
        // Keep the stock trailing-space anchor adjustment, with cached metrics.
        if(text.alignment==ALIGN_RIGHT && displayed.back()==L' ') {
            CategoryMetrics metrics;
            if(category_font_metrics(text.override,metrics)) {
                auto last=displayed.find_last_not_of(L' ');
                double spaces=last==std::wstring::npos?displayed.size():displayed.size()-last;
                auto correction=static_cast<LONG>(spaces*(metrics.space+.15*scale));rect.left-=correction;rect.right-=correction;
            }
        }
        if(shadow.first || shadow.second) {
            auto box=rect;box.left+=shadow.first;box.right+=shadow.first;box.top+=shadow.second;
            if(!text.keep_clip_bottom)box.bottom+=shadow.second;
            ColorARGB c{text.color.alpha*.75F,text.color.red*.15F,text.color.green*.15F,text.color.blue*.15F};
            text.override->DrawTextW(calibration_sprite,displayed.data(),static_cast<int>(displayed.size()),&box,flags,calibration_color(c));
        }
        int drawn;
        {PerfTrace::Scope draw(PerfTrace::text_draw);
         drawn=text.override->DrawTextW(calibration_sprite,displayed.data(),static_cast<int>(displayed.size()),&rect,flags,calibration_color(text.color));}
        if(drawn>0 && category_highlight_selected(text))
            record_override_highlight(text.override,displayed,rect,flags,server_cell?&cell_clip:nullptr);
        return true;
    }
}
    void draw_category_highlight_outlines(const TextCalibration::Rect *bounds,std::size_t count) noexcept {
        if(!bounds || !count || !dev || !get_resolution().height)return;
        count=std::min<std::size_t>(count,128);
        if(!category_d3d_resources() || FAILED(calibration_state->Capture()))return;
        struct Restore {~Restore(){calibration_state->Apply();}} restore;
        struct Vertex {float x,y,z,rhw;D3DCOLOR color;};
        std::array<Vertex,128*8> vertices{};
        const auto color=D3DCOLOR_ARGB(225,255,205,60);
        const double scale=get_resolution().height/480.0;
        std::size_t used=0;
        for(std::size_t i=0;i<count;++i) {
            const auto &b=bounds[i];
            const float l=b.left*scale-.5F,t=b.top*scale-.5F,r=b.right*scale-.5F,d=b.bottom*scale-.5F;
            for(auto p:{std::pair{l,t},std::pair{r,t},std::pair{r,t},std::pair{r,d},std::pair{r,d},std::pair{l,d},std::pair{l,d},std::pair{l,t}})
                vertices[used++]={p.first,p.second,0,1,color};
        }
        dev->SetVertexShader(nullptr);dev->SetPixelShader(nullptr);dev->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);dev->SetTexture(0,nullptr);
        dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
        dev->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);dev->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
        dev->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
        dev->SetRenderState(D3DRS_ZENABLE,FALSE);dev->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);dev->SetRenderState(D3DRS_STENCILENABLE,FALSE);
        dev->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);dev->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
        dev->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);dev->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        dev->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);dev->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
        dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);dev->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID);
        dev->SetRenderState(D3DRS_FOGENABLE,FALSE);dev->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);dev->SetRenderState(D3DRS_COLORWRITEENABLE,0xF);
        dev->DrawPrimitiveUP(D3DPT_LINELIST,static_cast<UINT>(used/2),vertices.data(),sizeof(Vertex));
    }
    bool queue_category_fonts(const std::array<CategorySpec,6> &fonts,bool enabled,std::string &error) noexcept {
        try {
            for(const auto &font:fonts)if(!FontCategories::validate_spec(font,error))return false;
            if(fonts!=category_requested || enabled!=category_requested_enabled || !category_have_applied) {
                auto prepared=fonts;category_requested.swap(prepared);
                category_requested_enabled=enabled;category_dirty=true;category_rejected_error.clear();
            }
            return true;
        }catch(...){error="Could not queue font resources";return false;}
    }
    void refresh_category_fonts_at_frame() noexcept {
        if(!dev || get_resolution().height<240 || get_resolution().width<320)return;
        try {
            refresh_category_safety_fonts();
            if(category_applied_height!=get_resolution().height && category_attempted_height!=get_resolution().height)category_dirty=true;
            // The panel uses a bundled CJK face when needed; game fonts are untouched.
            const auto panel_family=FontCategories::PanelHelp::font_family(TextCalibration::loaded_ui_language());
            if(category_panel_family!=panel_family) {
                if(category_panel_font) {
                    category_metric_cache.erase(category_panel_font);
                    category_panel_font->Release();category_panel_font=nullptr;
                }
                category_panel_ink_cache.clear();category_panel_family=panel_family;
            }
            if(!category_dirty && category_panel_font) {
                refresh_matched_category_fonts();
                return;
            }
            category_attempted_height=get_resolution().height;
            if(!category_d3d_resources())return;
            auto *saved_state=calibration_state;saved_state->AddRef();
            if(FAILED(saved_state->Capture())){saved_state->Release();return;}
            struct Restore {IDirect3DStateBlock9 *state;~Restore(){state->Apply();state->Release();}} restore{saved_state};
            if(!category_panel_font) {
                CategorySpec panel;panel.family=category_panel_family;panel.size=13;panel.weight=400;panel.shadow_x=panel.shadow_y=0;
                std::string error;if(!category_create(panel,category_panel_font,error,FontCategories::PanelLayout::scale))FontCategories::category_font_runtime_status(error);
            }
            if(!category_dirty)return;
            auto slots=category_slots();std::array<LPD3DXFONT,6> next{};std::array<bool,6> created{};
            std::string error;
            for(std::size_t i=0;i<6;++i) {
                if(!category_requested_enabled || !category_requested[i].enabled || category_requested[i].match_family)continue;
                if(category_have_applied && category_applied_height==get_resolution().height && *slots[i] &&
                   category_same_resource(category_requested[i],category_applied[i]))next[i]=*slots[i];
                else {
                    if(!create_manual_category_font(category_requested[i],next[i],error)) {
                        for(std::size_t j=0;j<i;++j)if(created[j]){category_metric_cache.erase(next[j]);next[j]->Release();}
                        category_dirty=false;category_rejected_error=error+"; previous fonts retained";
                        FontCategories::category_font_runtime_status(category_rejected_error);return;
                    }
                    created[i]=true;
                }
            }
            bool changed=false;for(std::size_t i=0;i<6;++i)changed=changed||(*slots[i]!=next[i]);
            if(changed) {
                text_list.clear();
                // Font changes invalidate measurements, not the reusable device resources.
                auto *sprite=calibration_sprite;auto *state=calibration_state;
                if(sprite)sprite->AddRef();
                if(state)state->AddRef();
                clear_calibration_fonts();calibration_sprite=sprite;calibration_state=state;
                category_width_cache.clear();category_width_units=0;
                category_highlight_layouts.clear();
                clear_category_server_fits();
                for(std::size_t i=0;i<6;++i)if(*slots[i]!=next[i]) {
                    if(*slots[i]){category_metric_cache.erase(*slots[i]);(*slots[i])->Release();}
                    *slots[i]=next[i];
                }
            }
            const double scale=get_resolution().height/480.0;
            auto pair=[scale](int x,int y){return std::pair<int,int>{static_cast<int>(x*(scale/2)),static_cast<int>(y*(scale/2))};};
            std::array<std::pair<int,int> *,6> offsets{&system_font_offset,&large_font_offset,&small_font_offset,&smaller_font_offset,&ticker_font_offset,&console_font_offset};
            std::array<std::pair<int,int> *,6> shadows{&system_font_shadow,&large_font_shadow,&small_font_shadow,&smaller_font_shadow,&ticker_font_shadow,&console_font_shadow};
            for(std::size_t i=0;i<6;++i) {
                *offsets[i]=pair(category_requested[i].offset_x,category_requested[i].offset_y);
                *shadows[i]=pair(category_requested[i].shadow_x,category_requested[i].shadow_y);
            }
            bool replace_matches=category_applied_height!=get_resolution().height ||
                                 category_applied_enabled!=category_requested_enabled || !category_have_applied;
            for(std::size_t i=0;i<6;++i) {
                const auto &old=category_applied[i];
                const auto &next=category_requested[i];
                replace_matches|=old.match_family!=next.match_family || (next.match_family &&
                    (old.enabled!=next.enabled || old.size!=next.size || old.width!=next.width));
            }
            if(replace_matches)clear_matched_category_fonts();
            category_applied=category_requested;category_applied_height=get_resolution().height;
            category_applied_enabled=category_requested_enabled;
            category_any_family_match=std::any_of(category_applied.begin(),category_applied.end(),
                [](const auto &spec){return spec.enabled && spec.match_family;});
            category_have_applied=true;category_dirty=false;category_rejected_error.clear();++category_generation;
            auto faces=FontCategories::effective_config().actual_faces;
            for(std::size_t i=0;i<6;++i) {
                CategoryMetrics metrics;
                if(category_uses_matched_family(static_cast<int>(i))) {
                    if(replace_matches)faces[i]="waiting for text";
                }
                else faces[i]=*slots[i] && category_font_metrics(*slots[i],metrics,true)?metrics.face:"native / disabled";
            }
            FontCategories::category_font_actual_faces(faces);
            FontCategories::category_font_runtime_status("Fonts ready / generation "+std::to_string(category_generation)+" / viewport "+
                std::to_string(get_resolution().width)+"x"+std::to_string(get_resolution().height));
        }catch(...){category_dirty=false;category_rejected_error="Font refresh failed; inspect category log";FontCategories::category_font_runtime_status(category_rejected_error);}
    }
    bool category_font_request_applied(std::string &error) noexcept {
        if(!category_rejected_error.empty()){error=category_rejected_error;return false;}
        if(category_dirty || !category_have_applied || category_applied_height!=get_resolution().height ||
           category_applied_enabled!=category_requested_enabled || category_applied!=category_requested) {
            error="Font refresh pending; wait for the next rendered frame";return false;
        }
        return true;
    }
    void apply_text_category_panel(std::string text,std::int16_t x,std::int16_t y,std::int16_t width,std::int16_t height,
                                   const ColorARGB &color,FontAlignment alignment) noexcept {
        try {
            if(!category_panel_font)return;
            Text item{category_wide(text),x,y,static_cast<std::int16_t>(x+width),static_cast<std::int16_t>(y+height),color,{},alignment,category_panel_font};
            draw_category_text_now(item);
        }catch(...){}
    }
    bool draw_category_font_sample(const std::string &family,int weight,std::wstring text,
                                   std::int16_t x,std::int16_t y,std::int16_t width,std::int16_t height,
                                   const ColorARGB &color) noexcept {
        try {
            const auto viewport_height=get_resolution().height;
            if(family.empty() || !viewport_height || !category_d3d_resources())return false;
            if(family!=category_sample_family || weight!=category_sample_weight || viewport_height!=category_sample_height) {
                category_sample_family=family;
                category_sample_weight=weight;
                category_sample_height=viewport_height;
                if(category_sample_font) {
                    category_metric_cache.erase(category_sample_font);
                    category_sample_font->Release();
                    category_sample_font=nullptr;
                }
                CategorySpec spec;
                spec.family=family;
                spec.size=16;
                spec.weight=weight;
                std::string error;
                if(!category_create(spec,category_sample_font,error,FontCategories::PanelLayout::scale))return false;
            }
            if(!category_sample_font)return false;
            return draw_category_text_now({std::move(text),x,y,static_cast<std::int16_t>(x+width),
                                          static_cast<std::int16_t>(y+height),color,{},ALIGN_LEFT,category_sample_font});
        }catch(...){return false;}
    }
    void apply_text_category_panel_control(std::string text,std::int16_t x,std::int16_t y,
                                          std::int16_t width,std::int16_t height,const ColorARGB &color,
                                          bool center_horizontal) noexcept {
        try {
            if(!category_panel_font || width<=0 || height<=0 || !get_resolution().height || !category_d3d_resources())return;
            auto wide=category_wide(text);
            if(wide.empty() || wide.size()>128)return;
            PanelInk ink;
            if(auto found=category_panel_ink_cache.find(wide);found!=category_panel_ink_cache.end())ink=found->second;
            else {
                TEXTMETRICW tm{};
                if(!category_panel_font->GetTextMetricsW(&tm) || tm.tmHeight<=0)return;
                ink={tm.tmHeight,0,tm.tmHeight};
                MAT2 matrix{};matrix.eM11.value=matrix.eM22.value=1;
                bool have_ink=false,failed=false;
                auto dc=category_panel_font->GetDC();
                for(wchar_t ch:wide) {
                    GLYPHMETRICS glyph{};
                    if(!dc || GetGlyphOutlineW(dc,static_cast<UINT>(ch),GGO_METRICS,&glyph,0,nullptr,&matrix)==GDI_ERROR){failed=true;break;}
                    if(!glyph.gmBlackBoxX || !glyph.gmBlackBoxY)continue;
                    const int top=tm.tmAscent-glyph.gmptGlyphOrigin.y;
                    ink.top=std::min(ink.top,top);ink.bottom=std::max(ink.bottom,top+static_cast<int>(glyph.gmBlackBoxY));have_ink=true;
                }
                if(!have_ink || failed)ink={0,tm.tmHeight,tm.tmHeight};
                if(category_panel_ink_cache.size()>=256)category_panel_ink_cache.clear();
                category_panel_ink_cache.emplace(wide,ink);
            }
            const double scale=get_resolution().height/480.0;
            RECT clip{static_cast<LONG>(std::lround(x*scale)),static_cast<LONG>(std::lround(y*scale)),
                      static_cast<LONG>(std::lround((x+width)*scale)),static_cast<LONG>(std::lround((y+height)*scale))};
            clip.left=std::max<LONG>(0,clip.left);clip.top=std::max<LONG>(0,clip.top);
            clip.right=std::min<LONG>(get_resolution().width,clip.right);clip.bottom=std::min<LONG>(get_resolution().height,clip.bottom);
            if(clip.right<=clip.left || clip.bottom<=clip.top || FAILED(calibration_state->Capture()))return;
            struct Restore {bool begun=false;~Restore(){if(begun)calibration_sprite->End();calibration_state->Apply();}} restore;
            if(FAILED(calibration_sprite->Begin(D3DXSPRITE_ALPHABLEND|D3DXSPRITE_DONOTSAVESTATE)))return;
            restore.begun=true;PerfTrace::count(PerfTrace::sprite_begins);
            dev->SetScissorRect(&clip);dev->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE);
            const auto top=static_cast<LONG>(std::lround((clip.top+clip.bottom-ink.top-ink.bottom)/2.0));
            RECT draw{clip.left,top,clip.right,top+ink.line_height+2};
            category_panel_font->DrawTextW(calibration_sprite,wide.data(),static_cast<int>(wide.size()),&draw,
                DT_SINGLELINE|DT_NOCLIP|(center_horizontal?DT_CENTER:DT_LEFT),calibration_color(color));
        }catch(...){}
    }
    int font_overlay_line_height(GenericFont font) noexcept {
        try {
            if(!get_resolution().height)return -1;
            auto *resource=get_override_font(font);CategoryMetrics metrics;
            if(resource && category_font_metrics(resource,metrics)) {
                std::pair<int,int> offset{},shadow{};calibration_legacy_offsets(resource,offset,shadow);
                return std::max(1,static_cast<int>(std::ceil((metrics.height+std::abs(shadow.second))*480.0/get_resolution().height)));
            }
            return std::max<int>(1,font_pixel_height(font));
        }catch(...){return -1;}
    }
    std::pair<int,int> font_overlay_offset(GenericFont font) noexcept {
        try {
            auto *resource=get_override_font(font);
            if(!resource || !get_resolution().height)return {};
            std::pair<int,int> offset{},shadow{};calibration_legacy_offsets(resource,offset,shadow);
            double scale=get_resolution().height/480.0;
            return {static_cast<int>(std::lround(offset.first/scale)),static_cast<int>(std::lround(offset.second/scale))};
        }catch(...){return {};}
    }
    int font_overlay_text_width(const std::string &text,GenericFont font) noexcept {
        try {auto *f=get_override_font(font);return f?category_measure_width(f,category_wide(text,CP_ACP),true):text_pixel_length(text.c_str(),font);}catch(...){return -1;}
    }
