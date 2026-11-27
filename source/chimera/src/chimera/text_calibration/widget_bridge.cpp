#include "../diagnostics/perf_trace.hpp"
// SPDX-License-Identifier: GPL-3.0-only
// Instance layout cross-checked with Halo CE 1.0.10 disassembly and GPL-3.0 Balltze.
// No exported plugin ABI exists; these guarded integration points belong to strings.dll.
#include "widget_bridge.hpp"
#include "validation_cache.hpp"
#include "reference_fit_envelope.hpp"
#include "../chimera.hpp"
#include "../signature/hook.hpp"
#include "../signature/signature.hpp"
#include "../halo_data/tag.hpp"
#include "../halo_data/font.hpp"
#include "../halo_data/bitmaps.hpp"
#include "../halo_data/map.hpp"
#include "../halo_data/resolution.hpp"
#include "../fix/widescreen_fix.hpp"
#include "../font_categories/font_categories.hpp"
#include "../font_categories/font_policy.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <vector>
extern "C" { extern std::int32_t *widescreen_mouse_x,*widescreen_mouse_y; }
namespace Chimera::TextCalibration {
namespace {
#pragma pack(push,1)
    struct Widget {
        std::uint32_t tag; char *name; std::uint16_t controller;
        std::int16_t x,y; std::uint16_t type;
        std::uint8_t visible,regardless,never_events,pauses,deleted,pad[3];
        std::uint32_t created,closes,fades; float opacity;
        Widget *previous,*next,*parent,*child,*focused;
        std::byte opaque[0x1c]; std::uint16_t bitmap_index; std::byte tail[6];
    };
#pragma pack(pop)
    static_assert(sizeof(Widget)==0x60 && offsetof(Widget,parent)==0x30 && offsetof(Widget,bitmap_index)==0x58);
    struct Rect16 { std::int16_t top,left,bottom,right; };
    struct Scope { Widget *widget=nullptr; Rect quad{}; bool captured=false,alpha=false; };
    struct TextScope { Widget *widget=nullptr; std::byte *definition=nullptr; std::uint32_t position=0; int source=0; Rect clip{}; };
    ContextStack<Scope> scopes;
    ContextStack<TextScope> text_scopes;
    struct ServerScope { Rect cell{}; bool verified=false; };
    ContextStack<ServerScope> server_scopes;
    unsigned server_tag_generation=0;
    std::array<std::uint32_t,19> server_tags{};
    using Dispatch=void(__cdecl *)(Widget *,Rect16 *,std::uint32_t,std::uint32_t,std::uint32_t);
    using Render=void(__cdecl *)(Widget *,std::byte *,Rect16 *,std::uint32_t,std::uint32_t);
    using Input=void(__cdecl *)();
    const void *original_dispatch=nullptr,*original_text=nullptr,*original_spinner=nullptr,*original_input=nullptr;
    Hook dispatch_hook,text_hook,spinner_hook,input_hook;
    std::byte *globals=nullptr,*event_globals=nullptr;
    bool input_blocked=false; std::byte previous_drop{};
    bool ready=false;
    unsigned generation=1;
    struct Edit { std::uint32_t tag; std::byte *definition; Rect16 original; };
    std::vector<Edit> edits;
    unsigned long last_language_check=0;
    std::string language="unknown";
    struct Alpha { Rect normalized; std::uint32_t tag; };
    std::mutex cache_mutex;
    std::map<const BitmapData *,Alpha> alpha_cache;
    std::map<std::uint32_t,std::pair<const char *,std::string>> path_cache;
    thread_local ValidationCache<> validation_cache;

