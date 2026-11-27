// SPDX-License-Identifier: GPL-3.0-only
#include "font_categories.hpp"
#include "font_policy.hpp"
#include "editor.hpp"
#include "../chimera.hpp"
#include "../event/frame.hpp"
#include "../event/map_load.hpp"
#include "../halo_data/resolution.hpp"
#include "../output/draw_text.hpp"
#include "../fix/widescreen_fix.hpp"
#include "../text_calibration/core.hpp"
#include "../text_calibration/widget_bridge.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace Chimera::FontCategories {
namespace {
    struct Runtime {
        bool initialized=false;
        bool ini_loaded=false,setup_cancelled=false,setup_available=false,setup_attempted=false;
        Config first_setup{};
        Config saved{},preview{};
        EffectiveConfig effective{};
        std::filesystem::path path,log;
        std::string raw,language,aspect;
        unsigned width=0,height=0;
        bool forced_widescreen=false;
        bool policy_allowed=false,policy_trusted=false,policy_requested=false;
        WidescreenFixSetting previous_widescreen=WIDESCREEN_OFF;
    } r;
    void log(const std::string &message) noexcept {
        try {std::ofstream f(r.log,std::ios::app);f<<GetTickCount64()<<" "<<message<<"\n";}catch(...){}
    }
    bool read_ini(std::string &raw,std::string &error) {
        std::error_code ec;
        if(!std::filesystem::is_regular_file(r.path,ec) || std::filesystem::is_symlink(r.path,ec) ||
           std::filesystem::file_size(r.path,ec)>1024*1024 || ec) {
            error="chimera.ini missing, redirected or over 1 MiB";return false;
        }
        auto attributes=GetFileAttributesW(r.path.c_str());
        if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_REPARSE_POINT)) {
            error="Redirected chimera.ini refused";return false;
        }
        std::ifstream f(r.path,std::ios::binary);
        if(!f){error="Could not open chimera.ini";return false;}
        raw.assign(std::istreambuf_iterator<char>(f),{});
        if(f.bad()){error="Could not read chimera.ini";return false;}
        return true;
    }
    bool resolve(std::string &error) {
        EffectiveConfig next;
        next.enabled=r.preview.enabled;
        next.actual_faces=r.effective.actual_faces;
        next.language=TextCalibration::loaded_ui_language();
        const auto &resolution=get_resolution();
        next.aspect=TextCalibration::aspect_bucket(resolution.width,resolution.height);
        const bool trusted=custom_font_context_trusted();
        const bool allowed=custom_font_override_allowed();
        const bool requested=custom_font_override_requested();
        r.setup_available=trusted && !r.setup_cancelled && !r.setup_attempted &&
            first_run_config(r.preview,next.language,next.aspect,r.first_setup);
        if(!trusted) {
            // A custom UI can reuse stock font paths and English captions while
            // having completely different geometry. Never materialize r220
            // presets or perform the first-launch INI write in that context.
            next.fonts=r.preview.manual;next.preset_name="Custom context / Manual values";
            next.status=requested?"Custom map: explicit manual font preview":"Custom map: original fonts protected";
        } else if(r.setup_available) {
            next.enabled=r.first_setup.enabled;
            next.fonts=r.first_setup.manual;next.preset_name="First launch / "+next.language;
            next.status="Preparing language defaults; waiting for font resources";
        } else if(r.preview.mode==Mode::Automatic) {
            auto preset=resolve_preset(next.language,next.aspect,r.preview);
            next.fonts=preset.config.manual;next.preset_name=preset.source;
            next.preset_verified=preset.visually_verified;
            next.status=preset.status;
        } else {
            next.fonts=r.preview.manual;next.preset_name="chimera.ini / Manual";
            next.status="Manual: anteprima categorie, nessun offset per componente";
        }
        if(!queue_category_fonts(next.fonts,next.enabled,error))return false;
        if(allowed && next.enabled && !widescreen_fix_enabled() && resolution.width*3!=resolution.height*4) {
            r.previous_widescreen=get_widescreen_fix();r.forced_widescreen=true;
            set_widescreen_fix(WIDESCREEN_ON);
        } else if((!allowed || !next.enabled) && r.forced_widescreen) {
            if(get_widescreen_fix()==WIDESCREEN_ON)set_widescreen_fix(r.previous_widescreen);
            r.forced_widescreen=false;
        }
        std::string renderer_status;
        if(!category_font_request_applied(renderer_status))next.status=renderer_status;
        r.language=next.language;r.aspect=next.aspect;
        r.width=resolution.width;r.height=resolution.height;
        r.policy_allowed=allowed;r.policy_trusted=trusted;r.policy_requested=requested;
        r.effective=std::move(next);
        return true;
    }
    void frame() noexcept {
        if(!r.initialized)return;
        try {
            refresh_custom_font_policy();
            TextCalibration::widget_bridge_frame();
            const auto &res=get_resolution();
            auto language=TextCalibration::loaded_ui_language();
            if(language!=r.language || res.width!=r.width || res.height!=r.height ||
               r.policy_allowed!=custom_font_override_allowed() || r.policy_trusted!=custom_font_context_trusted() ||
               r.policy_requested!=custom_font_override_requested()) {
                std::string error;
                if(!resolve(error)){r.effective.status=error;log(error);}
                else log("CONTEXT language="+language+" aspect="+r.effective.aspect+" viewport="+
                    std::to_string(res.width)+"x"+std::to_string(res.height)+" source="+r.effective.preset_name);
            }
            refresh_category_fonts_at_frame();
            if(r.ini_loaded && r.setup_available && !r.setup_attempted && !r.setup_cancelled &&
               !category_editor_owns_input()) {
                std::string error;
                if(category_font_request_applied(error)) {
                    // Exactly one disk attempt this process, after the real UI
                    // language and renderer resources are available. Never per-frame writes.
                    r.setup_attempted=true;
                    const auto config=r.first_setup;
                    if(save_config(config,error)) {
                        category_editor_sync_saved();
                        log("FONT_FIRST_RUN_SAVED language="+r.language+" mode=manual");
                    } else {
                        cancel_preview();
                        r.effective.status="Automatic font setup not saved: "+error;
                        log("FONT_FIRST_RUN_FAILED "+error);
                    }
                }
            }
        }catch(...){r.effective.status="Category refresh failed; previous resources retained";}
    }
    void map_changed() noexcept {
        custom_font_policy_map_changed();
        TextCalibration::widget_bridge_new_map();
        r.language.clear();r.width=r.height=0;
    }
}
    const Config &saved_config() noexcept {return r.saved;}
    const EffectiveConfig &effective_config() noexcept {return r.effective;}
    bool preview_config(const Config &config,std::string &error) noexcept {
        try {
            if(!r.initialized){error="Font categories not initialized";return false;}
            if(!validate_config(config,error))return false;
            r.setup_cancelled=true; // Explicit editor/console control takes precedence over startup.
            r.setup_available=false;
            auto previous=r.preview;r.preview=config;
            if(!resolve(error)){r.preview=std::move(previous);return false;}
            return true;
        }catch(...){error="Could not prepare category preview";return false;}
    }
    void cancel_preview() noexcept {
        try {r.preview=r.saved;std::string error;if(!resolve(error))r.effective.status=error;}catch(...){}
    }
    bool reload_config(std::string &error) noexcept {
        try {
            std::string raw;Config next;std::vector<std::string>warnings;
            if(!read_ini(raw,error) || !parse_config(raw,next,error,warnings))return false;
            auto previous=r.preview;r.preview=next;
            if(!resolve(error)){r.preview=std::move(previous);return false;}
            r.saved=next;r.raw=std::move(raw);
            r.ini_loaded=true;
            for(const auto &warning:warnings)log("INI_WARNING "+warning);
            log("INI_RELOAD_OK");return true;
        }catch(...){error="Could not reload font settings";return false;}
    }
    bool save_config(const Config &requested,std::string &error) noexcept {
        try {
            auto config=requested;config.initialized=true;
            if(!validate_config(config,error))return false;
            // Save runs at a preframe boundary. Flush the queued preview and
            // reject pending/failed font resources before touching the INI.
            if(!preview_config(config,error))return false;
            refresh_category_fonts_at_frame();
            if(!category_font_request_applied(error))return false;
            std::string disk,output;Config external;std::vector<std::string>warnings;
            if(!read_ini(disk,error) || !parse_config(disk,external,error,warnings))return false;
            if(external!=r.saved){error="Font values changed on disk: use Reload INI before Save";return false;}
            if(!patch_config(disk,config,output,error))return false;
            const auto suffix=std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
            auto backup=r.path;backup+=L".font-ui-backup-"+suffix;
            auto temporary=r.path;temporary+=L".font-ui-tmp-"+suffix;
            if(!CopyFileW(r.path.c_str(),backup.c_str(),TRUE)){error="Could not create a new INI backup";return false;}
            {
                std::ifstream check(backup,std::ios::binary);
                if(!check){error="Could not read INI backup";return false;}
                std::string bytes((std::istreambuf_iterator<char>(check)),{});
                if(check.bad() || bytes!=disk){error="INI backup verification failed";return false;}
            }
            auto handle=CreateFileW(temporary.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(handle==INVALID_HANDLE_VALUE){error="Could not create INI temporary file";return false;}
            DWORD written=0;
            bool success=WriteFile(handle,output.data(),static_cast<DWORD>(output.size()),&written,nullptr) && written==output.size();
            success=FlushFileBuffers(handle)&&success;CloseHandle(handle);
            if(!success){error="INI write failed; original and backup preserved";return false;}
            // Recheck disk immediately before atomic replacement.
            std::string latest;
            if(!read_ini(latest,error) || latest!=disk){error="INI changed during Save; original retained";return false;}
            if(!MoveFileExW(temporary.c_str(),r.path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
                error="Atomic INI replacement failed; backup preserved";return false;
            }
            r.raw=std::move(output);r.saved=config;r.preview=config;
            if(!resolve(error))r.effective.status=error;
            log("INI_SAVE_OK backup="+backup.filename().string());return true;
        }catch(...){error="Could not save font settings; inspect category log";return false;}
    }
    bool category_editor_safe() noexcept {return TextCalibration::category_editor_safe_bridge();}
    void category_font_runtime_status(const std::string &status) noexcept {
        try {r.effective.status=status;log(status);}catch(...){}
    }
    void category_font_actual_faces(const std::array<std::string,6> &faces) noexcept {
        try {r.effective.actual_faces=faces;}catch(...){}
    }
    void initialize_font_categories() noexcept {
        if(r.initialized)return;
        try {
            r.path=std::filesystem::absolute("chimera.ini");
            r.log=get_chimera().get_path()/"font_categories.log";
            std::string diagnostic;
            if(!TextCalibration::initialize_widget_bridge(diagnostic,true)){log(diagnostic);return;}
            log(diagnostic);r.initialized=true;
            if(!reload_config(diagnostic)) {
                r.saved.enabled=false;r.preview=r.saved;
                r.effective.status=diagnostic;log("INI_REJECTED "+diagnostic);
            }
            add_preframe_event(frame,EVENT_PRIORITY_BEFORE);
            add_map_load_event(map_changed,EVENT_PRIORITY_BEFORE);
            initialize_category_editor();
        }catch(...){r.initialized=false;}
    }
}
