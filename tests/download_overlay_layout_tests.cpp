// SPDX-License-Identifier: GPL-3.0-only
#include "download_overlay_layout.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string>
using namespace Chimera::DownloadOverlay;
namespace {
unsigned checks = 0;
void require(bool value, const char *why) { ++checks; if(!value) throw std::runtime_error(why); }
int mono(const std::string &text) {
    int width = 0;
    for(std::size_t at = 0; at < text.size(); at += character_bytes(text, at)) width += 8;
    return width;
}
}
int main() { try {
    // Concrete regression: detail used to be y=210-18 plus centre240 =432,
    // the same band as the native join status visible in the saved screenshots.
    require(210 - 18 + 240 >= native_footer_top, "historical provider line occupies native footer");
    for(int height = 1; height <= 96; ++height) {
        const auto l = make_layout(height);
        require(l.rows == 3 && !l.metrics_fallback, "normal size retains all three custom rows");
        for(unsigned i = 0; i < l.rows; ++i) {
            require(l.top[i] >= custom_top, "whole row remains within the viewport");
            require(l.top[i] + l.line_height <= custom_bottom, "row and metric margin stay above native footer");
            if(i) require(l.top[i - 1] + l.line_height + l.gap <= l.top[i], "rows never overlap each other");
        }
        // Engine viewports, not captured JPEG or desktop dimensions.
        for(const auto viewport : {std::pair{1024,768}, std::pair{1280,720}, std::pair{2560,1080}, std::pair{3440,1440}}) {
            const double virtual_width = viewport.first * 480.0 / viewport.second;
            const double left = virtual_width / 2 + l.left;
            require(left >= 20 - 1e-9 && left + l.width <= virtual_width - 20 + 1e-9,
                    "centred block fits four observed/requested aspect viewports");
        }
    }
    require(make_layout(0).metrics_fallback && make_layout(-1).metrics_fallback, "unready metrics have an explicit fallback");
    require(make_layout(140).rows == 2, "large font degrades to two genuine full-height rows");
    require(make_layout(250).rows == 1, "very large font retains one genuine row");
    require(make_layout(500).rows == 0 && make_layout(std::numeric_limits<int>::max()).rows == 0,
            "font too large for viewport does not get silently scaled or clipped into a claimed fit");
    for(int height : {97,140,250,366,500}) {
        const auto l = make_layout(height);
        for(unsigned i=0;i<l.rows;++i) require(l.top[i]>=custom_top && l.top[i]+l.line_height<=custom_bottom,
                                            "degraded layouts still preserve full-height separation");
    }
    const auto p = format_progress("Transferred:", 5242880, 10485760, 1900);
    require(p.amounts == "Transferred: 5.00 / 10.00 MiB", "transfer counters stay together in one measured row");
    require(p.rate == "50.00 %    1.9 MB/s", "percent and speed have a separate row");
    const auto es = format_progress("Transferido:", 0, 0, 999);
    require(es.amounts == "Transferido: 0.00 / 0.00 MiB" && es.rate == "-- %    999 kB/s", "unknown total and translated label remain valid");
    require(format_progress("Transferred:", 1, 2, 1000).rate == "50.00 %    1000 kB/s", "existing speed unit boundary retained");
    require(format_progress("", 0, 1, 1001).rate == "0.00 %    1.0 MB/s", "decimal speed transition retained");
    require(format_progress({},0,0,0).amounts==" 0.00 / 0.00 MiB", "empty label view is valid without a null printf argument");
    auto fit = fit_line("HaloNet ZIP: Downloading",600,mono);
    require(fit.fits && !fit.truncated && fit.text=="HaloNet ZIP: Downloading", "normal diagnostic retained fully");
    fit = fit_line(std::string(100,'A'),100,mono);
    require(fit.fits && fit.truncated && mono(fit.text)<=100 && fit.text.ends_with("..."), "large diagnostic ellipsis is measured before drawing");
    require(fit.measurements<=12,"measurements have a strict per-new-string budget");
    fit = fit_line("provider\r\nmessage|nsecond\tline",600,mono);
    require(fit.fits && fit.text=="provider  message/nsecond line", "provider cannot inject extra rows or Halo control codes");
    fit = fit_line("verylong",8,mono);
    require(!fit.fits && fit.text.empty(), "ellipsis that cannot fit is an explicit failure");
    fit = fit_line("test",600,[](const std::string&){return -1;});
    require(!fit.fits && fit.text.empty(), "failed measurement is not zero width success");
    fit = fit_line("test",0,mono);
    require(!fit.fits && fit.measurements==0,"invalid available width is rejected");
    fit = fit_line("日本語éà日本語éà日本語éà",100,mono);
    require(fit.fits && fit.truncated && mono(fit.text)<=100 && fit.measurements<=12,
            "measured Unicode prefix remains bounded");
    for(std::size_t at=0;at<fit.text.size();) {
        const auto c=static_cast<unsigned char>(fit.text[at]);
        require((c&0xc0)!=0x80,"truncation never starts a UTF8 continuation as a character");
        at+=character_bytes(fit.text,at);
    }
    fit = fit_line(std::string(4000,'Z'),80,mono);
    require(fit.fits && fit.truncated && mono(fit.text)<=80 && fit.measurements<=12,
            "overlong diagnostics remain bounded without touching the full engine string");
    std::puts(("download overlay layout: "+std::to_string(checks)+" checks passed").c_str());
    return 0;
} catch(const std::exception &e) { std::fprintf(stderr,"download overlay layout failure: %s\n",e.what());return 1; } }
