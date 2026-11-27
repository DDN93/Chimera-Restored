// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_TEXT_CALIBRATION_RENDER_HPP
#define CHIMERA_TEXT_CALIBRATION_RENDER_HPP

#include "geometry.hpp"
#include "widget_bridge.hpp"
#include "native_metrics.hpp"
#include "server_cell_fit.hpp"
#include "scoped_com_reference.hpp"
#include "reference_multiline_layout.hpp"
#include "../output/draw_text.hpp"
#include <span>
#include <tuple>

namespace Chimera {
    struct TextCalibrationLineRenderInfo {
        TextCalibration::Rect origin{},native_ink_local{},candidate_ink_local{};
        double baseline=0,native_advance=0;
        bool native_empty=true,candidate_empty=true;
    };
    struct TextCalibrationRenderInfo {
        TextCalibration::Rect container{};
        TextCalibration::Rect text{};
        TextCalibration::Rect native_text{}, native_bounds{}, fit_bounds{}, dispatch_clip{};
        bool dispatch_clip_verified=false, native_left_envelope=false;
        TextCalibration::Rect label_component{};
        bool label_component_verified=false, label_vertical_envelope=false;
        bool dynamic_truncated=false;unsigned dynamic_kind=0;std::size_t retained_code_units=0;
        double native_line_pitch=0;std::size_t explicit_line_count=0;
        bool multiline_boxed=false;
        std::vector<TextCalibrationLineRenderInfo> explicit_line_layout;
        double native_baseline=0;
        int pixel_height=0;
        bool fits=false, native_available=false;
        std::string role;
        double baseline = 0.0;
        std::string font_identity;
        std::string reason;
        bool automatic_applied = false;
        bool available = false;
    };

    // Identity of the currently resolved font, in resolution-independent virtual units.
    std::string calibration_font_identity(const std::variant<TagID, GenericFont> &font);
    bool native_menu_metrics(const std::wstring &text,const std::variant<TagID,GenericFont> &font,
                             TextCalibration::NativeMetrics &out,std::string &reason) noexcept;
    void clear_native_menu_metrics() noexcept;

    // Render an original menu draw through the existing D3DX font. Returning false
    // means the caller must preserve the original apply_text path unchanged.
    bool draw_calibrated_menu_text(const std::wstring &text,
                                  const TextCalibration::Rect &bounds,
                                  const ColorARGB &color,
                                  const std::variant<TagID, GenericFont> &font,
                                  FontAlignment alignment,
                                  bool automatic, bool center_vertical,
                                  const TextCalibration::Adjustment &adjustment,
                                  TextCalibrationRenderInfo &info,
                                  const TextCalibration::Rect &native_bounds,
                                  const TextCalibration::Rect &dispatch_clip={}, bool dispatch_clip_verified=false,
                                  const TextCalibration::ServerCellRoleProof &dynamic_proof={}, unsigned generation=0,
                                  bool capture_line_proof=false,
                                  const TextCalibration::Rect &label_component={},
                                  bool exact_leaf_label_proof=false) noexcept;

    // Filled rectangle in the same virtual 480px space as menu text. All device
    // state touched by this helper is restored before it returns.
    void draw_text_calibration_panel_rect(const TextCalibration::Rect &bounds,
                                         const ColorARGB &color) noexcept;
    struct PanelTriangleVertex {
        double x, y;
        ColorARGB color;
    };
    inline constexpr std::size_t panel_triangle_vertex_limit = 240;
    // Batched, color-interpolated triangles in virtual 480px coordinates.
    void draw_text_calibration_panel_triangles(std::span<const PanelTriangleVertex> vertices) noexcept;
    // Arrow rooted at the hit-test point, in the same 480px virtual space.
    void draw_text_calibration_panel_arrow(double x, double y, double units,
                                          const ColorARGB &fill, const ColorARGB &outline) noexcept;
}

#endif
