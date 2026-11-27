// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
namespace Chimera::FontCategories {
    // Prefer desktop motion; after a stationary desktop interval accept Halo UI motion.
    // Keep both histories current to avoid a jump when either source resumes.
    struct PanelPointer {
        bool ready=false,native_ready=false;
        unsigned desktop_motion_time=0;
        double x=0,y=0,wx=0,wy=0,nx=0,ny=0;
        void reset() noexcept {*this={};}
        void update(double desktop_x,double desktop_y,bool native,double native_x,double native_y,double width,double height,unsigned now) noexcept {
            if(!ready){x=desktop_x;y=desktop_y;ready=true;desktop_motion_time=now;}
            else {
                const double dx=desktop_x-wx,dy=desktop_y-wy;
                if(dx!=0 || dy!=0){x+=dx;y+=dy;desktop_motion_time=now;}
                else {
                    if(native && native_ready && now-desktop_motion_time>=150){x+=native_x-nx;y+=native_y-ny;}
                }
            }
            wx=desktop_x;wy=desktop_y;native_ready=native;nx=native_x;ny=native_y;
            x=std::clamp(x,0.0,width);y=std::clamp(y,0.0,height);
        }
    };
    struct PanelWheel {
        static constexpr int delta_per_notch=120;
        int pending=0;
        void add_delta(int delta) noexcept {
            constexpr int limit=12*delta_per_notch;
            pending=std::clamp(pending+std::clamp(delta,-2*limit,2*limit),-limit,limit);
        }
        void capture(int &relative_z) noexcept {
            add_delta(relative_z);
            relative_z=0;
        }
        int take_rows() noexcept {
            const int notches=pending/delta_per_notch;
            pending%=delta_per_notch;
            return -3*notches;
        }
    };
    // A stale lease alone must never keep gameplay blocked after closing.
    inline bool panel_blocks_gameplay(bool owned,bool open,unsigned drain,bool camera,bool focus) noexcept {
        return owned && focus && (open || drain>0 || camera);
    }
    inline void consume_panel_drain(unsigned &drain) noexcept {if(drain)--drain;}
}
