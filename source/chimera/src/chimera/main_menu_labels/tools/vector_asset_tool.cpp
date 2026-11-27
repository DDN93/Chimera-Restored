// SPDX-License-Identifier: GPL-3.0-only
// Build-time tool. The production renderer is included to avoid a second,
// subtly different implementation of reference extraction or lettering.
// --export reads the operator's LOCAL game fixtures only to obtain scalar
// geometry/colour/hash metadata. --regenerate requires only that metadata
// and the four licensed font files. Neither mode writes original pixels.
#include "vector.cpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <filesystem>
#include <sstream>

namespace Chimera {
    void add_game_exit_event(EventFunction,EventPriority) {}
    void add_map_load_event(EventFunction,EventPriority) {}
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
namespace fs=std::filesystem;
struct Metadata {
    std::string language;
    unsigned label=0,frame=0,width=256,height=64,target_width=1024,target_height=256;
    bool selected=false;
    std::uint64_t fingerprint=0;
    Reference reference;
};
std::uint64_t fingerprint(const Image &image) {
    std::uint64_t h=UINT64_C(14695981039346656037);
    for(auto p:image.argb){h^=p;h*=UINT64_C(1099511628211);}return h;
}
std::string name(const Metadata &m) {
    const auto *path=title_paths[m.label];
    const auto *last=std::strrchr(path,'\\');
    return m.language+"-"+(last?last+1:path)+"-"+std::to_string(m.frame);
}
Image synthetic(const Metadata &m) {
    Image image{m.width,m.height,std::vector<std::uint32_t>(static_cast<std::size_t>(m.width)*m.height)};
    const auto &c=m.reference.core;const auto &f=m.reference.full;
    const auto colour=m.selected?0xFFFFFFFFU:(m.reference.peak_alpha<<24)|m.reference.blue;
    for(int y=c.top;y<c.bottom;y++)for(int x=c.left;x<c.right;x++)image.argb[static_cast<std::size_t>(y)*m.width+x]=colour;
    for(const int y:{f.top,f.bottom-1})for(const int x:{f.left,f.right-1})image.argb[static_cast<std::size_t>(y)*m.width+x]=0x01000000U|m.reference.blue;
    if(m.selected) {
        bool blue=false;
        for(int y=f.top;y<f.bottom && !blue;y++)for(int x=f.left;x<f.right;x++) {
            if(x<c.left || x>=c.right || y<c.top || y>=c.bottom) {
                image.argb[static_cast<std::size_t>(y)*m.width+x]=0x80000000U|m.reference.blue;blue=true;break;
            }
        }
        if(!blue)image.argb[static_cast<std::size_t>(c.top+1)*m.width+c.left+1]=0x80000000U|m.reference.blue;
    }
    return image;
}
bool same(const Reference &a,const Reference &b) {
    return a.core.left==b.core.left && a.core.top==b.core.top && a.core.right==b.core.right && a.core.bottom==b.core.bottom &&
           a.full.left==b.full.left && a.full.top==b.full.top && a.full.right==b.full.right && a.full.bottom==b.full.bottom &&
           a.blue==b.blue && a.peak_alpha==b.peak_alpha;
}
bool write_image(const Metadata &m,const Image &image,const fs::path &out) {
    std::ofstream f(out/(name(m)+"-gdi.argb"),std::ios::binary);
    f.write(reinterpret_cast<const char *>(image.argb.data()),image.argb.size()*4);return bool(f);
}
int main(int argc,char **argv) {
    if(argc!=4)return 2;
    const std::string mode=argv[1];const fs::path input=argv[2],out=argv[3];fs::create_directories(out);
    std::ifstream stream(input);if(!stream)return 3;
    const bool exporting=mode=="--export" || mode=="--export-pure";
    if(!exporting && mode!="--regenerate")return 8;
    std::ofstream metadata;if(exporting)metadata.open(out/"references.tsv");
    unsigned count=0;std::string line;
    while(std::getline(stream,line)) {
        if(line.empty() || line[0]=='#')continue;
        std::istringstream row(line);Metadata m;Image original;
        if(mode=="--export") {
            unsigned pitch;std::string path,ignored;
            if(!(row>>m.width>>m.height>>pitch>>std::quoted(path)>>std::quoted(ignored)))return 4;
            std::ifstream f(path,std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
            if(!decode_explicit_alpha(0x32545844,bytes.data(),bytes.size(),pitch,m.width,m.height,original))return 4;
            const auto file=fs::path(path).filename().string();m.language=file.substr(0,2);m.label=42;
            for(unsigned i=0;i<6;i++)if(file.find(std::strrchr(title_paths[i],'\\')+1)!=std::string::npos)m.label=i;
            m.frame=static_cast<unsigned>(file[file.find_last_of('-')+1]-'0');
        }
        else if(mode=="--export-pure") {
            // Local-only manifest from the canonical native-format decoder.
            // These raw reference pixels are never copied into source outputs.
            unsigned format,pitch;std::string encoded,path,tag;
            if(!(row>>m.language>>m.label>>m.frame>>m.width>>m.height>>format>>pitch>>encoded>>path>>tag))return 4;
            if(m.label>=42)continue;
            if(tag!=title_paths[m.label])return 5;
            std::ifstream f(path,std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
            if(bytes.size()!=static_cast<std::size_t>(m.width)*m.height*4)return 4;
            original={m.width,m.height,std::vector<std::uint32_t>(static_cast<std::size_t>(m.width)*m.height)};
            std::memcpy(original.argb.data(),bytes.data(),bytes.size());
        }
        else {
            auto &c=m.reference.core;auto &f=m.reference.full;
            if(!(row>>m.language>>m.label>>m.frame>>std::hex>>m.fingerprint>>std::dec>>m.reference.peak_alpha>>m.reference.blue
                >>c.left>>c.top>>c.right>>c.bottom>>f.left>>f.top>>f.right>>f.bottom))return 7;
            if(row>>m.width>>m.height>>m.target_width>>m.target_height>>m.selected){}
            else {m.width=256;m.height=64;m.target_width=1024;m.target_height=256;}
        }
        if(m.label>=42 || m.frame>=title_frame_counts[m.label] || language_index(m.language.c_str())<0)return 5;
        m.selected=title_selected_states[m.label] && m.frame!=0;
        if(exporting) {
            m.target_width=m.width*4;m.target_height=m.height*4;
            LabelImageRequest req{m.label,m.frame,0,original,m.target_width,m.target_height};
            if(!get_reference(req,m.reference,language_index(m.language.c_str()),m.selected?1:0)) {
                std::cerr<<"Reference extraction failed "<<name(m)<<'\n';return 6;
            }
            m.fingerprint=fingerprint(original);
        }
        const auto &c=m.reference.core;const auto &f=m.reference.full;
        if(!c.valid() || !f.valid() || f.left<0 || f.top<0 || f.right>static_cast<int>(m.width) || f.bottom>static_cast<int>(m.height))return 7;
        Image reference=synthetic(m),rendered;
        LabelImageRequest req{m.label,m.frame,0,reference,m.target_width,m.target_height};Reference check;
        if(!get_reference(req,check,language_index(m.language.c_str()),m.selected?1:0) || !same(m.reference,check)) {
            std::cerr<<"Synthetic geometry mismatch "<<name(m)<<'\n';return 9;
        }
        if(!render_vector_label(req,m.language.c_str(),rendered)) {
            std::cerr<<"Vector generation failed "<<name(m)<<'\n';return 10;
        }
        if(exporting) {
            Image direct;LabelImageRequest direct_req{m.label,m.frame,0,original,m.target_width,m.target_height};
            if(!render_vector_label(direct_req,m.language.c_str(),direct) || direct.argb!=rendered.argb) {
                std::cerr<<"Synthetic reference mismatch "<<name(m)<<'\n';return 11;
            }
            metadata<<m.language<<' '<<m.label<<' '<<m.frame<<' '<<std::hex<<m.fingerprint<<std::dec<<' '
                <<m.reference.peak_alpha<<' '<<m.reference.blue<<' '<<c.left<<' '<<c.top<<' '<<c.right<<' '<<c.bottom<<' '
                <<f.left<<' '<<f.top<<' '<<f.right<<' '<<f.bottom;
            if(mode=="--export-pure")metadata<<' '<<m.width<<' '<<m.height<<' '<<m.target_width<<' '<<m.target_height<<' '<<m.selected;
            metadata<<'\n';
        }
        if(!write_image(m,rendered,out))return 12;
        ++count;
    }
    std::cout<<"VECTOR_ASSET_PASS frames="<<count<<" mode="<<mode<<" GDI_objects="<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<<'\n';
    return count==96 || count==424?0:13;
}
