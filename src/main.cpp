#include <android/log.h>

#include <mod/amlmod.h>
#include <mod/config.h>

#include <aml-psdk/game_sa/Events.h>

#include "render_pipeline.h"

#define SAVE_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE", __VA_ARGS__)
#define SAVE_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE", __VA_ARGS__)

MYMODCFG(net.hesta.san_andreas_vanilla_enhanced, San Andreas Vanilla Enhanced, 0.3.0-alpha, hesta-lang)
NEEDGAME(com.rockstargames.gtasa)

namespace
{
    ConfigEntry* g_enabled = nullptr;
    ConfigEntry* g_quality = nullptr;
    ConfigEntry* g_atmosphere = nullptr;
    ConfigEntry* g_bloom = nullptr;
    ConfigEntry* g_sunlight = nullptr;
    ConfigEntry* g_colorGrade = nullptr;

    void SAVE_DrawWorldBeforeHud()
    {
        SAVE_RenderPipelineSettings settings;
        settings.enabled = !g_enabled || g_enabled->GetBool();
        if (g_quality)
            settings.quality = g_quality->GetInt();
        if (g_atmosphere)
            settings.atmosphere = g_atmosphere->GetFloat();
        if (g_bloom)
            settings.bloom = g_bloom->GetFloat();
        if (g_sunlight)
            settings.sunlight = g_sunlight->GetFloat();
        if (g_colorGrade)
            settings.colorGrade = g_colorGrade->GetFloat();

        SAVE_RenderPipeline::SetSettings(settings);
        SAVE_RenderPipeline::DrawWorldBeforeHud();
    }

    void SAVE_Shutdown()
    {
        SAVE_RenderPipeline::Shutdown();
    }
}

ON_ALL_MODS_LOAD()
{
    SAVE_LOGI("SAVE 0.3.0-alpha: initializing new atmospheric shader pipeline");

    if (!aml)
    {
        SAVE_LOGE("AML interface unavailable; shader pipeline not registered");
        return;
    }

    if (cfg)
    {
        g_enabled = cfg->Bind("ShaderEnabled", true);
        g_quality = cfg->Bind("ShaderQuality", 1);
        g_atmosphere = cfg->Bind("Atmosphere", 0.65f);
        g_bloom = cfg->Bind("Bloom", 0.45f);
        g_sunlight = cfg->Bind("Sunlight", 0.55f);
        g_colorGrade = cfg->Bind("ColorGrade", 0.70f);
    }

    // This is a screen-space shader pass. It deliberately does not modify
    // TimeCycle, GTA's native cloud renderer, or native shadow-camera settings.
    Events::drawingEvent.before += SAVE_DrawWorldBeforeHud;
    Events::shutdownRwEvent.before += SAVE_Shutdown;

    SAVE_LOGI("New atmospheric shader registered before GTA HUD");
}
