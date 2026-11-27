// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <string>
#include <string_view>
#include <set>
namespace Chimera::SettingsPanels::MapManagerUI {
    enum class View { Local, Catalog, Downloads, Settings, Installed, Collections };
    enum class Filter { All, Installed, Available };
    enum class Sort { Name, SizeAscending, SizeDescending };
    inline constexpr std::size_t selection_limit=16;
    inline constexpr std::array<unsigned,18> upload_rates={
        8,16,32,64,128,256,384,512,768,1024,1536,2048,3072,4096,6144,8192,12288,16384};
    inline unsigned step_upload_rate(unsigned current,bool increase) noexcept {
        if(increase) {
            const auto next=std::upper_bound(upload_rates.begin(),upload_rates.end(),current);
            return next==upload_rates.end()?upload_rates.back():*next;
        }
        const auto next=std::lower_bound(upload_rates.begin(),upload_rates.end(),current);
        return next==upload_rates.begin()?upload_rates.front():*(next-1);
    }
    // Five readable sections, with Single maps/Collections nested under Download maps.
    // Keep the backend View values unchanged; the two download views share one section.
    inline constexpr unsigned map_nav_tabs=5,map_nav_columns=3;
    constexpr bool download_view(View view) noexcept {return view==View::Catalog || view==View::Collections;}
    constexpr double content_offset(View view) noexcept {return download_view(view)?48.0:24.0;}
    constexpr double minimum_height(bool compact) noexcept {return compact?374.0:422.0;}
    inline constexpr double row_height=18.0,row_pitch=24.0,row_gap=4.0;
    inline constexpr double scroll_width=12.0,scroll_gutter=scroll_width+4.0;
    // Both drawing and input reserve this many contiguous row action IDs.
    inline constexpr unsigned maximum_rows=20;

    constexpr unsigned fitted_rows(double top,double next_control) noexcept {
        const auto remaining=next_control-row_gap-top-row_height;
        return remaining<0.0?0:1+static_cast<unsigned>(std::min(remaining/row_pitch, double(maximum_rows-1)));
    }

    struct CatalogLayout {unsigned rows;double list_top,action_top,detail_top,summary_top;};
    constexpr CatalogLayout catalog_layout(double height) noexcept {
        constexpr double top=116.0;
        const double action=height-content_offset(View::Catalog)-110.0;
        return {fitted_rows(top,action),top,action,action+22,action+44};
    }

    struct OperationsLayout {unsigned rows;double list_top,primary_top,secondary_top,detail_top,counters_top,error_top;};
    constexpr OperationsLayout operations_layout(double height,bool installed) noexcept {
        const double top=installed?92.0:68.0;
        const double primary=height-content_offset(View::Installed)-158.0;
        return {fitted_rows(top,primary),top,primary,primary+24,primary+48,primary+68,primary+88};
    }

    struct CollectionsLayout {unsigned rows;double list_top,action_top,detail_top;};
    constexpr CollectionsLayout collections_layout(double height,bool member_list) noexcept {
        constexpr double top=116.0;
        const double detail=height-content_offset(View::Collections)-63.0;
        const double action=detail-26.0;
        return {fitted_rows(top,member_list?action:detail),top,action,detail};
    }

