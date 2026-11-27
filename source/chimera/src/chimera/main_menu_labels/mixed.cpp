// SPDX-License-Identifier: GPL-3.0-only
#include "mixed.hpp"
#include "compiled.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include <cstdint>
#include <cstring>
#include <iterator>
#include <utility>
#include <zstd.h>

namespace Chimera::MainMenuLabels {
    namespace {
        struct MixedAsset {
            std::uint64_t reference;
            std::uint32_t clear_rows, offset, bytes;
        };
        // Generated vector words and their newly generated shadow only.
        // No original panel, background, logo or Halo bitmap pixels.
        #include "mixed_data.inc"
        int language_index(const char *language) noexcept {
            if(!language) return -1;
            if(!std::strcmp(language,"ja")) language="jp";
            if(!std::strcmp(language,"ko")) language="kr";
            if(!std::strcmp(language,"zh")) language="tw";
            constexpr const char *names[]={"de","en","es","fr","it","jp","kr","tw"};
            for(unsigned i=0;i<std::size(names);++i) if(!std::strcmp(language,names[i]))return static_cast<int>(i);
            return -1;
        }
        const MixedAsset *asset_for(const char *language,unsigned label,unsigned frame) noexcept {
            const int index=language_index(language);
            if(index<0 || label<42 || label>43 || frame)return nullptr;
            return &mixed_assets[static_cast<unsigned>(index)*2+label-42];
        }
        static_assert(std::size(mixed_assets)==16);
    }
    bool compiled_mixed_frame_info(const char *language,unsigned label,unsigned frame,CompiledFrameInfo &output) noexcept {
        const auto *asset=asset_for(language,label,frame);
        if(!asset || !asset->reference)return false;
        output={1024,512,2048,1024,asset->reference};
        return true;
    }
    bool render_compiled_mixed(const LabelImageRequest &request,const char *language,Image &output) noexcept {
        const auto *asset=asset_for(language,request.label,request.frame);
        if(!asset || request.native.width!=1024 || request.native.height!=512 || request.native.argb.size()!=1024*512 ||
           request.target_width!=2048 || request.target_height!=1024 || reference_fingerprint(request.native)!=asset->reference ||
           asset->clear_rows<1 || asset->clear_rows>70 || asset->offset>std::size(mixed_data) || asset->bytes>std::size(mixed_data)-asset->offset)return false;
        const std::size_t title_pixels=2048*static_cast<std::size_t>(asset->clear_rows)*2;
        const auto *data=mixed_data+asset->offset;
        if(ZSTD_getFrameContentSize(data,asset->bytes)!=title_pixels*sizeof(std::uint32_t))return false;
        try {
            Image result;
            if(!resample_bilinear_2x(request.native,result))return false;
            const auto size=ZSTD_decompress(result.argb.data(),title_pixels*4,data,asset->bytes);
            if(ZSTD_isError(size) || size!=title_pixels*4)return false;
            // Outside the title strip retain the player's original panel with
            // texel-center bilinear filtering, matching native smooth borders.
            // The old lettering is replaced only by our own title strip. UVs,
            // widget geometry, colours and stored alpha convention are intact.
            output=std::move(result);
            return true;
        } catch(...) {return false;}
    }
}
