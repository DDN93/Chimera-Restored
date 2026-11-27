// SPDX-License-Identifier: GPL-3.0-only
#include "digital.hpp"
#include "compiled.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include <zstd.h>
#include <cstring>
#include <iterator>
#include <utility>
namespace Chimera::MainMenuLabels {
    namespace {
        struct DigitalAsset { std::uint64_t reference;std::uint32_t offset,bytes; };
        #include "digital_data.inc"
        constexpr CompiledLabel descriptor{"ui\\hud\\bitmaps\\sniper\\caption",1};
        int index_of(const char *language) noexcept {
            if(!language)return -1;
            if(!std::strcmp(language,"ja"))language="jp";
            if(!std::strcmp(language,"ko"))language="kr";
            if(!std::strcmp(language,"zh"))language="tw";
            constexpr const char *languages[]={"de","en","es","fr","it","jp","kr","tw"};
            for(unsigned i=0;i<std::size(languages);i++)if(!std::strcmp(language,languages[i]))return static_cast<int>(i);
            return -1;
        }
        static_assert(std::size(digital_assets)==8);
    }
    const CompiledLabel *compiled_digital_label(unsigned label) noexcept {
        return label==47?&descriptor:nullptr;
    }
    bool compiled_digital_frame_info(const char *language,unsigned label,unsigned frame,CompiledFrameInfo &output) noexcept {
        const auto index=index_of(language);
        if(index<0 || label!=47 || frame!=0)return false;
        output={512,128,1024,256,digital_assets[index].reference};return true;
    }
    bool render_compiled_digital(const LabelImageRequest &request,const char *language,Image &output) noexcept {
        const auto index=index_of(language);
        if(index<0 || request.label!=47 || request.frame!=0 || request.native.width!=512 || request.native.height!=128 ||
           request.target_width!=1024 || request.target_height!=256)return false;
        const auto &asset=digital_assets[index];
        if(reference_fingerprint(request.native)!=asset.reference || asset.offset>std::size(digital_data) ||
           asset.bytes>std::size(digital_data)-asset.offset)return false;
        constexpr std::size_t bytes=1024*256*4;
        const auto *compressed=digital_data+asset.offset;
        if(ZSTD_getFrameContentSize(compressed,asset.bytes)!=bytes)return false;
        try {
            Image result{1024,256,std::vector<std::uint32_t>(1024*256)};
            const auto decoded=ZSTD_decompress(result.argb.data(),bytes,compressed,asset.bytes);
            if(ZSTD_isError(decoded) || decoded!=bytes)return false;
            output=std::move(result);return true;
        }
        catch(...) { return false; }
    }
}
