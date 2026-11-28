#include <android/log.h>
#include <algorithm>
#include <cmath>

#include <mod/amlmod.h>
#include <mod/config.h>

#include <aml-psdk/game_sa/other/TimeCycle.h>
#include <aml-psdk/game_sa/other/Clouds.h>
#include <aml-psdk/game_sa/engine/Shadows.h>
#include <aml-psdk/game_sa/Events.h>

#include "lighting.h"
#include "render_pipeline.h"

#define SAVE_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE", __VA_ARGS__)
#define SAVE_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE", __VA_ARGS__)

MYMODCFG(net.hesta.san_andreas_vanilla_enhanced, San Andreas Vanilla Enhanced, 0.2.0-alpha, hesta-lang)
NEEDGAME(com.rockstargames.gtasa)

DECL_HOOKv(SAVE_TimeCycleUpdate);
DECL_HOOK(RwCamera*, SAVE_ShadowCameraCreate, CShadowCamera*, RwInt32);
DECL_HOOKv(SAVE_CloudsRender);
DECL_HOOK(float, SAVE_CloudsGetMaxDistance);

namespace
{
    constexpr const char* kSkyGfxMobileGuid = "net.rusjj.skygfxmobile";

    constexpr RwInt32 kMaxDynamicShadowResolution = 128;
    constexpr RwInt32 kMinDynamicShadowResolution = 64;
    constexpr float kDefaultVolumetricCloudDistance = 420.0f;
    constexpr float kMinVolumetricCloudDistance = 220.0f;

    ConfigEntry* g_pDynamicShadowResolution = nullptr;
    ConfigEntry* g_pNativeVolumetricClouds = nullptr;
    ConfigEntry* g_pVolumetricCloudDistance = nullptr;

    ConfigEntry* g_pModernPipeline = nullptr;
    ConfigEntry* g_pPreserveSkyGfxOutput = nullptr;
    ConfigEntry* g_pExposure = nullptr;
    ConfigEntry* g_pBloomStrength = nullptr;
    ConfigEntry* g_pContrast = nullptr;
    ConfigEntry* g_pSaturation = nullptr;
    ConfigEntry* g_pVignette = nullptr;
    ConfigEntry* g_pWarmth = nullptr;

    bool g_bSkyGfxMobileLoaded = false;
    bool g_bLoggedShadowResolutionCap = false;
    bool g_bLoggedCloudUnavailable = false;
}

void HookOf_SAVE_TimeCycleUpdate()
{
    if (SAVE_TimeCycleUpdate)
        SAVE_TimeCycleUpdate();

    if (!g_bSkyGfxMobileLoaded)
        SAVE_ApplyTimeCycleLighting();
}

RwCamera* HookOf_SAVE_ShadowCameraCreate(CShadowCamera* shadowCamera, RwInt32 resolution)
{
    if (!SAVE_ShadowCameraCreate)
        return nullptr;

    RwInt32 configuredMax = kMaxDynamicShadowResolution;
    if (g_pDynamicShadowResolution)
    {
        g_pDynamicShadowResolution->Clamp(
            kMinDynamicShadowResolution,
            kMaxDynamicShadowResolution
        );

        configuredMax =
            (g_pDynamicShadowResolution->GetInt() < 96)
                ? kMinDynamicShadowResolution
                : kMaxDynamicShadowResolution;
    }

    const RwInt32 cappedResolution =
        (resolution > configuredMax) ? configuredMax : resolution;

    if (cappedResolution != resolution && !g_bLoggedShadowResolutionCap)
    {
        g_bLoggedShadowResolutionCap = true;
        SAVE_LOGI("Dynamic shadow camera resolution capped: %d -> %d",
                  resolution, cappedResolution);
    }

    return SAVE_ShadowCameraCreate(shadowCamera, cappedResolution);
}

float HookOf_SAVE_CloudsGetMaxDistance()
{
    if (!SAVE_CloudsGetMaxDistance)
        return kDefaultVolumetricCloudDistance;

    const float nativeDistance = SAVE_CloudsGetMaxDistance();
    float configuredDistance = kDefaultVolumetricCloudDistance;

    if (g_pVolumetricCloudDistance)
    {
        g_pVolumetricCloudDistance->Clamp(
            kMinVolumetricCloudDistance,
            kDefaultVolumetricCloudDistance
        );
        configuredDistance = g_pVolumetricCloudDistance->GetFloat();
    }

    if (!std::isfinite(configuredDistance))
        configuredDistance = kDefaultVolumetricCloudDistance;

    if (!std::isfinite(nativeDistance) || nativeDistance <= 0.0f)
        return configuredDistance;

    return std::min(nativeDistance, configuredDistance);
}

void HookOf_SAVE_CloudsRender()
{
    if (SAVE_CloudsRender)
        SAVE_CloudsRender();

    if (g_bSkyGfxMobileLoaded ||
        !g_pNativeVolumetricClouds ||
        !g_pNativeVolumetricClouds->GetBool())
        return;

    if (!CClouds::VolumetricCloudsRender)
    {
        if (!g_bLoggedCloudUnavailable)
        {
            g_bLoggedCloudUnavailable = true;
            SAVE_LOGE("Native volumetric cloud renderer unavailable on this game build");
        }
        return;
    }

    CClouds::VolumetricCloudsRender();
}

