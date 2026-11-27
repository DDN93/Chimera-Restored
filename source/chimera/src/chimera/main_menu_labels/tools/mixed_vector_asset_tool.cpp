// SPDX-License-Identifier: GPL-3.0-only
// Build-time only: regenerate title strips from scalar geometry and licensed fonts.
#include "vector.cpp"
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
namespace Chimera {
    void add_game_exit_event(EventFunction,EventPriority){}
    void add_map_load_event(EventFunction,EventPriority){}
    namespace TextCalibration {
        void widget_bridge_frame() noexcept{}
        std::string loaded_ui_language(){return "unknown";}
    }
    namespace MainMenuLabels {
        void set_image_generator(LabelImageGenerator) noexcept{}
        void invalidate_images() noexcept{}
    }
}
using namespace Chimera::MainMenuLabels;
int main(int argc,char **argv){
    if(argc!=3)return 2;
    std::ifstream in(argv[1]);std::filesystem::path out(argv[2]);std::filesystem::create_directories(out);
    std::string lang,caption;unsigned label,height,blue,peak;int left,top,right,bottom;unsigned count=0;
    while(in>>lang>>label>>height>>blue>>peak>>left>>top>>right>>bottom>>std::quoted(caption)){
        if(label<42 || label>43 || height<1 || height>70 || left<0 || top<0 || right>1024 || bottom>static_cast<int>(height) || right<=left || bottom<=top)return 3;
        Image synthetic{1024,height,std::vector<std::uint32_t>(1024*height)};
        for(int y=top;y<bottom;++y)for(int x=left;x<right;++x)synthetic.argb[y*1024+x]=(peak<<24)|blue;
        const int length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,caption.c_str(),-1,nullptr,0);
        if(length<2)return 4;
        std::wstring text(length,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,caption.c_str(),-1,text.data(),length);
        LabelImageRequest req{0,0,0,synthetic,2048,height*2};Image rendered;
        if(!render_vector_caption(req,lang.c_str(),text.c_str(),false,rendered))return 5;
        std::ofstream f(out/(lang+"-"+std::to_string(label)+".argb"),std::ios::binary);
        f.write(reinterpret_cast<const char *>(rendered.argb.data()),rendered.argb.size()*4);
        if(!f)return 6;
        ++count;
    }
    std::cout<<"MIXED_VECTOR_PASS frames="<<count<<" GDI_objects="<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<<'\n';
    return count==16?0:7;
}
