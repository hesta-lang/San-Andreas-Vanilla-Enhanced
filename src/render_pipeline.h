#pragma once

struct SAVE_RenderPipelineSettings
{
    bool enabled = true;
    int quality = 1;             // 0 = low, 1 = balanced, 2 = high
    float atmosphere = 0.65f;
    float bloom = 0.45f;
    float sunlight = 0.55f;
    float colorGrade = 0.70f;
};

namespace SAVE_RenderPipeline
{
    void SetSettings(const SAVE_RenderPipelineSettings& settings);
    void DrawWorldBeforeHud();
    void Shutdown();
}