    constexpr unsigned visible_rows(View view,double height,bool member_list=false) noexcept {
        switch(view) {
            case View::Catalog:return catalog_layout(height).rows;
            case View::Collections:return collections_layout(height,member_list).rows;
            case View::Downloads:return operations_layout(height,false).rows;
            case View::Installed:return operations_layout(height,true).rows;
            default:return 0;
        }
    }
    constexpr double map_tab_width(double inner) noexcept {
        return (inner-4*(map_nav_columns-1))/map_nav_columns;
    }
    struct NavigationBounds {double left,top,width;};
    constexpr NavigationBounds map_navigation_bounds(unsigned index,double inner) noexcept {
        return {8+(index%map_nav_columns)*(map_tab_width(inner)+4),24+(index/map_nav_columns)*24.0,map_tab_width(inner)};
    }
    struct RemoveConfirmation {
        std::string id;std::uint64_t revision=0;
        bool matches(std::string_view selected,std::uint64_t current_revision) const noexcept {
            return !id.empty() && id==selected && revision==current_revision;
        }
        void clear() noexcept {id.clear();revision=0;}
        void arm(std::string_view selected,std::uint64_t current_revision) {id=selected;revision=current_revision;}
    };
    constexpr bool sharing_control_enabled(bool consent,bool shareable,bool verified,bool verifying) noexcept {
        return consent || (shareable && verified && !verifying);
    }
    constexpr bool remove_control_enabled(bool can_remove,bool verifying) noexcept {return can_remove&&!verifying;}
    constexpr int next_priority(int priority) noexcept {return (std::clamp(priority,0,2)+1)%3;}
    inline std::string folded(std::string_view input) {
        std::string result(input);for(char &c:result)if(c>='A'&&c<='Z')c=static_cast<char>(c+'a'-'A');return result;
    }
    inline bool search_match(std::string_view title,std::string_view map,std::string_view query) {
        return query.empty() || folded(title).find(folded(query))!=std::string::npos || folded(map).find(folded(query))!=std::string::npos;
    }
    template<class Entry> bool less_entry(const Entry &a,const Entry &b,Sort sort) {
        if(sort!=Sort::Name && a.bytes!=b.bytes) {
            if(!a.bytes || !b.bytes)return a.bytes!=0; // unknown sizes remain last
            return sort==Sort::SizeAscending?a.bytes<b.bytes:a.bytes>b.bytes;
        }
        const auto left=folded(a.title.empty()?a.map_name:a.title),right=folded(b.title.empty()?b.map_name:b.title);
        return left!=right?left<right:a.id<b.id;
    }
    inline bool toggle_selection(std::set<std::string> &selected,std::string_view id,bool downloadable) {
        auto found=selected.find(std::string(id));
        if(found!=selected.end()){selected.erase(found);return true;}
        if(!downloadable || id.empty() || selected.size()>=selection_limit)return false;
        selected.emplace(id);return true;
    }
    constexpr bool matches(bool installed,bool downloadable,Filter filter) noexcept {
        return filter==Filter::All || (filter==Filter::Installed?installed:downloadable&&!installed);
    }
    constexpr std::size_t last_page(std::size_t count,std::size_t row_count) noexcept {
        return row_count && count>row_count?count-row_count:0;
    }
    constexpr std::size_t clamp_page(std::size_t page,std::size_t count,std::size_t row_count) noexcept {
        return std::min(page,last_page(count,row_count));
    }
    constexpr std::size_t scroll_rows(std::size_t first,std::size_t count,std::size_t visible,int step) noexcept {
        const auto last=last_page(count,visible);
        first=std::min(first,last);
        if(step>=0)return first+std::min(last-first,static_cast<std::size_t>(step));
        return first-std::min(first,static_cast<std::size_t>(-static_cast<std::int64_t>(step)));
    }
    struct ScrollBar {
        double top=0,bottom=0,thumb_top=0,thumb_height=0;
        std::size_t last=0,rows=0;
        double thumb_bottom() const noexcept {return thumb_top+thumb_height;}
        std::size_t first_at(double thumb) const noexcept {
            if(!last || thumb<=top)return 0;
            const auto travel=bottom-top-thumb_height;
            if(thumb>=top+travel)return last;
            return static_cast<std::size_t>(std::round((thumb-top)/travel*last));
        }
    };
    constexpr ScrollBar scroll_bar(double top,std::size_t first,std::size_t count,std::size_t rows,double pitch=row_pitch) noexcept {
        const auto last=last_page(count,rows);
        if(!last)return {};
        const auto height=row_height+(rows-1)*pitch;
        const auto thumb=std::max(8.0,height*rows/count);
        const auto position=(height-thumb)*std::min(first,last)/last;
        return {top,top+height,top+position,thumb,last,rows};
    }
    // Remote metadata is always presented as a bounded single line. The backend
    // validates UTF-8; this guard preserves complete code points at the UI limit.
    inline std::string label(std::string_view input,std::size_t maximum=160) {
        std::string result(input.substr(0,maximum));
        if(input.size()>maximum) {
            std::size_t end=maximum;
            while(end && (static_cast<unsigned char>(input[end])&0xc0)==0x80)--end;
            result.resize(end);result+="...";
        }
        for(char &c:result)if(static_cast<unsigned char>(c)<32 || c==127)c=' ';
        return result;
    }
}
