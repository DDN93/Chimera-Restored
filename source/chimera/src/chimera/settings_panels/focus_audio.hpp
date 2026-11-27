// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace Chimera::SettingsPanels::FocusAudio {
    // This stream is driven by the game thread only, outside DllMain.
    void start() noexcept;
    void stop(bool cue) noexcept;
    void service() noexcept;
}