    bool readable(const void *pointer,std::size_t bytes) noexcept {
        PerfTrace::Scope perf_scope(PerfTrace::readable);
        return validation_cache.check(reinterpret_cast<std::uintptr_t>(pointer),bytes,[](std::uintptr_t p) noexcept {
            MEMORY_BASIC_INFORMATION info{}; PerfTrace::count(PerfTrace::virtual_queries);
            if(!VirtualQuery(reinterpret_cast<void *>(p),&info,sizeof(info)) || info.State!=MEM_COMMIT ||
                (info.Protect&(PAGE_NOACCESS|PAGE_GUARD)) || !info.Protect) return MemoryRegion{};
            const auto begin=reinterpret_cast<std::uintptr_t>(info.BaseAddress);
            if(info.RegionSize>UINTPTR_MAX-begin) return MemoryRegion{};
            return MemoryRegion{begin,begin+info.RegionSize,true};
        });
    }
    template<class T> T field(const std::byte *data,std::size_t at) { T value; std::memcpy(&value,data+at,sizeof(value)); return value; }
    Tag *safe_tag(std::uint32_t id,std::uint32_t klass=0) noexcept {
        auto *h=reinterpret_cast<TagDataHeader *>(get_tag_data_address());
        if(id==UINT32_MAX || !readable(h,sizeof(*h)) || h->tag_count>65535 || (id&65535)>=h->tag_count ||
            !readable(h->tag_array,h->tag_count*sizeof(Tag))) return nullptr;
        auto *tag=h->tag_array+(id&65535);
        if(tag->id.whole_id!=id || (klass && tag->primary_class!=klass)) return nullptr;
        return tag;
    }
    std::string tag_path(Tag *tag) {
        if(!tag) return {};
        const std::lock_guard<std::mutex> lock(cache_mutex);
        auto cached=path_cache.find(tag->id.whole_id);
        if(cached!=path_cache.end() && cached->second.first==tag->path) return cached->second.second;
        std::string result;
        for(unsigned i=0;i<256;++i) {
            if(!readable(tag->path+i,1)) return {};
            unsigned char c=tag->path[i];
            if(!c) { if(path_cache.size()<65535) path_cache[tag->id.whole_id]={tag->path,result}; return result; }
            if(c<32 || c==127 || c=='[' || c==']' || c=='=') return {};
            result+=static_cast<char>(c);
        }
        return {};
    }
    Tag *widget_tag(Widget *w) noexcept {
        if(!readable(w,sizeof(*w)) || w->deleted || w->type>6) return nullptr;
        auto *tag=safe_tag(w->tag,0x44654c61);
        return tag && readable(tag->data,1004) ? tag : nullptr;
    }
    double translation_x() noexcept {
        if(!widescreen_fix_enabled()) return 0;
        const auto &r=get_resolution();
        return r.height ? (r.width*480.0/r.height-640)/2:0;
    }
    Rect component(std::byte *def,std::uint32_t position) {
        auto r=field<Rect16>(def,0x24);
        double x=static_cast<std::int16_t>(position&65535)+translation_x();
        double y=static_cast<std::int16_t>(position>>16);
        return {x+r.left,y+r.top,x+r.right,y+r.bottom};
    }
    bool identify(Widget *w,Binding &b) {
        PerfTrace::Scope perf_scope(PerfTrace::identify);
        std::vector<std::string> parts;
        std::set<Widget *> visited;
        Widget *root=nullptr;
        for(auto *p=w;p;p=p->parent) {
            if(parts.size()>=32 || !visited.insert(p).second) return false;
            auto *tag=widget_tag(p);
            auto path=tag_path(tag);
            if(path.empty()) return false;
            if(p==w) b.path=path;
            unsigned ordinal=0,steps=0;
            auto *q=p;
            while(q->previous) {
                auto *prev=q->previous;
                if(++steps>512 || !widget_tag(prev) || prev->next!=q || prev->parent!=p->parent) return false;
                if(prev->tag==p->tag) ++ordinal;
                q=prev;
            }
            parts.push_back(path+"@"+std::to_string(ordinal));
            root=p;
        }
        if(!globals || !readable(globals,52)) return false;
        auto *active=field<Widget *>(globals,0);
        if(root!=active) return false;
        b.menu=tag_path(widget_tag(root));
        for(auto it=parts.rbegin();it!=parts.rend();++it) { if(!b.ancestry.empty()) b.ancestry+='>'; b.ancestry+=*it; }
        // Bounded profile metadata; rejection preserves original rendering.
        return b.ancestry.size()<=2048;
    }
    void __cdecl dispatch(Widget *w,Rect16 *clip,std::uint32_t pos,std::uint32_t focused,std::uint32_t nifty) noexcept {
        struct Pass { Pass() { validation_cache.enter(); } ~Pass() { validation_cache.leave(); } } pass;
        scopes.push({w,{},false});
        reinterpret_cast<Dispatch>(const_cast<void *>(original_dispatch))(w,clip,pos,focused,nifty);
        scopes.pop();
    }
    void render(Render original,Widget *w,std::byte *def,Rect16 *clip,std::uint32_t pos,std::uint32_t focused,int source) noexcept {
        // Actual cdecl arguments, after the dispatcher ran game-data handlers.
        Rect bounds{};
        if(readable(clip,sizeof(*clip))) bounds={double(clip->left)+translation_x(),double(clip->top),double(clip->right)+translation_x(),double(clip->bottom)};
        text_scopes.push({w,def,pos,source,bounds});
        original(w,def,clip,pos,focused);
        text_scopes.pop();
    }
    void __cdecl textbox(Widget *w,std::byte *d,Rect16 *c,std::uint32_t p,std::uint32_t f) noexcept { render(reinterpret_cast<Render>(const_cast<void *>(original_text)),w,d,c,p,f,1); }
    void __cdecl spinner(Widget *w,std::byte *d,Rect16 *c,std::uint32_t p,std::uint32_t f) noexcept { render(reinterpret_cast<Render>(const_cast<void *>(original_spinner)),w,d,c,p,f,2); }
    void refresh_server_tags() {
        if(server_tag_generation==generation)return;
        server_tags.fill(UINT32_MAX);
        const std::string base="ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\";
        auto id=[&](const std::string &name){auto *tag=get_tag((base+name).c_str(),0x44654c61);return tag?tag->id.whole_id:UINT32_MAX;};
        server_tags[0]=id("server_item_server_name");server_tags[1]=id("server_item_map");
        server_tags[2]=id("join_game_items_list");server_tags[3]=id("join_game_screen");
        for(unsigned i=0;i<15;++i)server_tags[4+i]=id("server_item_"+std::to_string(i+1));
        server_tag_generation=generation;
    }
    void __cdecl category_dispatch(Widget *w,Rect16 *clip,std::uint32_t pos,std::uint32_t focused,std::uint32_t nifty) noexcept {
        // Reuse only positive mappings within this synchronous outer render,
        // never across frames. Live identity/hierarchy fields remain checked for
        // every cell. No full binding or sibling scan is enabled in category mode.
        const bool outer=w && !w->parent;
        struct Pass {
            bool active;
            explicit Pass(bool value):active(value){if(active)validation_cache.enter();}
            ~Pass(){if(active)validation_cache.leave();}
        } pass(outer);
        reinterpret_cast<Dispatch>(const_cast<void *>(original_dispatch))(w,clip,pos,focused,nifty);
    }
    void __cdecl category_textbox(Widget *w,std::byte *def,Rect16 *clip,std::uint32_t pos,std::uint32_t focused) noexcept {
        ServerScope context;
        try {
            refresh_server_tags();
            // w is the live argument owned by the original engine callback,
            // which immediately dereferences it too. No arbitrary pointer scan.
            if(w && w->tag!=UINT32_MAX && (w->tag==server_tags[0] || w->tag==server_tags[1])) {
                PerfTrace::Scope timing(PerfTrace::server_cell);
                struct Pass { Pass(){validation_cache.enter();}~Pass(){validation_cache.leave();} } pass;
                auto *tag=widget_tag(w);
                auto *row=tag?w->parent:nullptr;auto *row_tag=widget_tag(row);
                auto *list=row_tag?row->parent:nullptr;auto *list_tag=widget_tag(list);
                auto *root=list_tag?list->parent:nullptr;auto *root_tag=widget_tag(root);
                if(tag && tag->data==def && w->type==1 && w->visible && !w->child &&
                   row_tag && row->visible && std::find(server_tags.begin()+4,server_tags.end(),row->tag)!=server_tags.end() &&
                   list_tag && list->visible && list->tag==server_tags[2] && root_tag && root->visible &&
                   root->tag==server_tags[3] && !root->parent && readable(globals,52) && field<Widget *>(globals,0)==root &&
                   readable(clip,sizeof(*clip))) {
                    const Rect dispatch_clip{double(clip->left)+translation_x(),double(clip->top),double(clip->right)+translation_x(),double(clip->bottom)};
                    context.cell=intersection(component(def,pos),dispatch_clip);
                    context.verified=usable(context.cell);
                }
            }
        }catch(...){}
        server_scopes.push(context);
        struct Pop {~Pop(){server_scopes.pop();}} pop;
        reinterpret_cast<Render>(const_cast<void *>(original_text))(w,def,clip,pos,focused);
    }
    void __cdecl input() noexcept {
        if(text_editor_owns_input() || FontCategories::category_editor_owns_input()) {
            if(!input_blocked) { previous_drop=event_globals[1]; input_blocked=true; }
            event_globals[1]=std::byte{1};
            std::memset(event_globals+12,0,256); // Four engine queues, eight 8-byte events each.
            return;
        }
        if(input_blocked) {
            std::memset(event_globals+12,0,256);
            event_globals[1]=previous_drop; input_blocked=false;
        }
        reinterpret_cast<Input>(const_cast<void *>(original_input))();
    }

