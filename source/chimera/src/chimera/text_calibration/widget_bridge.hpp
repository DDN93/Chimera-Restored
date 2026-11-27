// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "geometry.hpp"
#include <string>
namespace Chimera { struct BitmapData; }
namespace Chimera::TextCalibration {
    struct Binding {
        std::string path, menu, ancestry;
        Rect widget, visible, clickable;
        void *instance=nullptr;
        unsigned type=0, generation=0;
        int scope_source=0;
        Rect dispatch_clip{};
        double canonical_width=0,canonical_height=0;
        bool background=false, alpha=false, editable=false, clickable_available=false;
        bool verified_static_leaf_label=false;
    };
    bool initialize_widget_bridge(std::string &diagnostic,bool categories_only=false) noexcept;
    bool current_widget_binding(Binding &binding,const char **reject_reason=nullptr) noexcept;
    // Only during the engine's verified name/map textbox callback. Bounds come
    // from that live instance and its actual dispatcher position/clip.
    bool category_server_cell(Rect &bounds) noexcept;
    // Diagnostic-only context. Never grants a binding or changes render policy.
    // Call only for opt-in tracing; names are copied after existing validation.
    struct BindingTraceContext {
        std::string text_scope_path,dispatch_scope_path,known_menu,known_ancestry;
        unsigned generation=0,text_scope_type=0,dispatch_scope_type=0;
        int text_scope_source=0;
        Rect dispatch_clip{};
        bool text_scope_present=false,dispatch_scope_present=false;
        bool same_scope_widget=false,definition_matches_tag=false;
        bool hierarchy_verified=false,dispatch_clip_available=false;
    };
    void trace_widget_context(BindingTraceContext &context) noexcept;
    void widget_bridge_new_map() noexcept;
    void widget_bridge_frame() noexcept;
    std::string loaded_ui_language();
    std::uint32_t localized_rules_font(std::uint32_t original, bool &compact) noexcept;
    bool widget_editor_safe() noexcept;
    bool category_editor_safe_bridge() noexcept;
    bool widget_edit_supported(const Binding &binding, std::string &reason) noexcept;
    bool apply_widget_edit(const Binding &binding,const Adjustment &adjustment,std::string &reason) noexcept;
    void restore_widget_edits() noexcept;
    bool widget_cursor(double &x,double &y) noexcept;
    // Called ONLY while the engine owns the pixel allocation, before texture upload.
    void capture_widget_bitmap(BitmapData *bitmap) noexcept;
    // Called after the official widescreen transform, not inferred from static map offsets.
    void capture_widget_quad(Rect quad,Rect texture_uv) noexcept;
    bool text_editor_owns_input() noexcept; // implemented in runtime.cpp
}
