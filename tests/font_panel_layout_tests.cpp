// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/font_categories/panel_layout.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
using namespace Chimera::FontCategories::PanelLayout;
static unsigned checks=0;
static void require(bool ok,const char *what) {
    ++checks;if(!ok){std::fprintf(stderr,"FAIL %s\n",what);std::exit(1);}
}
int main() {
    for(bool compact:{false,true}) {
        const auto l=fonts(compact);
        require(l.properties==7,"all seven properties in both densities");
        require(l.minimum_height()<=height,"minimum panel fits 480-high game canvas");
        require(l.source_top+17<l.property_top,"font/source diagnostics clear of controls");
        for(double panel_height:{l.minimum_height(),l.minimum_height()+28,height}) {
            for(unsigned row=0;row<l.properties;++row) {
                require(l.property_y(row)>=l.property_top,"row starts in property region");
                require(l.property_y(row)+l.row_height<Footer::status_y(panel_height),"every property visible above footer");
                if(row)require(l.property_y(row-1)+l.row_height<l.property_y(row),"adjacent number hitboxes do not overlap");
                const double center=l.property_y(row)+l.row_height/2;
                require(std::abs(from_screen(to_screen(center))-center)<1e-9,"drawn property center maps back to same hit target");
            }
            require(Footer::status_y(panel_height)+17<Footer::help_y(panel_height),"status and localized help do not overlap");
            require(Footer::help_y(panel_height)+17<Footer::actions_y(panel_height),"localized help and save actions do not overlap");
            require(Footer::actions_y(panel_height)+18<=panel_height-8,"save actions inside panel");
        }
        for(double aspect:{4.0/3,16.0/9,21.0/9}) {
            const auto viewport=from_screen(480*aspect);
            for(double width:{480.0,viewport-44}) {
                require(width+44<=viewport,"minimum width and rail fit each aspect");
                require(l.label_left+l.label_width<l.number_left,"labels clear number hitboxes");
                require(l.number_left+l.number_width<l.slider_left,"numbers clear slider hitboxes");
                require(l.slider_right(width)-l.slider_left>=200,"usable slider travel at minimum width");
                require(l.slider_right(width)<width,"slider stays inside panel");
                require(Footer::left(2,width)+Footer::width(width)<=width-18,"shared footer clears the resize grip");
                for(unsigned column:{0,1})require(Footer::left(column,width)+Footer::width(width)<Footer::left(column+1,width),
                    "footer action hitboxes are separated");
                for(unsigned row=0;row<l.properties;++row) {
                    const double sx=to_screen(l.slider_left+(l.slider_right(width)-l.slider_left)*.5);
                    require(std::abs(from_screen(sx)-(l.slider_left+l.slider_right(width))*.5)<1e-9,"slider midpoint inverse transform");
                }
            }
        }
    }
    require(fonts(true).property_pitch<fonts(false).property_pitch,"compact changes spacing");
    std::printf("PASS font layout: %u checks; 7 controls in both densities; 4:3, 16:9, 21:9; resize/footer/input geometry; no Halo renderer\n",checks);
}
