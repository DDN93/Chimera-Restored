// SPDX-License-Identifier: GPL-3.0-only
// Independent floating-point reference used ONLY by standalone tests. Production
// uses packed integer channels; this keeps their possible lane/rounding errors
// independent of the expected result.
#pragma once
#include "../image.hpp"
#include <algorithm>
#include <cmath>
namespace NativeBitmapTest {
inline std::uint32_t bilinear_pixel(const Chimera::MainMenuLabels::Image &source,
                                    unsigned x, unsigned y) {
    const double px=(x+0.5)/2.0-0.5,py=(y+0.5)/2.0-0.5;
    const int left=static_cast<int>(std::floor(px)),top=static_cast<int>(std::floor(py));
    const double dx=px-left,dy=py-top;
    auto at=[&](int sx,int sy){
        sx=std::clamp(sx,0,static_cast<int>(source.width)-1);
        sy=std::clamp(sy,0,static_cast<int>(source.height)-1);
        return source.argb[static_cast<unsigned>(sy)*source.width+static_cast<unsigned>(sx)];
    };
    const auto a=at(left,top),b=at(left+1,top),c=at(left,top+1),d=at(left+1,top+1);
    std::uint32_t result=0;
    for(unsigned shift=0;shift<32;shift+=8){
        const double value=((a>>shift)&255)*(1-dx)*(1-dy)+((b>>shift)&255)*dx*(1-dy)+
                           ((c>>shift)&255)*(1-dx)*dy+((d>>shift)&255)*dx*dy;
        result|=static_cast<std::uint32_t>(std::lround(value))<<shift;
    }
    return result;
}
}
