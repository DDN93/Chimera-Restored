// SPDX-License-Identifier: GPL-3.0-only
// Standalone synthetic tests: no Halo data, fonts, D3D device or game required.
#include "../image.hpp"
#include "bilinear_reference.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <vector>
#include <limits>
using namespace Chimera::MainMenuLabels;
namespace {
    unsigned checks = 0;
    void require(bool ok, const char *what) { ++checks; if(!ok) { std::cerr << "FAIL: " << what << '\n'; std::exit(1); } }
    void alpha_indices(unsigned char *block) {
        std::uint64_t bits = 0;
        for(unsigned i=0;i<16;i++) bits |= static_cast<std::uint64_t>(i%8) << (i*3);
        for(unsigned i=0;i<6;i++) block[2+i] = static_cast<unsigned char>(bits>>(i*8));
    }
    void unchanged(const Image &image) { require(image.width==1 && image.height==1 && image.argb==std::vector<std::uint32_t>{0x12345678},"failure preserves output"); }
}
int main() {
    std::array<unsigned char,16> block {};
    block[0]=240;block[1]=16;block[8]=0;block[9]=0xF8; // opaque red RGB565
    alpha_indices(block.data());
    Image image;
    require(decode_dxt5(block.data(),block.size(),16,4,4,image),"DXT5 eight-alpha palette");
    const std::array<unsigned,8> first {240,16,208,176,144,112,80,48};
    for(unsigned i=0;i<16;i++) {require(image.argb[i]>>24==first[i%8],"eight-alpha interpolation");require((image.argb[i]&0xFFFFFF)==0xFF0000,"BC3 colour");}
    block[0]=10;block[1]=210;
    require(decode_dxt5(block.data(),block.size(),16,4,4,image),"DXT5 six-alpha palette");
    const std::array<unsigned,8> second {10,210,50,90,130,170,0,255};
    for(unsigned i=0;i<16;i++)require(image.argb[i]>>24==second[i%8],"six-alpha interpolation including 0/255");
    require(decode_texture(0x34545844,block.data(),16,16,4,4,image),"DXT4 stored-channel alias");
    Image alias=image;
    require(decode_texture(0x35545844,block.data(),16,16,4,4,image)&&image.argb==alias.argb,"DXT4/DXT5 identity");
    require(decode_dxt5(block.data(),16,16,3,2,image)&&image.argb.size()==6,"partial BC3 edge block");
    std::array<unsigned char,48> padded {};
    std::copy(block.begin(),block.end(),padded.begin());std::copy(block.begin(),block.end(),padded.begin()+32);
    require(decode_dxt5(padded.data(),48,32,4,8,image),"strided BC3 rows with padding");
    for(unsigned i=0;i<16;i++)require(image.argb[i]==image.argb[i+16],"padding not read as pixels");
    const auto previous=image.argb;
    Image sentinel {1,1,{0x12345678}};
    require(!decode_dxt5(padded.data(),47,32,4,8,sentinel),"truncated last block rejected");unchanged(sentinel);
    require(!decode_dxt5(block.data(),16,15,4,4,sentinel),"short pitch rejected");unchanged(sentinel);
    require(!decode_dxt5(block.data(),16,16,0,4,sentinel),"zero width rejected");unchanged(sentinel);
    require(!decode_dxt5(block.data(),16,16,2049,4,sentinel),"dimension bound");unchanged(sentinel);
    require(!decode_dxt5(block.data(),16,16,2048,2048,sentinel),"pixel-count bound");unchanged(sentinel);
    require(!decode_dxt5(nullptr,16,16,4,4,sentinel),"null source rejected");unchanged(sentinel);
    require(!decode_texture(0,block.data(),16,16,4,4,sentinel),"unknown format rejected");unchanged(sentinel);
    require(!decode_dxt5(block.data(),16,std::numeric_limits<std::size_t>::max(),4,8,sentinel),"overflowing stride rejected");unchanged(sentinel);
    std::array<unsigned char,8> dxt1 {0,0,255,255,255,255,255,255};
    require(decode_texture(0x31545844,dxt1.data(),8,8,4,4,image),"DXT1 transparent selector");
    for(auto p:image.argb)require(p==0,"DXT1 three-colour alpha");
    dxt1={0,0xF8,0,0,0,0,0,0};
    require(decode_texture(0x31545844,dxt1.data(),8,8,4,4,image)&&image.argb[0]==0xFFFF0000,"DXT1 four-colour red");
    std::array<unsigned char,16> dxt3 {};dxt3.fill(255);dxt3[8]=0;dxt3[9]=0;dxt3[10]=255;dxt3[11]=255;
    // c0<c1 still uses four colours, unlike DXT1. Selector3 = 2/3white.
    require(decode_dxt3(dxt3.data(),16,16,4,4,image)&&image.argb[0]==0xFFAAAAAA,"DXT3 always four colours");
    require(decode_explicit_alpha(0x32545844,dxt3.data(),16,16,4,4,image),"legacy DXT2 alias");
    require(!decode_explicit_alpha(0x35545844,dxt3.data(),16,16,4,4,sentinel),"legacy decoder rejects DXT5");unchanged(sentinel);
    const std::array<unsigned char,12> rgba {0x33,0x22,0x11,0x44,0xEE,0xEE,0xEE,0xEE,0x66,0x55,0x44,0x77};
    require(decode_texture(21,rgba.data(),12,8,1,2,image)&&image.argb==std::vector<std::uint32_t>({0x44112233,0x77445566}),"ARGB strided exact pixels");
    require(decode_texture(22,rgba.data(),12,8,1,2,image)&&image.argb==std::vector<std::uint32_t>({0xFF112233,0xFF445566}),"XRGB forces opaque");
    require(!decode_texture(21,rgba.data(),11,8,1,2,sentinel),"ARGB last pixel truncation");unchanged(sentinel);
    const unsigned char rgb565[]={0,0xF8};
    require(decode_texture(23,rgb565,2,2,1,1,image)&&image.argb[0]==0xFFFF0000,"RGB565 red");
    const unsigned char argb1555[]={0,0xFC};
    require(decode_texture(25,argb1555,2,2,1,1,image)&&image.argb[0]==0xFFFF0000,"ARGB1555 red opaque");
    const unsigned char argb4444[]={0x34,0x12};
    require(decode_texture(26,argb4444,2,2,1,1,image)&&image.argb[0]==0x11223344,"ARGB4444 nibbles");
    const unsigned char alpha[]={128};
    require(decode_texture(28,alpha,1,1,1,1,image)&&image.argb[0]==0x80FFFFFF,"A8 white-alpha");
    require(decode_texture(50,alpha,1,1,1,1,image)&&image.argb[0]==0xFF808080,"L8 luminance");
    const unsigned char la[]={45,90};
    require(decode_texture(51,la,2,2,1,1,image)&&image.argb[0]==0x5A2D2D2D,"A8L8 luminance-alpha");
    std::vector<unsigned char> large(1024/4*16,0);large[0]=255;large[1]=255;
    require(decode_dxt5(large.data(),large.size(),large.size(),1024,4,image)&&image.width==1024,"1024-wide native header");
    Image source {2,2,{0x00112233,0xFFCCBBAA,0x01020304,0x8090A0B0}},scaled;
    require(resample_bilinear_2x(source,scaled)&&scaled.width==4&&scaled.height==4,"2x texel-center bilinear shape");
    for(unsigned y=0;y<4;y++)for(unsigned x=0;x<4;x++)require(scaled.argb[y*4+x]==NativeBitmapTest::bilinear_pixel(source,x,y),"packed bilinear matches independent float reference");
    require(scaled.argb[0]==source.argb[0]&&scaled.argb[15]==source.argb[3],"bilinear edge clamp");
    source={3,3,{0xFF001122,0x8000FF00,0x11111111,0x12345678,0xFEDCBA98,0xAA55AA55,0x00FFFFFF,0xFFEEDDCC,0x01020304}};
    require(resample_bilinear_2x(source,scaled)&&scaled.width==6&&scaled.height==6,"bilinear interior has four distinct neighbors");
    for(unsigned y=0;y<6;y++)for(unsigned x=0;x<6;x++)require(scaled.argb[y*6+x]==NativeBitmapTest::bilinear_pixel(source,x,y),"quad bilinear all interior/edge channels");
    source={1,1,{0x12345678}};require(resample_bilinear_2x(source,scaled)&&scaled.argb==std::vector<std::uint32_t>(4,0x12345678),"single texel stays constant");
    source={2,2,{0}};require(!resample_bilinear_2x(source,sentinel),"invalid source storage rejected");unchanged(sentinel);
    source={0,2,{}};require(!resample_bilinear_2x(source,sentinel),"bilinear zero dimension rejected");unchanged(sentinel);
    source={1,1,{0xDEADBEEF}};require(resample_bilinear_2x(source,source)&&source.argb==std::vector<std::uint32_t>(4,0xDEADBEEF),"source/output alias safe");
    std::cout<<checks<<" checks passed\n";
}
