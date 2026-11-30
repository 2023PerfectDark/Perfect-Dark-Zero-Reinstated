// Game-specific patches.
#pragma once

namespace game_patches
{
    enum class PatchId
    {
        Fps60Unlock,
        AspectRatio16_9
    };

    bool IsEnabled(PatchId patch);
    void ApplyEnabledPatches();
    void UpdateFov();
    // Third-person FOV: puts `fov` in the guest FOV scale for one gameplay
    // camera update (false, and nothing written, if it equals pdz_fov or is
    // outside 40-120). RestoreFov puts pdz_fov back.
    bool OverrideFov(float fov);
    void RestoreFov();
} // namespace game_patches
