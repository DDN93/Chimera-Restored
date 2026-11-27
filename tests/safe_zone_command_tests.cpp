// SPDX-License-Identifier: GPL-3.0-only
// Compile the actual console command with a fake HUD and console sink.
#include "../source/chimera/src/chimera/command/client/visual/safe_zone.cpp"
#include <iostream>
#include <cmath>
namespace Chimera {
    static std::uint32_t current_x=8,current_y=8;
    static std::string output;
    void set_safe_zone_margins(std::uint32_t x,std::uint32_t y) noexcept {current_x=x;current_y=y;}
    void get_safe_zone_margins(std::uint32_t &x,std::uint32_t &y) noexcept {x=current_x;y=current_y;}
    void console_output_raw(const ConsoleColor &,const char *text) noexcept {output=text;}
    long fast_ftol(float value) noexcept {return static_cast<long>(std::lround(value));}
}
int main() {
    using namespace Chimera;
    unsigned checks=0;
    auto require=[&](bool ok){++checks;if(!ok){std::cerr<<"FAIL safe zone command check "<<checks<<'\n';std::exit(1);}};
    safe_zone_command(0,nullptr);require(output=="off");
    const char *on[]={"true"};safe_zone_command(1,on);require(current_x==48 && current_y==36);require(output=="48, 36");
    set_safe_zone_margins(41,29);safe_zone_command(0,nullptr);require(output=="41, 29");
    const char *custom[]={"32","24"};safe_zone_command(2,custom);require(current_x==32 && current_y==24);require(output=="32, 24");
    const char *bounds[]={"100","-50"};safe_zone_command(2,bounds);require(current_x==48 && current_y==8);require(output=="48, 8");
    const char *off[]={"false"};safe_zone_command(1,off);require(current_x==8 && current_y==8);require(output=="off");
    set_safe_zone_margins(32,24);safe_zone_command(0,nullptr);require(output=="32, 24");
    set_safe_zone_margins(8,8);safe_zone_command(0,nullptr);require(output=="off");
    std::cout<<"PASS "<<checks<<" actual safe-zone command checks; mocked HUD/console, no Halo renderer\n";
}
