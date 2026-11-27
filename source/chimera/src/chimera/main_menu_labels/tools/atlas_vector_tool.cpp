// SPDX-License-Identifier: GPL-3.0-only
// Build-time own-vector text only. This tool reads scalar rectangles/captions,
// never an original Halo bitmap. Its output is a cropped white-alpha overlay.
#include "vector.cpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <zstd.h>

namespace Chimera {
    void add_game_exit_event(EventFunction, EventPriority) {}
    void add_map_load_event(EventFunction, EventPriority) {}
    namespace TextCalibration {
        void widget_bridge_frame() noexcept {}
        std::string loaded_ui_language() { return "unknown"; }
    }
    namespace MainMenuLabels {
        void set_image_generator(LabelImageGenerator) noexcept {}
        void invalidate_images() noexcept {}
    }
}
using namespace Chimera::MainMenuLabels;
namespace fs = std::filesystem;
static std::wstring wide(const std::string &text) {
    const auto size=MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if(size<=0)return {};
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    if(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), size)!=size)return {};
    return result;
}
int main(int argc,char **argv) {
    if(argc!=4)return 2;
    std::ifstream manifest(argv[1]);if(!manifest)return 3;
    const fs::path output=argv[2],font=argv[3];
    if(!fs::is_regular_file(font))return 4;
    fs::create_directories(output);
    unsigned count=0;std::string line;
    while(std::getline(manifest,line)) {
        if(line.empty() || line[0]=='#')continue;
        std::istringstream row(line);std::string stem,caption;
        unsigned width,height,weight,expansion=0;Bounds target;
        if(!(row>>stem>>width>>height>>weight>>target.left>>target.top>>target.right>>target.bottom>>std::quoted(caption)))return 5;
        row>>std::ws;
        if(!row.eof() && (!(row>>expansion) || expansion>100))return 5;
        if(stem.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_")!=std::string::npos ||
           !width || !height || width>2048 || height>1024 || !target.valid() || target.left<0 || target.top<0 ||
           target.right>static_cast<int>(width) || target.bottom>static_cast<int>(height) || (weight!=400 && weight!=700))return 6;
        FontChoice choice{L"Arimo",font.wstring(),static_cast<int>(weight)};
        Dib dib;Bounds ink;const auto text=wide(caption);
        if(text.empty() || !draw_vector(choice,text.c_str(),dib,ink)) {
            std::cerr<<"Atlas font/outline failed "<<stem<<'\n';return 7;
        }
        const auto mask=fit_mask(dib,ink,target,width,height);
        std::vector<std::uint32_t> pixels(mask.size());
        const auto alpha_at=[&mask](std::size_t position) {
            return Chimera::MainMenuLabels::byte(mask[position]);
        };
        for(unsigned y=0;y<height;y++)for(unsigned x=0;x<width;x++) {
            const auto i=static_cast<std::size_t>(y)*width+x;
            auto alpha=alpha_at(i);
            // Advance the antialiased edge by a fraction of one texel inside
            // the measured ink box; there is no blur and no new pixels outside it.
            if(expansion && alpha<255 &&
               static_cast<int>(x)>=target.left && static_cast<int>(x)<target.right &&
               static_cast<int>(y)>=target.top && static_cast<int>(y)<target.bottom) {
                auto neighbor=alpha;
                if(x>0)neighbor=std::max(neighbor,alpha_at(i-1));
                if(x+1<width)neighbor=std::max(neighbor,alpha_at(i+1));
                if(y>0)neighbor=std::max(neighbor,alpha_at(i-width));
                if(y+1<height)neighbor=std::max(neighbor,alpha_at(i+width));
                alpha+=((neighbor-alpha)*expansion+50U)/100U;
            }
            // Native A8Y8 HUD words store matching luminance/alpha channels.
            // Preserve that edge convention when promoted to an ARGB texture.
            pixels[i]=alpha*0x01010101U;
        }
        std::ofstream file(output/(stem+".argb"),std::ios::binary);
        file.write(reinterpret_cast<const char *>(pixels.data()),static_cast<std::streamsize>(pixels.size()*4));
        if(!file)return 8;
        std::vector<unsigned char> compressed(ZSTD_compressBound(pixels.size()*4));
        const auto bytes=ZSTD_compress(compressed.data(),compressed.size(),pixels.data(),pixels.size()*4,19);
        if(ZSTD_isError(bytes))return 10;
        std::ofstream packed(output/(stem+".zst"),std::ios::binary);
        packed.write(reinterpret_cast<const char *>(compressed.data()),static_cast<std::streamsize>(bytes));
        if(!packed)return 11;
        ++count;
    }
    unload_fonts();
    std::cout<<"ATLAS_VECTOR_PASS overlays="<<count<<" GDI_objects="<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<<'\n';
    return count?0:9;
}
