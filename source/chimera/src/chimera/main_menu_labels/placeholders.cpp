// SPDX-License-Identifier: GPL-3.0-only
#include "placeholders.hpp"
#include "compiled.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include <cstring>
#include <iterator>
#include <utility>
#include <zstd.h>
namespace Chimera::MainMenuLabels {
    namespace {
        struct PlaceholderAsset { const char *path;std::uint64_t reference;std::uint32_t offset,bytes; };
        #include "placeholders_data.inc"
        bool known_language(const char *language) noexcept {
            constexpr const char *names[]={"de","en","es","fr","it","jp","kr","tw","ja","ko","zh"};
            if(language)for(auto name:names)if(!std::strcmp(name,language))return true;
            return false;
        }
        const PlaceholderAsset *entry(unsigned label,unsigned frame=0) noexcept {
            return label>=48 && label<60 && frame==0?&placeholder_assets[label-48]:nullptr;
        }
        const auto descriptors=[] {std::array<CompiledLabel,12> r{};for(unsigned i=0;i<12;++i)r[i]={placeholder_assets[i].path,1};return r;}();
        static_assert(std::size(placeholder_assets)==12);
    }
    const CompiledLabel *compiled_placeholder_label(unsigned label) noexcept {return entry(label)?&descriptors[label-48]:nullptr;}
    bool compiled_placeholder_frame_info(const char *language,unsigned label,unsigned frame,CompiledFrameInfo &output) noexcept {
        const auto *a=entry(label,frame);if(!a || !known_language(language))return false;
        output={128,128,512,512,a->reference};return true;
    }
    bool render_compiled_placeholder(const LabelImageRequest &request,const char *language,Image &output) noexcept {
        const auto *a=entry(request.label,request.frame);
        if(!a || !known_language(language) || request.native.width!=128 || request.native.height!=128 ||
           request.target_width!=512 || request.target_height!=512 || reference_fingerprint(request.native)!=a->reference ||
           a->offset>std::size(placeholder_data) || a->bytes>std::size(placeholder_data)-a->offset)return false;
        const auto *data=placeholder_data+a->offset;constexpr std::size_t bytes=512*512*4;
        if(ZSTD_getFrameContentSize(data,a->bytes)!=bytes)return false;
        try {Image result{512,512,std::vector<std::uint32_t>(512*512)};
            const auto n=ZSTD_decompress(result.argb.data(),bytes,data,a->bytes);
            if(ZSTD_isError(n)||n!=bytes)return false;
            output=std::move(result);return true;
        } catch(...) {return false;}
    }
}
