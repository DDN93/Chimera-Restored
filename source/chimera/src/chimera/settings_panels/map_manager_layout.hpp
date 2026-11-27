// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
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
    struct CatalogLayout {unsigned rows;double list_top,action_top,detail_top,summary_top,minimum_height;};
    constexpr CatalogLayout catalog_layout(bool compact) noexcept {
        return compact?CatalogLayout{3,140,216,238,260,326}:CatalogLayout{5,140,264,286,308,374};
    }
    struct OperationsLayout {unsigned rows;double list_top,primary_top,secondary_top,detail_top,counters_top,error_top,minimum_height;};
    constexpr OperationsLayout operations_layout(bool compact) noexcept {
        return compact?OperationsLayout{3,92,168,192,216,236,256,326}:OperationsLayout{5,92,216,240,264,284,304,374};
    }
    constexpr OperationsLayout installed_layout(bool compact) noexcept {
        const auto base=operations_layout(compact);
        return {base.rows,base.list_top+24,base.primary_top+24,base.secondary_top+24,
            base.detail_top+24,base.counters_top+24,base.error_top+24,base.minimum_height+24};
    }
    struct CollectionsLayout {
        unsigned rows;
        double list_top, action_top, detail_top, minimum_height;
    };
    constexpr CollectionsLayout collections_layout(bool compact) noexcept {
        return compact?CollectionsLayout{3,116,192,218,292}:CollectionsLayout{5,116,240,266,340};
    }
    // Five readable sections, with Single maps/Collections nested under Download maps.
    // Keep the backend View values unchanged; the two download views share one section.
    inline constexpr unsigned map_nav_tabs=5,map_nav_columns=3;
    constexpr bool download_view(View view) noexcept {return view==View::Catalog || view==View::Collections;}
    constexpr double content_offset(View view) noexcept {return download_view(view)?48.0:24.0;}
    constexpr double minimum_height(bool compact) noexcept {return compact?374.0:422.0;}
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
    constexpr unsigned rows(bool compact) noexcept {return compact?3:5;}
    constexpr std::size_t clamp_page(std::size_t page,std::size_t count,unsigned row_count) noexcept {
        return !count || !row_count?0:std::min(page,((count-1)/row_count)*row_count);
    }
    constexpr std::size_t previous_page(std::size_t page,unsigned row_count) noexcept {
        return page>row_count?page-row_count:0;
    }
    constexpr std::size_t next_page(std::size_t page,std::size_t count,unsigned row_count) noexcept {
        return row_count && page<count && count-page>row_count?page+row_count:page;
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
