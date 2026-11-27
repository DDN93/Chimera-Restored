#include "image.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <random>
#include <string>

using namespace Chimera::MainMenuLabels;
static unsigned checks = 0;
static void check(bool value, const char *message) {
    ++checks;
    if(!value) { std::cerr << "FAIL " << message << '\n'; std::exit(1); }
}
static bool equal(const Image &a, const Image &b) {
    return a.width == b.width && a.height == b.height && a.argb == b.argb;
}
static void tests() {
    Image output{1, 1, {0x12345678}};
    const Image marker = output;
    std::array<unsigned char, 64> dxt{};
    check(!decode_dxt3(nullptr, 16, 16, 4, 4, output) && equal(output,marker), "null input fails transactionally");
    check(!decode_dxt3(dxt.data(), 15, 16, 4, 4, output), "short compressed block");
    check(!decode_dxt3(dxt.data(), 16, 15, 4, 4, output), "short block pitch");
    check(!decode_dxt3(dxt.data(), 16, 16, 0, 4, output), "zero width");
    check(!decode_dxt3(dxt.data(), 16, 16, 4, 0, output), "zero height");
    check(!decode_dxt3(dxt.data(), 16, 16, 513, 4, output), "oversized width");
    check(!decode_dxt3(dxt.data(), 16, 16, 4, 513, output), "oversized height");
    check(!decode_dxt3(dxt.data(), 32, std::numeric_limits<std::size_t>::max(), 4, 8, output), "pitch overflow");
    std::fill(dxt.begin(), dxt.begin()+8, 255);
    dxt[8]=0; dxt[9]=0xF8; // red
    dxt[10]=0xE0; dxt[11]=7; // green
    std::fill(dxt.begin()+12,dxt.begin()+16,0xE4); // 0,1,2,3
    check(decode_dxt3(dxt.data(),16,16,4,4,output), "known four-colour block");
    check(output.argb[0]==0xFFFF0000 && output.argb[1]==0xFF00FF00 && output.argb[2]==0xFFAA5500 && output.argb[3]==0xFF55AA00, "four-colour values");
    dxt[8]=0x1F; dxt[9]=0; dxt[10]=0; dxt[11]=0xF8; // blue < red
    check(decode_dxt3(dxt.data(),16,16,4,4,output) && output.argb[3]==0xFFAA0055, "DXT3 c0<=c1 remains opaque four-colour");
    dxt[0]=0x10; dxt[1]=0x32;
    check(decode_dxt3(dxt.data(),16,16,4,4,output), "explicit nibble alpha");
    check((output.argb[0]>>24)==0 && (output.argb[1]>>24)==17 && (output.argb[2]>>24)==34 && (output.argb[3]>>24)==51, "alpha nibble order");
    check(decode_dxt3(dxt.data(),16,16,3,2,output) && output.argb.size()==6, "partial block dimensions");
    std::copy(dxt.begin(),dxt.begin()+16,dxt.begin()+32);
    check(decode_dxt3(dxt.data(),48,32,4,8,output), "padded compressed pitch");
    check(output.argb[0]==output.argb[16], "padded pitch row address");
    check(!decode_dxt3(dxt.data(),47,32,4,8,output), "padded pitch insufficient bytes");
    Image dxt2,dxt3;
    check(decode_explicit_alpha(0x32545844,dxt.data(),16,16,4,4,dxt2),"native DXT2 explicit alpha alias");
    check(decode_explicit_alpha(0x33545844,dxt.data(),16,16,4,4,dxt3),"DXT3 explicit alpha alias");
    check(equal(dxt2,dxt3),"DXT2 and DXT3 preserve identical stored RGB and alpha");
    for(auto format:{0U,0x31545844U,0x34545844U,0x35545844U}) {
        Image untouched=marker;
        check(!decode_explicit_alpha(format,dxt.data(),16,16,4,4,untouched) && equal(untouched,marker),"unsupported compressed format leaves output unchanged");
    }
    for(auto format:{0x32545844U,0x33545844U}) {
        check(!decode_explicit_alpha(format,dxt.data(),16,15,4,4,output),"DXT2/3 invalid pitch rejected");
        check(!decode_explicit_alpha(format,dxt.data(),15,16,4,4,output),"DXT2/3 truncated block rejected");
    }
    std::cout<<"DECODER_SELFTEST_PASS checks="<<checks<<'\n';
}

int main() { tests(); }
