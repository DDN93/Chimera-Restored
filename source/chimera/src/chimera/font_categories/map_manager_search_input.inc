// SPDX-License-Identifier: GPL-3.0-only
// Included after the existing Unicode font search input implementation.
    void manager_search_input() {
        const bool installed=manager_view==ManagerUI::View::Installed;
        auto &buffer=installed?manager_installed_search_buffer:manager_search_buffer;
        if(pressed(VK_ESCAPE)||pressed(VK_RETURN)){manager_search_active=false;return;}
        if(r.keys[VK_CONTROL] && pressed('A')){manager_search_select_all=true;return;}
        const auto previous=buffer;
        if(pressed(VK_BACK,true)) {
            if(manager_search_select_all)buffer.clear();
            else if(!buffer.empty()) {
                const auto last=buffer.back();buffer.pop_back();
                if(last>=0xdc00&&last<=0xdfff&&!buffer.empty()&&buffer.back()>=0xd800&&buffer.back()<=0xdbff)buffer.pop_back();
            }
            manager_search_select_all=false;
        }
        if(!r.keys[VK_CONTROL]&&!r.keys[VK_MENU]) {
            BYTE state[256]{};for(unsigned key=0;key<256;++key)if(r.keys[key])state[key]=0x80;
            state[VK_CAPITAL]|=static_cast<BYTE>(GetKeyState(VK_CAPITAL)&1);const auto keyboard=GetKeyboardLayout(0);
            for(int key=VK_SPACE;key<=VK_OEM_102;++key) {
                if(key==VK_DELETE||key==VK_PRIOR||key==VK_NEXT||(key>=VK_F1&&key<=VK_F24)||(key>=VK_LWIN&&key<=VK_APPS)||(key>=VK_LEFT&&key<=VK_DOWN))continue;
                if(!pressed(key,true))continue;
                wchar_t text[8]{};const int count=ToUnicodeEx(key,MapVirtualKeyExW(key,MAPVK_VK_TO_VSC,keyboard),state,text,8,4,keyboard);
                if(count<=0||count>8)continue;
                bool allowed=true;
                for(int i=0;i<count;++i)if(text[i]<32)allowed=false;
                if(!allowed)continue;
                if(manager_search_select_all)buffer.clear();
                manager_search_select_all=false;
                if(buffer.size()+static_cast<std::size_t>(count)<=96)buffer.append(text,count);
            }
        }
        if(previous!=buffer) {
            if(installed)manager_selected_removals.clear();
            (installed?manager_installed_query:manager_query)=narrow(buffer);
            (installed?manager_installed_page:manager_catalog_page)=0;
            manager_sync(true);r.controls.clear();
        }
    }
