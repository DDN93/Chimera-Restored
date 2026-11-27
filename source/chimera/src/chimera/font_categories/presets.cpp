// SPDX-License-Identifier: GPL-3.0-only
#include "model.hpp"
#include "presets_data.hpp"

namespace Chimera::FontCategories {
    bool first_run_config(const Config &current,std::string_view language,std::string_view aspect,Config &result) {
        if(current.initialized)return false;
        auto preset=resolve_preset(language,aspect,current);
        if(!preset.found)return false;
        preset.config.enabled=true;
        preset.config.mode=Mode::Manual;
        preset.config.initialized=true;
        result=std::move(preset.config);
        return true;
    }
    namespace {
        std::string normalized_language(std::string_view input) {
            std::string language(input);
            for(auto &c:language)if(c>='A' && c<='Z')c=static_cast<char>(c+'a'-'A');
            if(language=="ja")return "jp";
            if(language=="ko")return "kr";
            if(language=="zh" || language=="zh-tw" || language=="zh_tw")return "tw";
            return language;
        }
        bool supported_aspect(std::string_view aspect) {
            return aspect=="4:3" || aspect=="16:9" || aspect=="21:9";
        }
        void copy_preset_fonts(PresetResolution &result,const std::array<Data::FontData,category_count> &fonts) {
            for(std::size_t i=0;i<category_count;++i) {
                const auto &s=fonts[i];
                auto &font=result.config.manual[i];
                font={s.enabled,s.size,s.width,s.weight,s.x,s.y,2,2,s.family};
                font.match_family=s.match_family;
            }
        }
    }
    Config editable_config(const Config &current,std::string_view language,std::string_view aspect) {
        auto result=current.mode==Mode::Automatic?resolve_preset(language,aspect,current).config:current;
        result.mode=Mode::Manual;
        return result;
    }
    PresetResolution resolve_preset(std::string_view language,std::string_view aspect,const Config &baseline) {
        PresetResolution result;
        result.config=baseline;
        result.config.mode=Mode::Automatic;
        result.language=normalized_language(language);
        result.aspect=std::string(aspect);
        if(!supported_aspect(aspect)) {
            result.source="manual baseline";
            result.status="No validated aspect profile; manual category values retained";
            return result;
        }
        for(const auto &preset:Data::user_presets)if(result.language==preset.language) {
            copy_preset_fonts(result,preset.fonts);
            result.found=true;
            result.source=preset.label;
            result.status="Imported user calibration";
            return result;
        }
        result.source="manual baseline";
        result.status="Unknown UI language; manual category values retained";
        return result;
    }
}
