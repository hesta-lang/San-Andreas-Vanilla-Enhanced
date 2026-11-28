#pragma once

struct SAVE_RenderPipelineSettings
{
    bool enabled = true;
    bool preserveSkyGfxOutput = true;
    bool skyGfxLoaded = false;
    float exposure = 1.10f;
    float bloomStrength = 0.18f;
    float contrast = 1.08f;
    float saturation = 1.10f;
    float vignette = 0.10f;
    float warmth = 0.035f;
};

namespace SAVE_RenderPipeline
{
    void SetSettings(const SAVE_RenderPipelineSettings& settings);
    void DrawWorldBeforeHud();
    void Shutdown();
}
