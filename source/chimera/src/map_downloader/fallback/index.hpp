// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "embedded_index.hpp"
#include "vendor/json.hpp"
#include <string>
#include <stdexcept>
namespace ChimeraFallback {
    inline nlohmann::json halonet_index(const std::string &external,bool &used_external) {
        using nlohmann::json;
        auto index=json::parse(embedded_halonet_index);
        used_external=false;
        try {
            if(external.empty() || external.size()>4*1024*1024)return index;
            auto update=json::parse(external,[](int depth,json::parse_event_t,json &){
                if(depth>32)throw std::runtime_error("Index nesting limit");
                return true;
            });
            if(!update.is_object() || !update.contains("format_version") || !update["format_version"].is_number_integer() ||
                update["format_version"]!=1 || !update.contains("index") || !update["index"].is_object())return index;
            for(auto it=update["index"].begin();it!=update["index"].end();++it) {
                if(it.key().size()>64 || !it->is_array())continue;
                auto &dest=index["index"][it.key()];
                if(!dest.is_array())dest=json::array();
                for(const auto &v:*it)if(v.is_string() && v.get_ref<const std::string &>().size()<=64 && dest.size()<32)dest.push_back(v);
            }
            used_external=true;
        }catch(const std::exception &){}
        return index;
    }
}
