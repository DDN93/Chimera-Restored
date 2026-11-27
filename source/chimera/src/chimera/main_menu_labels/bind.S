;# SPDX-License-Identifier: GPL-3.0-only
.intel_syntax noprefix
.text
.globl _main_menu_select_texture_asm
_main_menu_select_texture_asm:
    // Native code has already loaded EDX=texture, EAX=device, ESI=BitmapData.
    // Preserve every register and both FP/SIMD state; change only the bound
    // texture argument. The original SetTexture and draw remain in Halo.
    pushfd
    pushad
    sub esp, 528
    lea ebp, [esp + 15]
    and ebp, -16
    fxsave [ebp]
    push eax
    push edx
    push esi
    call _main_menu_select_texture
    add esp, 12
    mov [esp + 548], eax
    fxrstor [ebp]
    add esp, 528
    popad
    popfd
    ret
