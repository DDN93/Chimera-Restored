// SPDX-License-Identifier: GPL-3.0-only
// Independent semantic policy preserves existing v3 profile slots.
#pragma once
#include "geometry.hpp"
#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace Chimera::TextCalibration {
    enum class DynamicServerCell { none, server_name, map, type, players, ping };
    struct ServerCellRoleProof {
        std::string_view widget_path, menu, ancestry;
        bool active_instance_hierarchy_verified=false, original_cell_verified=false;
        bool editable=false;
        int draw_source=0,scope_source=0;
        unsigned widget_type=0;
        Alignment alignment=Alignment::left;
    };
    namespace ServerCellDetail {
        inline std::string_view node_path(std::string_view node) noexcept {
            const auto at=node.rfind('@');
            if(at==std::string_view::npos || !at || node.size()-at-1>3)return {};
            auto ordinal=node.substr(at+1);if(ordinal.empty())return {};
            unsigned n=0;for(char c:ordinal){if(c<'0'||c>'9')return {};n=n*10+unsigned(c-'0');}
            return n<=512?node.substr(0,at):std::string_view{};
        }
    }
    // The bridge has already validated the active root, pointers, visibility,
    // linked siblings and generation. Verify the exact four-node semantic chain
    // from that Binding; do not infer a dynamic role merely from a suffix.
    inline DynamicServerCell verified_dynamic_server_cell(const ServerCellRoleProof &p) noexcept {
        constexpr std::string_view root="ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\";
        constexpr std::string_view screen="ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\join_game_screen";
        constexpr std::string_view list="ui\\shell\\main_menu\\multiplayer_type_select\\join_game\\join_game_items_list";
        if(!p.active_instance_hierarchy_verified || !p.original_cell_verified || p.editable ||
           p.draw_source!=1 || p.scope_source!=1 || p.widget_type!=1 ||
           p.alignment!=Alignment::left || p.menu!=screen)return DynamicServerCell::none;
        std::array<std::string_view,4> nodes;std::size_t start=0;
        for(unsigned i=0;i<4;++i){
            const auto end=p.ancestry.find('>',start);
            if((i<3 && end==std::string_view::npos) || (i==3 && end!=std::string_view::npos))return DynamicServerCell::none;
            nodes[i]=ServerCellDetail::node_path(p.ancestry.substr(start,end==std::string_view::npos?end:end-start));
            if(nodes[i].empty())return DynamicServerCell::none;
            if(end!=std::string_view::npos)start=end+1;
        }
        if(nodes[0]!=screen || nodes[1]!=list || nodes[3]!=p.widget_path || !nodes[2].starts_with(root))return DynamicServerCell::none;
        const auto parent=nodes[2].substr(root.size());constexpr std::string_view row="server_item_";
        if(!parent.starts_with(row))return DynamicServerCell::none;
        const auto n=parent.substr(row.size());
        if(!((n.size()==1&&n[0]>='1'&&n[0]<='9') || (n.size()==2&&n[0]=='1'&&n[1]>='0'&&n[1]<='5')))return DynamicServerCell::none;
        if(!p.widget_path.starts_with(root))return DynamicServerCell::none;
        const auto field=p.widget_path.substr(root.size());
        if(field=="server_item_server_name")return DynamicServerCell::server_name;
        if(field=="server_item_map")return DynamicServerCell::map;
        if(field=="server_item_type")return DynamicServerCell::type;
        if(field=="server_item_players")return DynamicServerCell::players;
        if(field=="server_item_ping")return DynamicServerCell::ping;
        return DynamicServerCell::none;
    }
    inline bool server_cell_ellipsis_allowed(DynamicServerCell kind) noexcept {
        return kind==DynamicServerCell::server_name || kind==DynamicServerCell::map;
    }
    // Literal '|' is a glyph unless immediately followed by one of the FIVE
    // legacy controls. No invented || escape and no dangling-pipe rejection.
    inline bool plain_dynamic_cell_text(std::u16string_view text) noexcept {
        if(text.empty() || text.size()>1024)return false;
        for(std::size_t i=0;i<text.size();++i){const auto c=text[i];
            if(c<32 || c==127 || (c>=0xd800&&c<=0xdfff) || (c>=0xe000&&c<=0xf8ff))return false;
            if(c==u'|'&&i+1<text.size())switch(text[i+1]){
                case u'n':case u'r':case u'l':case u'c':case u't':return false;
            }
        }
        return true;
    }
    enum class ServerCellFitStatus { unsupported_role, unsupported_text, complete,
                                     truncated, no_fitting_ellipsis, budget_exhausted };
    struct ServerCellFitResult {
        std::u16string displayed;
        ServerCellFitStatus status=ServerCellFitStatus::unsupported_role;
        DynamicServerCell kind=DynamicServerCell::none;
        unsigned measurements=0;
        std::size_t retained_code_units=0;
        bool valid=false, truncated=false;
        const char *reason="Original: unverified or non-elliptic dynamic server cell";
    };
    // fits() measures actual selected font and invokes reference_layout with
    // FULL native text metrics/bounds, preserving the original horizontal anchor.
    // On missing glyphs/invalid metrics it must return false. Max12measurements.
    // Return is an observed fitting prefix, not an optimal-prefix claim under
    // non-monotone kerning. Cache by changed text+font/geometry/generation.
    template<class Fits>
    ServerCellFitResult fit_dynamic_server_cell(const ServerCellRoleProof &proof,
            std::u16string_view text,Fits &&fits,unsigned max_measurements=12) {
        ServerCellFitResult out;out.kind=verified_dynamic_server_cell(proof);
        if(!server_cell_ellipsis_allowed(out.kind))return out;
        out.status=ServerCellFitStatus::unsupported_text;
        out.reason="Original: dynamic cell contains unsupported control/icon/Unicode run";
        if(!plain_dynamic_cell_text(text))return out;
        if(max_measurements>12)max_measurements=12;
        auto check=[&](std::u16string_view candidate){if(out.measurements>=max_measurements)return false;++out.measurements;return fits(candidate);};
        if(!max_measurements){out.status=ServerCellFitStatus::budget_exhausted;out.reason="Original: cell-fit budget exhausted";return out;}
        if(check(text)){out.displayed=text;out.retained_code_units=text.size();out.valid=true;out.status=ServerCellFitStatus::complete;out.reason="Complete dynamic server cell fits";return out;}
        constexpr std::u16string_view suffix=u"...";
        if(out.measurements>=max_measurements){out.status=ServerCellFitStatus::budget_exhausted;out.reason="Original: cell-fit budget exhausted";return out;}
        if(!check(suffix)){out.status=ServerCellFitStatus::no_fitting_ellipsis;out.reason="Original: ellipsis unavailable or outside cell";return out;}
        std::size_t low=0,high=text.size();std::u16string best(suffix);
        while(low+1<high && out.measurements<max_measurements){const auto middle=low+(high-low)/2;
            std::u16string trial(text.substr(0,middle));trial+=suffix;
            if(check(trial)){low=middle;best=std::move(trial);}else high=middle;
        }
        out.displayed=std::move(best);out.retained_code_units=low;out.valid=true;out.truncated=true;
        out.status=ServerCellFitStatus::truncated;
        out.reason="Dynamic server cell explicitly truncated; original engine data retained";return out;
    }
}
