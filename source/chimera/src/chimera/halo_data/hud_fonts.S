;# SPDX-License-Identifier: GPL-3.0-only

.intel_syntax noprefix

.text

.globl _f2_health_label_index_asm
_f2_health_label_index_asm:
    mov edx, 1 ;# Label index, not the health value already pushed by Halo.
    ret

.globl _localized_f1_header_asm
_localized_f1_header_asm:
    pushfd
    pushad
    push dword ptr [esp+0x28] ;# First argument of the header-only draw call.
    call _localized_f1_header
    add esp, 4
    mov [esp+0x28], eax
    popad
    popfd
    ret

.globl _f2_rules_font_asm
_f2_rules_font_asm:
    pushad
    pushfd
    push edx
    call _get_f2_rules_font
    add esp, 4
    mov [esp+0x18], eax
    popfd
    popad
    ret

.globl _fit_f2_rules_text_asm
_fit_f2_rules_text_asm:
    pushfd
    cmp byte ptr [_f2_fit_rules_text], 0
    je f2_draw_original
    pushad
    push dword ptr [esp+0x30] ;# String, third stack argument.
    push eax                 ;# Optional clip rectangle.
    push ecx                 ;# Text bounds.
    call _fit_f2_rule
    lea esp, [esp+12]
    test eax, eax
    jz f2_no_fit
    mov [esp+0x18], eax      ;# Supply the expanded bounds in ECX.
    popad
    popfd
    push dword ptr [esp+12]
    push dword ptr [esp+12]
    push dword ptr [esp+12]
    call dword ptr [_f2_draw_text_original]
    lea esp, [esp+12]
    mov byte ptr [_native_menu_transform_active], 0
    ret
f2_no_fit:
    popad
f2_draw_original:
    popfd
    jmp dword ptr [_f2_draw_text_original]

.globl _compact_f2_glyph_quad_asm
_compact_f2_glyph_quad_asm:
    pushfd
    cmp byte ptr [_f2_compact_native_glyphs], 0
    jne native_glyph_adjust
    cmp byte ptr [_native_menu_transform_active], 0
    je f2_glyph_done
native_glyph_adjust:
    pushad
    ;# Native callback frame, before the engine pushes DrawPrimitiveUP arguments.
    lea eax, [esp+0x50] ;# First vertex (0x28 + 0x28).
    mov ecx, [esp+0xbc] ;# FontCharacter pointer (0x94 + 0x28).
    movsx edx, word ptr [esp+0xc8] ;# Top (0xa0 + 0x28).
    movsx ebx, word ptr [esp+0xd0] ;# Clipped rows at the top (0xa8 + 0x28).
    push ecx
    push ebx
    push edx
    push eax
    call _compact_f2_glyph_quad
    add esp, 16
    popad
f2_glyph_done:
    popfd
    ret

;# Get the scoreboard font and put it into the esi register
.globl _get_scoreboard_font_esi_asm
_get_scoreboard_font_esi_asm:
    pushad
    pushfd
    call _get_scoreboard_font
    mov [esp+0x8], eax
    popfd
    popad
    ret

;# Get the scoreboard font and put it into the edx register
.globl _get_scoreboard_font_edx_asm
_get_scoreboard_font_edx_asm:
    pushad
    pushfd
    call _get_scoreboard_font
    mov [esp+0x18], eax
    popfd
    popad
    ret

;# Get the name font into the eax register
.globl _get_name_font_eax_asm
_get_name_font_eax_asm:
    pushad
    pushfd
    call _get_name_font
    mov [esp+0x20], eax
    popfd
    popad
    ret

.globl _on_pickup_hud_text_asm
_on_pickup_hud_text_asm:
    pushfd
    pushad
    push dword ptr [esp+0x50]
    push dword ptr [esp+0x34]
    call _on_pickup_hud_text
    add esp, 0x8
    popad
    popfd
    ret