    // Scan executable PE sections, require a unique match. Never guess an address.
    std::byte *unique(const std::vector<int> &pattern) {
        auto *base=reinterpret_cast<std::byte *>(GetModuleHandleW(nullptr));
        auto *dos=reinterpret_cast<IMAGE_DOS_HEADER *>(base);
        if(!readable(dos,sizeof(*dos)) || dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<0 || dos->e_lfanew>0x10000) return nullptr;
        auto *nt=reinterpret_cast<IMAGE_NT_HEADERS32 *>(base+dos->e_lfanew);
        if(!readable(nt,sizeof(*nt)) || nt->Signature!=IMAGE_NT_SIGNATURE || nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 || nt->FileHeader.NumberOfSections>32) return nullptr;
        auto *sec=reinterpret_cast<IMAGE_SECTION_HEADER *>(reinterpret_cast<std::byte *>(&nt->OptionalHeader)+nt->FileHeader.SizeOfOptionalHeader); std::byte *found=nullptr;
        for(unsigned s=0;s<nt->FileHeader.NumberOfSections;++s) {
            if(!(sec[s].Characteristics&IMAGE_SCN_MEM_EXECUTE)) continue;
            auto *start=base+sec[s].VirtualAddress; auto size=sec[s].Misc.VirtualSize;
            if(size>32*1024*1024 || !readable(start,size) || size<pattern.size()) continue;
            for(std::size_t i=0;i+pattern.size()<=size;++i) {
                bool match=true; for(std::size_t j=0;j<pattern.size();++j) if(pattern[j]>=0 && static_cast<unsigned char>(start[i+j])!=pattern[j]) { match=false; break; }
                if(match) { if(found) return nullptr; found=start+i; }
            }
        }
        return found;
    }
    bool relative_call(std::byte *at,std::byte *target) { return at[0]==std::byte{0xe8} && at+5+field<std::int32_t>(at,1)==target; }
}
    bool initialize_widget_bridge(std::string &diagnostic,bool categories_only) noexcept {
        try {
            if(ready) return true;
            auto *d=unique({0x83,0xec,0x18,0x8b,0x0d,-1,-1,-1,-1,0x53,0x55,0x8b,0x6c,0x24,0x24,0x8b,0x45,0,0x8b,0x55,0x24,0x25,0xff,0xff,0,0,0xc1,0xe0,5,0x56});
            auto *t=unique({0x83,0xec,0x7c,0x53,0x8b,0x9c,0x24,0x84,0,0,0,0x55,0x8b,0xac,0x24,0x8c,0,0,0,0x8b,0x8d,0xf8,0,0,0});
            auto *s=unique({0x83,0xec,0x7c,0x53,0x8b,0x9c,0x24,0x84,0,0,0,0x8b,0x43,0x24,0x55,0x8b,0xac,0x24,0x8c,0,0,0,0x57,0x33,0xff});
            auto *g=unique({0x33,0xc0,0xb9,0x0d,0,0,0,0xbf,-1,-1,-1,-1,0xf3,0xab,0x39,0x1d});
            auto *e=unique({0x33,0xc0,0xb9,0x43,0,0,0,0xbf,-1,-1,-1,-1,0xf3,0xab,0x8d,0x44,0x24,4});
            auto *i=unique({0xe8,-1,-1,-1,-1,0x38,0x1d,-1,-1,-1,-1,0x0f,0x84,-1,-1,-1,-1,0x38,0x1d,-1,-1,-1,-1});
            if(!d || !t || !s || !g || !e || !i || !relative_call(d+0x2db,t) || !relative_call(d+0x29a,s)) {
                diagnostic="Bridge disabled: CE 1.0.10 signatures/call graph not uniquely recognized"; return false;
            }
            auto *in=i+5+field<std::int32_t>(i,1);
            const unsigned char input_prologue[]={0x55,0x8b,0xec,0x83,0xe4,0xf8,0x83,0xec,0x28,0x53,0x55,0x56,0x57};
            auto *draw1=get_chimera().get_signature("widescreen_menu_text_sig").data();
            auto *draw2=get_chimera().get_signature("widescreen_menu_text_2_sig").data();
            if(!readable(in,sizeof(input_prologue)) || std::memcmp(in,input_prologue,sizeof(input_prologue)) || draw1<t || draw1>=t+0x384 || draw2<s || draw2>=s+0x560) {
                diagnostic="Bridge disabled: renderer or input ABI mismatch"; return false;
            }
            globals=field<std::byte *>(g,8); event_globals=field<std::byte *>(e,8);
            if(!readable(globals,52) || !readable(event_globals,268)) { diagnostic="Bridge disabled: invalid widget globals"; return false; }
            if(!categories_only) {
                write_function_override(d,dispatch_hook,reinterpret_cast<void *>(dispatch),&original_dispatch);
                write_function_override(t,text_hook,reinterpret_cast<void *>(textbox),&original_text);
                write_function_override(s,spinner_hook,reinterpret_cast<void *>(spinner),&original_spinner);
            } else {
                write_function_override(d,dispatch_hook,reinterpret_cast<void *>(category_dispatch),&original_dispatch);
                write_function_override(t,text_hook,reinterpret_cast<void *>(category_textbox),&original_text);
            }
            write_function_override(in,input_hook,reinterpret_cast<void *>(input),&original_input);
            FlushInstructionCache(GetCurrentProcess(),nullptr,0);
            ready=true;
            diagnostic=categories_only?"CE 1.0.10 category input bridge + bounded name/map cell context":
                "CE 1.0.10 widget/text/spinner/input bridge installed (candidate; Halo test required)";
            return true;
        }
        catch(...) {
            input_hook.rollback(); spinner_hook.rollback(); text_hook.rollback(); dispatch_hook.rollback();
            globals=nullptr; diagnostic="Bridge disabled: installation failed; hooks rolled back"; return false;
        }
    }
    bool current_widget_binding(Binding &b,const char **reject_reason) noexcept {
        PerfTrace::Scope perf_scope(PerfTrace::binding);
        auto reject=[&](const char *reason) noexcept {if(reject_reason)*reject_reason=reason;return false;};
        if(reject_reason)*reject_reason=nullptr;
        try {
            if(!ready) return reject("bridge_not_ready");
            auto *scope=text_scopes.current(); auto *parent=scopes.current();
            if(!scope) return reject("text_scope_missing");
            if(!parent) return reject("dispatch_scope_missing");
            if(parent->widget!=scope->widget) return reject("scope_widget_mismatch");
            auto *tag=widget_tag(scope->widget);
            if(!tag) return reject("widget_tag_invalid");
            if(tag->data!=scope->definition) return reject("definition_mismatch");
            if(!scope->widget->visible) return reject("widget_hidden");
            if(!identify(scope->widget,b)) return reject("hierarchy_invalid_or_inactive_root");
            b.instance=scope->widget; b.type=scope->widget->type; b.generation=generation;
            b.scope_source=scope->source; b.dispatch_clip=scope->clip;
            b.widget=component(tag->data,scope->position); b.clickable=b.widget; b.visible=b.widget;
            b.canonical_width=b.widget.right-b.widget.left;b.canonical_height=b.widget.bottom-b.widget.top;
            for(const auto &edit:edits) if(edit.tag==tag->id.whole_id && edit.definition==tag->data) {
                b.canonical_width=edit.original.right-edit.original.left;
                b.canonical_height=edit.original.bottom-edit.original.top;break;
            }
            b.clickable_available=b.type==1 && !scope->widget->never_events && field<std::uint32_t>(tag->data,0x54)>0;
            if(b.clickable_available) {
                double x=static_cast<std::int16_t>(scope->position&65535)+translation_x(), y=static_cast<std::int16_t>(scope->position>>16);
                auto *child=scope->widget;
                for(auto *p=child->parent;p;p=p->parent) {
                    x-=child->x; y-=child->y;
                    auto *pt=widget_tag(p); if(!pt) { b.clickable_available=false; break; }
                    auto rect=field<Rect16>(pt->data,0x24);
                    b.clickable=intersection(b.clickable,{x+rect.left,y+rect.top,x+rect.right,y+rect.bottom}); child=p;
                }
                b.clickable_available=b.clickable_available && usable(b.clickable);
            }
            b.editable=(field<std::uint32_t>(tag->data,0x11e)&2)!=0;
            b.background=field<std::uint32_t>(tag->data,0x44)!=UINT32_MAX;
            // A static row's leaf label owns its full live component height;
            // the native draw origin can exclude top padding. Do not confuse
            // that origin with a clip. No tree scan or persistent pointer proof.
            ReferenceLeafLabelProof label_proof;
            label_proof.exact_instance=parent->widget==scope->widget;
            label_proof.active_hierarchy=true; // identify() succeeded above
            label_proof.current_generation=b.generation==generation;
            label_proof.matching_definition=tag->data==scope->definition;
            label_proof.leaf=!scope->widget->child && field<std::uint32_t>(tag->data,0x3e0)==0;
            label_proof.has_background=b.background;
            label_proof.has_events=field<std::uint32_t>(tag->data,0x54)!=0;
            label_proof.has_game_inputs=field<std::uint32_t>(tag->data,0x48)!=0;
            label_proof.has_conditional=field<std::uint32_t>(tag->data,0x2d4)!=0;
            label_proof.clickable=b.clickable_available;label_proof.editable=b.editable;
            label_proof.draw_source=1;label_proof.scope_source=scope->source;label_proof.widget_type=b.type;
            if(b.type==1 && b.scope_source==1 && label_proof.leaf && !b.background &&
               !label_proof.has_events && !label_proof.has_game_inputs && !b.editable) {
                auto *row=scope->widget->parent;auto *row_tag=widget_tag(row);
                label_proof.static_parent=row_tag && row->type==0 &&
                    field<std::uint32_t>(row_tag->data,0x48)==0 &&
                    field<std::uint32_t>(row_tag->data,0x54)==0 &&
                    field<std::uint32_t>(row_tag->data,0x2d4)==0;
            }
            b.verified_static_leaf_label=verified_leaf_label(label_proof);
            if(parent->captured) { b.visible=parent->quad; b.alpha=parent->alpha; }
            if(!usable(b.widget) || !usable(b.visible))return reject("geometry_invalid");
            return true;
        } catch(...) { return reject("binding_exception"); }
    }
    bool category_server_cell(Rect &bounds) noexcept {
        auto *scope=server_scopes.current();if(!scope || !scope->verified)return false;
        bounds=scope->cell;return true;
    }
    void trace_widget_context(BindingTraceContext &out) noexcept {
        // There is deliberately no call to this probe in the trace-off path.
        // Only already guarded helpers may dereference engine-owned pointers.
        try {
            out={};out.generation=generation;
            if(!ready)return;
            auto *scope=text_scopes.current();auto *parent=scopes.current();
            out.text_scope_present=scope!=nullptr;out.dispatch_scope_present=parent!=nullptr;
            out.same_scope_widget=scope&&parent&&scope->widget==parent->widget;
            if(scope) {
                out.text_scope_source=scope->source;
                out.dispatch_clip=scope->clip;out.dispatch_clip_available=usable(scope->clip);
                if(auto *tag=widget_tag(scope->widget)) {
                    out.text_scope_path=tag_path(tag);out.text_scope_type=scope->widget->type;
                    out.definition_matches_tag=tag->data==scope->definition;
                }
            }
            if(parent) {
                if(auto *tag=widget_tag(parent->widget)) {
                    out.dispatch_scope_path=tag_path(tag);out.dispatch_scope_type=parent->widget->type;
                    Binding verified;
                    if(identify(parent->widget,verified)) {
                        out.hierarchy_verified=true;out.known_menu=std::move(verified.menu);
                        out.known_ancestry=std::move(verified.ancestry);
                    }
                }
            }
        } catch(...) { /* Diagnostic failure cannot affect the original draw. */ }
    }
    void capture_widget_quad(Rect quad,Rect uv) noexcept {
        try {
            auto *scope=scopes.current();
            if(!ready || !scope || scope->captured || (text_scopes.current() && text_scopes.current()->widget==scope->widget) || !usable(quad)) return;
            scope->quad=quad; scope->captured=true;
            auto *tag=widget_tag(scope->widget); if(!tag) return;
            auto *bitmaptag=safe_tag(field<std::uint32_t>(tag->data,0x44),0x6269746d);
            if(!bitmaptag || !readable(bitmaptag->data,sizeof(Bitmap))) return;
            auto *bitmap=reinterpret_cast<Bitmap *>(bitmaptag->data);
            unsigned idx=scope->widget->bitmap_index;
            if(idx>=bitmap->bitmap_data.count || bitmap->bitmap_data.count>4096 || !readable(bitmap->bitmap_data.address,bitmap->bitmap_data.count*sizeof(BitmapData))) return;
            auto *item=reinterpret_cast<BitmapData *>(bitmap->bitmap_data.address)+idx;
            const std::lock_guard<std::mutex> lock(cache_mutex);
            auto it=alpha_cache.find(item);
            if(it!=alpha_cache.end() && it->second.tag==bitmaptag->id.whole_id) {
                auto visible=alpha_rectangle_clipped(quad,uv,it->second.normalized);
                if(usable(visible)) { scope->quad=visible; scope->alpha=true; }
            }
        } catch(...) {}
    }
    void capture_widget_bitmap(BitmapData *b) noexcept {
        try {
            if(!b || b->type!=BITMAP_DATA_TYPE_2D || b->width<=0 || b->height<=0 || b->width>1024 || b->height>1024) return;
            auto path=tag_path(safe_tag(b->tag_id.whole_id,0x6269746d));
            if(path.rfind("ui\\",0)!=0) return;
            unsigned bytes=b->format==BITMAP_DATA_FORMAT_A4R4G4B4 || b->format==BITMAP_DATA_FORMAT_A1R5G5B5 || b->format==BITMAP_DATA_FORMAT_A8Y8?2:
                b->format==BITMAP_DATA_FORMAT_A8R8G8B8?4:b->format==BITMAP_DATA_FORMAT_A8?1:0;
            if(!bytes || b->pixels_size<b->width*b->height*static_cast<int>(bytes) || (b->flags&((1<<BITMAP_DATA_FLAGS_SWIZZLED_BIT)|(1<<BITMAP_DATA_FLAGS_COMPRESSED_BIT))) || !readable(b->base_address,b->width*b->height*bytes)) return;
            Rect a{double(b->width),double(b->height),0,0}; const auto *pixels=static_cast<const std::uint8_t *>(b->base_address);
            for(int y=0;y<b->height;++y) for(int x=0;x<b->width;++x) {
                auto *p=pixels+(y*b->width+x)*bytes;
                unsigned alpha=bytes==4?p[3]:bytes==1?p[0]:b->format==BITMAP_DATA_FORMAT_A4R4G4B4?p[1]>>4:b->format==BITMAP_DATA_FORMAT_A1R5G5B5?p[1]>>7:p[1];
                if(alpha) { a.left=std::min(a.left,double(x)); a.top=std::min(a.top,double(y)); a.right=std::max(a.right,double(x+1)); a.bottom=std::max(a.bottom,double(y+1)); }
            }
            const std::lock_guard<std::mutex> lock(cache_mutex);
            if(usable(a) && alpha_cache.size()<1024) alpha_cache[b]={{a.left/b->width,a.top/b->height,a.right/b->width,a.bottom/b->height},b->tag_id.whole_id};
        } catch(...) {}
    }
    void widget_bridge_new_map() noexcept { const std::lock_guard<std::mutex> lock(cache_mutex); ++generation; edits.clear(); path_cache.clear(); alpha_cache.clear(); scopes.clear(); text_scopes.clear(); language="unknown"; last_language_check=0; }
    void widget_bridge_frame() noexcept {
        PerfTrace::Scope perf_scope(PerfTrace::widget_frame);
        struct Pass { Pass(){validation_cache.enter();} ~Pass(){validation_cache.leave();} } pass;
        if(!ready || (last_language_check && GetTickCount()-last_language_check<1000)) return;
        last_language_check=GetTickCount();
        try {
            language="unknown";
            auto *h=reinterpret_cast<TagDataHeader *>(get_tag_data_address());
            if(!readable(h,sizeof(*h)) || h->tag_count>65535 || !readable(h->tag_array,h->tag_count*sizeof(Tag))) return;
            for(unsigned i=0;i<h->tag_count;++i) {
                auto *tag=h->tag_array+i;
                if(tag->primary_class!=0x75737472 || tag_path(tag)!="ui\\shell\\strings\\common_button_captions" || !readable(tag->data,12)) continue;
                auto count=field<std::uint32_t>(tag->data,0); auto *entries=field<std::byte *>(tag->data,4);
                if(count!=8 || !readable(entries,8*20)) return;
                std::vector<std::u16string> captions;
                for(unsigned j=0;j<count;++j) {
                    auto size=field<std::uint32_t>(entries+j*20,0); auto *text=field<char16_t *>(entries+j*20,12);
                    if(size<2 || size>1024 || size%2 || !readable(text,size)) return;
                    auto units=size/2; if(text[units-1]!=0) return;
                    while(units && text[units-1]==0) --units;
                    captions.emplace_back(text,units);
                }
                language=language_from_captions(captions); return;
            }
        } catch(...) { language="unknown"; }
    }
    std::string loaded_ui_language() { return language; }
    std::uint32_t localized_rules_font(std::uint32_t original, bool &compact) noexcept {
        compact = false;
        if(!FontCategories::custom_font_native_tag_allowed(original))return original;
        const bool japanese = language == "ja";
        const bool korean = language == "ko";
        const bool taiwanese = language == "zh";
        if(!japanese && !korean && !taiwanese) return original;

        static unsigned checked_generation = 0;
        static std::uint32_t checked_original = UINT32_MAX;
        static std::uint32_t selected = UINT32_MAX;
        if(checked_generation == generation && checked_original == original) {
            compact = taiwanese && selected != original;
            return selected;
        }
        checked_generation = generation;
        checked_original = selected = original;

        struct Pass {
            Pass() { validation_cache.enter(); }
            ~Pass() { validation_cache.leave(); }
        } pass;
        try {
            constexpr auto font_class = TagClassInt::TAG_CLASS_FONT;
            auto *console = safe_tag(original, font_class);
            if(!console || tag_path(console) != "old tags\\internal system plain") return original;

            auto *header = reinterpret_cast<const TagDataHeader *>(get_tag_data_address());
            for(unsigned i = 0; i < header->tag_count; ++i) {
                auto *tag = header->tag_array + i;
                const char *path = taiwanese ? "ui\\large_ui" : "ui\\small_ui";
                if(tag->primary_class != font_class || tag_path(tag) != path) continue;
                if((tag->id.whole_id & 65535) != i || !readable(tag->data, sizeof(Font))) break;
                const auto &font = *reinterpret_cast<const Font *>(tag->data);
                const auto height = font.ascending_height + font.descending_height + font.leading_height;
                const auto count = font.characters.count;
                const auto *glyphs = reinterpret_cast<const FontCharacter *>(font.characters.address);
                if(height <= 0 || height > (taiwanese ? 19 : 15) || !count || count > 32767 ||
                   !readable(glyphs, count * sizeof(*glyphs))) break;

                // Require visible glyphs from the active writing system and
                // the punctuation and ASCII used by Halo's formatted values.
                const std::array<std::uint16_t, 6> required = japanese
                    ? std::array<std::uint16_t, 6>{0x30B2, 0x30FC, 0x6642, ':', '0', 'A'}
                    : korean ? std::array<std::uint16_t, 6>{0xAC00, 0xAC01, 0xAC04, ':', '0', 'A'}
                             : std::array<std::uint16_t, 6>{0x4E00, 0x4EBA, 0x4E09, ':', '0', 'A'};
                const auto covered = std::all_of(required.begin(), required.end(), [&](auto codepoint) {
                    return std::any_of(glyphs, glyphs + count, [&](const FontCharacter &glyph) {
                        return glyph.character == codepoint && glyph.bitmap_width > 0 && glyph.bitmap_height > 0;
                    });
                });
                if(covered) selected = tag->id.whole_id;
                break;
            }
        } catch(...) {
            return original;
        }
        compact = taiwanese && selected != original;
        return selected;
    }
    bool widget_editor_safe() noexcept {
        if(!ready || !readable(globals,52) || !widget_tag(field<Widget *>(globals,0))) return false;
        const auto &h=get_map_header();
        return h.is_valid() && (h.game_type==MAP_USER_INTERFACE || (h.game_type==MAP_SINGLE_PLAYER && field<std::int16_t>(globals,0x12)>0));
    }
    bool category_editor_safe_bridge() noexcept {
        // Category preview changes fonts, never a widget definition/hitbox.
        // Unlike Widget mode, it is valid in an actual multiplayer pause menu.
        struct Pass { Pass(){validation_cache.enter();} ~Pass(){validation_cache.leave();} } pass;
        if(!ready || !readable(globals,52) || !widget_tag(field<Widget *>(globals,0)))return false;
        const auto &h=get_map_header();
        return h.is_valid() && (h.game_type==MAP_USER_INTERFACE ||
            ((h.game_type==MAP_SINGLE_PLAYER || h.game_type==MAP_MULTIPLAYER) && field<std::int16_t>(globals,0x12)>0));
    }
    bool widget_edit_supported(const Binding &b,std::string &reason) noexcept {
        try {
            auto *w=static_cast<Widget *>(b.instance); auto *tag=widget_tag(w);
            if(!ready || b.generation!=generation || !tag || loaded_ui_language()=="unknown") { reason="Unrecognized map/instance"; return false; }
            Binding current;
            if(!identify(w,current) || current.ancestry!=b.ancestry || w->type!=1 || w->child || b.editable ||
                field<std::uint32_t>(tag->data,0x48) || field<std::uint32_t>(tag->data,0x3e0) || field<std::uint32_t>(tag->data,0x2d4)) {
                reason="Widget mode requires a static leaf textbox (no dynamic input/children)"; return false;
            }
            for(auto *p=w->parent;p;p=p->parent) if(!widget_tag(p) || p->type==2 || p->type==3) {
                reason="List/spinner hierarchy: Text Only"; return false;
            }
            // A tag shared by two active instances cannot be changed for just one instance.
            unsigned count=0,visited=0;
            std::vector<Widget *> pending;
            if(auto *root=field<Widget *>(globals,0)) pending.push_back(root);
            std::set<Widget *> seen;
            while(!pending.empty()) {
                auto *p=pending.back(); pending.pop_back();
                if(!seen.insert(p).second) continue;
                if(++visited>2048 || !widget_tag(p)) { reason="Unverifiable active hierarchy"; return false; }
                if(p->tag==w->tag) ++count;
                if(p->child) pending.push_back(p->child);
                if(p->next) pending.push_back(p->next);
                if(p->type==2 || p->type==3) {
                    auto *extra=field<Widget *>(reinterpret_cast<std::byte *>(p),0x4c);
                    if(extra) { if(!widget_tag(extra)) { reason="Unverifiable spinner/list extra"; return false; } pending.push_back(extra); }
                }
            }
            if(count!=1) { reason="Tag shared by multiple active instances: Text Only"; return false; }
            reason="Static unique leaf: engine rendering and hit testing read the same bounds"; return true;
        } catch(...) { reason="Widget validation failed"; return false; }
    }
    void restore_widget_edits() noexcept {
        for(const auto &edit:edits) {
            auto *tag=safe_tag(edit.tag,0x44654c61);
            if(tag && tag->data==edit.definition && readable(tag->data,1004)) std::memcpy(tag->data+0x24,&edit.original,sizeof(edit.original));
        }
        edits.clear();
    }
    bool apply_widget_edit(const Binding &b,const Adjustment &a,std::string &reason) noexcept {
        try {
            if(!(a.mask&(WIDGET_X|WIDGET_Y|WIDGET_W|WIDGET_H))) return true;
            if(!widget_edit_supported(b,reason)) return false;
            auto *tag=widget_tag(static_cast<Widget *>(b.instance));
            if(std::any_of(edits.begin(),edits.end(),[&](const Edit &e){return e.tag==tag->id.whole_id;})) return false;
            auto original=field<Rect16>(tag->data,0x24), r=original;
            int x=(a.mask&WIDGET_X)?std::lround(a.widget_dx):0, y=(a.mask&WIDGET_Y)?std::lround(a.widget_dy):0;
            int dw=(a.mask&WIDGET_W)?std::lround(a.widget_dw):0,dh=(a.mask&WIDGET_H)?std::lround(a.widget_dh):0;
            if(original.right-original.left+dw<8 || original.bottom-original.top+dh<8 ||
                std::abs(int(original.left)+x)>4096 || std::abs(int(original.top)+y)>4096 ||
                std::abs(int(original.right)+x+dw)>4096 || std::abs(int(original.bottom)+y+dh)>4096) { reason="Invalid widget size/position"; return false; }
            r.left+=x; r.right+=x+dw; r.top+=y; r.bottom+=y+dh;
            auto *w=static_cast<Widget *>(b.instance);
            if(w->parent) {
                auto *parent=widget_tag(w->parent);
                if(!parent) { reason="Parent disappeared"; return false; }
                auto pr=field<Rect16>(parent->data,0x24);
                if(r.left+w->x<pr.left || r.right+w->x>pr.right || r.top+w->y<pr.top || r.bottom+w->y>pr.bottom) {
                    reason="Widget edit would escape its parent: position/size unchanged"; return false;
                }
            }
            // Same live definition is consumed by dispatcher (0x24) and hit test (0x24).
            // No alternative hitbox is invented. Parents and children are never patched.
            edits.push_back({tag->id.whole_id,tag->data,original});
            std::memcpy(tag->data+0x24,&r,sizeof(r));
            return true;
        } catch(...) { reason="Widget edit allocation failed"; return false; }
    }
    bool widget_cursor(double &x,double &y) noexcept {
        if(!readable(widescreen_mouse_x,4) || !readable(widescreen_mouse_y,4)) return false;
        x=*widescreen_mouse_x+translation_x(); y=*widescreen_mouse_y;
        return std::isfinite(x) && std::isfinite(y);
    }
}
