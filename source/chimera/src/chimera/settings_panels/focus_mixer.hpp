// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_SETTINGS_PANELS_FOCUS_MIXER_HPP
#define CHIMERA_SETTINGS_PANELS_FOCUS_MIXER_HPP

namespace Chimera::SettingsPanels::FocusMixer {
    // Called on the game thread. Turning the effect off never installs a hook.
    // Returns false if the requested activation is unsupported.
    bool set_active(bool active) noexcept;
}

#endif