.macro hold_prompt_dispatch name, original
.globl \name
\name:
    pushfd
    pushad
    call _use_native_hold_prompt_layout
    test al, al
    popad
    jnz 1f
    popfd
    jmp draw_hold_prompt
1:
    popfd
    jmp dword ptr [\original]
.endm

hold_prompt_dispatch _on_hold_prompt_text_asm, _hold_prompt_text_original
hold_prompt_dispatch _on_hold_prompt_button_asm, _hold_prompt_button_original

.globl _offset_legacy_pickup_prompt_bounds_asm
_offset_legacy_pickup_prompt_bounds_asm:
    ;# The trampoline saves flags and registers before calling us (0x28 bytes).
    ;# Halo's current cursor rectangle and original bounds are at 0x14 and 0x20.
    lea eax, [esp+0x48]
    lea ecx, [esp+0x3c]
    push eax
    push ecx
    call _offset_legacy_pickup_prompt_bounds
    add esp, 8
    ret

draw_hold_prompt:
    pushfd
    pushad
    push dword ptr [ecx]
    push esi
    push dword ptr [esp+0x38]
    call _on_hold_hud_text
    add esp, 0xC
    popad
    popfd
    ret

.globl _on_hud_text_textbox_esi_asm
_on_hud_text_textbox_esi_asm:
    cmp dword ptr [_hud_text_draw_is_textbox], 1
    je skip_this
    pushfd
    pushad
    push dword ptr [ecx]
    push esi
    push dword ptr [esp+0x38]
    call _on_hold_hud_text
    add esp, 0xC
    popad
    popfd
    jmp dword ptr [_skip_icon_hud_test_draw]

    skip_this:
    jmp dword ptr [_on_hud_text_textbox_esi_inst]

.globl _on_draw_textbox_icons_asm
_on_draw_textbox_icons_asm:
    push ecx
    call _is_textbox_with_icons
    add esp, 4
    ret

.globl _on_weapon_pick_up_hud_text_asm
_on_weapon_pick_up_hud_text_asm:
    pushfd
    pushad
    push dword ptr [esp+0x48]
    push dword ptr [esp+0x34]
    call _on_pickup_hud_text
    add esp, 0x8
    popad
    popfd
    ret

.globl _on_names_above_heads_hud_text_asm
_on_names_above_heads_hud_text_asm:
    pushfd
    pushad
    push 0
    push ecx
    push dword ptr [esp+0x38]
    call _on_names_above_heads_hud_text
    add esp, 0xC
    popad
    popfd
    ret

.globl _on_stare_hud_text_asm
_on_stare_hud_text_asm:
    pushfd
    pushad
    push 1
    push ecx
    push dword ptr [esp+0x38]
    call _on_names_above_heads_hud_text
    add esp, 0xC
    popad
    popfd
    ret

.globl _on_cutscene_text_asm
_on_cutscene_text_asm:
    pushfd
    pushad
    call _cutscene_text_layout
    test eax, eax
    jz cutscene_override
    cmp eax, 2
    popad
    je cutscene_native_widescreen
    popfd
    jmp dword ptr [_cutscene_text_original]

cutscene_native_widescreen:
    popfd
    call _widescreen_cutscene_text_before_asm
    ;# Repeat Halo's three caller-cleaned arguments for the nested native call.
    push dword ptr [esp+12]
    push dword ptr [esp+12]
    push dword ptr [esp+12]
    call dword ptr [_cutscene_text_original]
    lea esp, [esp+12]
    call _widescreen_cutscene_text_after_asm
    ret

cutscene_override:
    popad
    popfd
.globl _on_menu_hud_text_double_scaled_asm
_on_menu_hud_text_double_scaled_asm:
    pushfd
    pushad
    push 0xFFFFFFFF
    push 2
    push ecx
    push dword ptr [esp+0x3C]
    call _on_menu_hud_text
    add esp, 0x10
    popad
    popfd
    ret