void SAVE_DrawWorldBeforeHud()
{
    SAVE_RenderPipelineSettings settings;
    settings.enabled = !g_pModernPipeline || g_pModernPipeline->GetBool();
    settings.preserveSkyGfxOutput =
        !g_pPreserveSkyGfxOutput || g_pPreserveSkyGfxOutput->GetBool();
    settings.skyGfxLoaded = g_bSkyGfxMobileLoaded;

    if (g_pExposure)
        settings.exposure = g_pExposure->GetFloat();
    if (g_pBloomStrength)
        settings.bloomStrength = g_pBloomStrength->GetFloat();
    if (g_pContrast)
        settings.contrast = g_pContrast->GetFloat();
    if (g_pSaturation)
        settings.saturation = g_pSaturation->GetFloat();
    if (g_pVignette)
        settings.vignette = g_pVignette->GetFloat();
    if (g_pWarmth)
        settings.warmth = g_pWarmth->GetFloat();

    SAVE_RenderPipeline::SetSettings(settings);
    SAVE_RenderPipeline::DrawWorldBeforeHud();
}

void SAVE_ShutdownRenderPipeline()
{
    SAVE_RenderPipeline::Shutdown();
}

ON_ALL_MODS_LOAD()
{
    SAVE_LOGI("SAVE 0.2.0-alpha: initializing GTA SA Android 2.00 / ARMv7");

    if (!aml)
    {
        SAVE_LOGE("AML interface unavailable; SAVE cannot initialize");
        return;
    }

    if (cfg)
    {
        g_pDynamicShadowResolution = cfg->Bind("DynamicShadowResolution", kMaxDynamicShadowResolution);
        g_pNativeVolumetricClouds = cfg->Bind("NativeVolumetricClouds", true);
        g_pVolumetricCloudDistance = cfg->Bind(
            "VolumetricCloudDistance",
            kDefaultVolumetricCloudDistance
        );

        g_pModernPipeline = cfg->Bind("ModernPipeline", true);
        g_pPreserveSkyGfxOutput = cfg->Bind("PreserveSkyGFXOutput", true);
        g_pExposure = cfg->Bind("Exposure", 1.10f);
        g_pBloomStrength = cfg->Bind("BloomStrength", 0.18f);
        g_pContrast = cfg->Bind("Contrast", 1.08f);
        g_pSaturation = cfg->Bind("Saturation", 1.10f);
        g_pVignette = cfg->Bind("Vignette", 0.10f);
        g_pWarmth = cfg->Bind("Warmth", 0.035f);
    }

    g_bSkyGfxMobileLoaded = aml->HasMod(kSkyGfxMobileGuid);
    if (g_bSkyGfxMobileLoaded)
    {
        SAVE_LOGI("SkyGFX Mobile detected (GUID: %s); native TimeCycle override bypassed",
                  kSkyGfxMobileGuid);
    }
    else
    {
        SAVE_LOGI("SkyGFX Mobile not detected; SAVE owns the modern color profile");
    }

    if (!g_bSkyGfxMobileLoaded)
    {
        if (!CTimeCycle::Update)
        {
            SAVE_LOGE("CTimeCycle::Update symbol unavailable; native lighting enhancement disabled");
        }
        else if (HOOK(SAVE_TimeCycleUpdate, CTimeCycle::Update))
        {
            SAVE_LOGI("Native ambient +10%% and directional illumination +8%% enabled");
        }
        else
        {
            SAVE_LOGE("Failed to install CTimeCycle::Update hook");
        }
    }

    // Native shadow resolution control remains independent of the color pipeline.
    if (!CShadowCamera::FuncProxy_Create)
    {
        SAVE_LOGE("CShadowCamera::Create symbol unavailable; shadow resolution cap disabled");
    }
    else if (HOOK(SAVE_ShadowCameraCreate, CShadowCamera::FuncProxy_Create))
    {
        SAVE_LOGI("Native dynamic shadow quality control enabled (64x64 or 128x128)");
    }
    else
    {
        SAVE_LOGE("Failed to hook CShadowCamera::Create");
    }

    // The stock volumetric cloud pass is kept optional and isolated from SkyGFX.
    if (!g_bSkyGfxMobileLoaded)
    {
        if (!CClouds::Render || !CClouds::VolumetricCloudsRender ||
            !CClouds::VolumetricCloudsGetMaxDistance)
        {
            SAVE_LOGE("Native cloud symbols unavailable; SAVE cloud pass disabled");
        }
        else if (HOOK(SAVE_CloudsGetMaxDistance, CClouds::VolumetricCloudsGetMaxDistance))
        {
            if (HOOK(SAVE_CloudsRender, CClouds::Render))
                SAVE_LOGI("Native volumetric cloud pass enabled (distance cap 220-420m)");
            else
                SAVE_LOGE("Failed to hook CClouds::Render; SAVE cloud pass disabled");
        }
        else
        {
            SAVE_LOGE("Failed to hook cloud max-distance function; SAVE cloud pass disabled");
        }
    }

    // The PSDK event runs before Render2dStuff, after the world scene is complete.
    // SAVE copies and grades that scene, then GTA draws its HUD on top unchanged.
    Events::drawingEvent.before += SAVE_DrawWorldBeforeHud;
    Events::shutdownRwEvent.before += SAVE_ShutdownRenderPipeline;

    SAVE_LOGI("Modern Realistic post-process registered before GTA HUD; config key: ModernPipeline");
}
