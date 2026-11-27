// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <string_view>

namespace Chimera::FontCategories {
    struct FontFamilyMatch {
        std::string_view pixels_sha256;
        std::size_t character_count, pixel_bytes;
        int ascent, descent;
        const char *family;
        int weight;
        const char *alternate_family = nullptr;
        int alternate_weight = 400;
        bool keep_menu_clip_bottom = false;
    };

    // Local r220 asset audit. The pixel digest is independent of map addresses
    // and tag IDs. Alternatives are tested styles, not source attributions.
    inline constexpr FontFamilyMatch font_family_matches[] = {
        // System and English Large share their visible glyph art.
        {"409538ee5415f062d44faa0c98c1de1d27aaf2af1c762cc7e20d4b33f5a0ef78",224,48048,17,4,"Overpass ExtraBold",400},
        {"e0655467395b61bc89e4a9dd34a2cec68d674f7121957e47dfce172703db3395",224,27906,17,4,"Overpass ExtraBold",400},
        {"6808903bad781c3f792087b669f58f3b8210187885f2d5d8809a1e34e45c0b65",224,24864,12,3,"Consolas",400},
        // DE, ES, FR and IT share Large/Small and Gamespy.
        {"4ee479de800e314b8a92836f220a93873fb55ec81145469000564cfaaaca9a93",367,48892,13,3,"Overpass",700},
        {"b636fd1a8483264d2191cd4f2f8f89ce4e210339b169edb1140e243e32fa5d2e",367,40665,12,2,"Overpass ExtraBold",400},
        {"b78bfacf0d883b19b4f38a1eb314879b4d4c8de86092b582b715f321e3da06de",663,31066,9,2,"Verdana",700},
        {"a17411e26026a40fde6c5a9cacc401cb1ddfabc929afde4251e72449d937f0b7",224,15456,14,3,"Overpass Heavy",400},
        {"c525c03cec9c96e007ab547712df415ab5ff819dd58eb79c460f279df3950b60",1186,51231,11,3,"Arial",700,"Arimo",700},
        // Select locale-specific outlines even when a cross-locale face scores
        // similarly on the comparison sample.
        {"eb69ae0e54b611d4df9c7e17c2d4c87e7d8264ce68dfe09d6382f08e03d32148",758,263020,16,3,"Source Han Sans",700},
        {"40bf1b11039ff74f9ab66765cd0a175758c63bb7417eec5177528fdc3273c684",758,133014,11,2,"Source Han Sans",700},
        {"3c1aa719445069843accccf37bc2d6a8a89e0e0d4d7581a4a06f105946c029cb",758,114959,10,2,"Source Han Sans",700},
        {"2825681404f58628598c5f787558341cde0ec24b0ffbdc7293f435a5b7d7f935",758,106444,10,2,"Source Han Sans",400},
        {"cbef39b0b56156b934dadca54a3230b6755a366e959cc5a4431cdcdf918510db",663,240649,15,7,"Source Han Sans K",700},
        {"520d1c5cd7d6879176fb10d07e4207397e064d8b14160fe2160053b63b13cef2",663,119658,11,2,"Gulim",400},
        {"9ce9036238ce0d20e5d9b1e6e1d1a3bf038dd214bc62fd8f5ae170e3de39dafb",1195,444480,15,4,"Source Han Sans TC",700},
        // TW Small/Smaller and Ticker use half-width Latin alongside full-width Han.
        {"228037963bfb98b7aca3bb3f073645d0d7084226d8c2a0af8d68d1598bbd80ff",1195,407160,15,4,"LXGW WenKai Mono TC",700},
        {"222f7cf15ece213d8eb74c092a6b59b8e51c791928a5051957865252432f947c",1195,271200,12,3,"Noto Sans Mono CJK TC",400,
         nullptr,400,true}
    };

    constexpr const FontFamilyMatch *match_r220_font_family(std::string_view hash, std::size_t characters,
                                                            std::size_t bytes, int ascent, int descent) noexcept {
        for(const auto &entry:font_family_matches) {
            if(entry.character_count==characters && entry.pixel_bytes==bytes && entry.ascent==ascent && entry.descent==descent &&
               entry.pixels_sha256==hash) return &entry;
        }
        return nullptr;
    }
}