.globl _on_menu_hud_text_double_scaled_large_asm
_on_menu_hud_text_double_scaled_large_asm:
    pushfd
    pushad
    push 3
    push 2
    push ecx
    push dword ptr [esp+0x3C]
    call _on_menu_hud_text
    add esp, 0x10
    popad
    popfd
    ret

.globl _on_menu_hud_text_asm
_on_menu_hud_text_asm:
    pushfd
    pushad
    push 0xFFFFFFFF
    push 1
    push ecx
    push dword ptr [esp+0x3C]
    call _on_menu_hud_text
    add esp, 0x10
    popad
    popfd
    ret

.globl _on_menu_hud_text_large_asm
_on_menu_hud_text_large_asm:
    pushfd
    pushad
    push 3
    push 1
    push ecx
    push dword ptr [esp+0x3C]
    call _on_menu_hud_text
    add esp, 0x10
    popad
    popfd
    ret

.globl _on_menu_hud_text_scoreboard_asm
_on_menu_hud_text_scoreboard_asm:
    pushfd
    pushad
    call _get_scoreboard_font_generic
    push eax
    push 1
    add dword ptr [ecx], 0x40000 ;# add an extra 4 virtual pixels to account for widescreen fix memery
    push ecx
    push dword ptr [esp+0x3C]
    call _on_menu_hud_text
    add esp, 0x10
    popad
    popfd
    ret

.globl _on_menu_hud_text_unscaled_asm
_on_menu_hud_text_unscaled_asm:
    pushfd
    pushad
    push 0xFFFFFFFF
    push 0
    push ecx
    push dword ptr [esp+0x3C]
    call _on_menu_hud_text
    add esp, 0x10
    popad
    popfd
    ret

.globl _on_menu_hud_text_unscaled_large_asm
_on_menu_hud_text_unscaled_large_asm:
    pushfd
    pushad
    push 3
    push 0
    push ecx
    push dword ptr [esp+0x3C]
    call _on_menu_hud_text
    add esp, 0x10
    popad
    popfd
    ret

zero: .long 0

.globl _hud_text_fmul_with_0_asm
_hud_text_fmul_with_0_asm:
    fmul dword ptr [zero]
    fadd dword ptr [_hud_text_new_line_spacing]
    ret

# Same four-argument ABI as the original menu wrapper; no additional stack slots.
.globl _on_calibration_menu_text_asm
_on_calibration_menu_text_asm:
    pushfd
    pushad
    push 0xFFFFFFFF
    push 1
    push ecx
    push dword ptr [esp+0x3C]
    call _on_calibration_menu_text
    add esp, 0x10
    popad
    popfd
    ret

# Same four-argument ABI as the original menu wrapper; no additional stack slots.
.globl _on_calibration_menu_text_2_asm
_on_calibration_menu_text_2_asm:
    pushfd
    pushad
    push 0xFFFFFFFF
    push 1
    push ecx
    push dword ptr [esp+0x3C]
    call _on_calibration_menu_text_2
    add esp, 0x10
    popad
    popfd
    ret

# Same four-argument ABI as the original menu wrapper; no additional stack slots.
.globl _on_calibration_menu_prompt_asm
_on_calibration_menu_prompt_asm:
    pushfd
    pushad
    push 0xFFFFFFFF
    push 1
    push ecx
    push dword ptr [esp+0x3C]
    call _on_calibration_menu_prompt
    add esp, 0x10
    popad
    popfd
    ret

# Enter/Cancel labels only; editable input uses its original wrapper.
.globl _on_calibration_menu_buttons_asm
_on_calibration_menu_buttons_asm:
    pushfd
    pushad
    push 0xFFFFFFFF
    push 1
    push ecx
    push dword ptr [esp+0x3C]
    call _on_calibration_menu_buttons
    add esp, 0x10
    popad
    popfd
    ret
