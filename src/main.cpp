#include <android/log.h>
#include <algorithm>
#include <cmath>

#include <mod/amlmod.h>
#include <mod/config.h>

#include <aml-psdk/game_sa/other/TimeCycle.h>
#include <aml-psdk/game_sa/other/Clouds.h>
#include <aml-psdk/game_sa/engine/Shadows.h>

#include "lighting.h"

#define SAVE_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE", __VA_ARGS__)
#define SAVE_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE", __VA_ARGS__)

MYMODCFG(net.hesta.san_andreas_vanilla_enhanced, San Andreas Vanilla Enhanced, 0.1.6-alpha, hesta-lang)
NEEDGAME(com.rockstargames.gtasa)

DECL_HOOKv(SAVE_TimeCycleUpdate);
DECL_HOOK(RwCamera*, SAVE_ShadowCameraCreate, CShadowCamera*, RwInt32);
DECL_HOOKv(SAVE_CloudsRender);
DECL_HOOK(float, SAVE_CloudsGetMaxDistance);

namespace
{
    // SkyGFX Mobile owns its PS2-style TimeCycle, shading, colour and cloud pipeline.
    // Match the GUID reported by AML's installed-mod list.
    constexpr const char* kSkyGfxMobileGuid = "net.rusjj.skygfxmobile";

    constexpr RwInt32 kMaxDynamicShadowResolution = 128;
    constexpr RwInt32 kMinDynamicShadowResolution = 64;
    constexpr float kDefaultVolumetricCloudDistance = 420.0f;
    constexpr float kMinVolumetricCloudDistance = 220.0f;

    ConfigEntry* g_pDynamicShadowResolution = nullptr;
    ConfigEntry* g_pNativeVolumetricClouds = nullptr;
    ConfigEntry* g_pVolumetricCloudDistance = nullptr;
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

        // Keep shadow rasters power-of-two for RenderWare compatibility.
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
        SAVE_LOGI("Dynamic shadow camera resolution capped: %d -> %d (quality setting)",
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

    // The game's VolumetricCloudsRender calls this function internally to
    // refresh its max distance. Capping this return value survives that reset.
    return std::min(nativeDistance, configuredDistance);
}

void HookOf_SAVE_CloudsRender()
{
    if (SAVE_CloudsRender)
        SAVE_CloudsRender();

    // SkyGFX Mobile already provides its own volumetric cloud effect.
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

    // The maximum distance is capped by SAVE_CloudsGetMaxDistance, called
    // internally by VolumetricCloudsRender. Do not write the field here:
    // the native renderer recalculates it on every pass.
    CClouds::VolumetricCloudsRender();
}

ON_ALL_MODS_LOAD()
{
    SAVE_LOGI("SAVE 0.1.6-alpha: initializing GTA SA Android 2.00 / ARMv7");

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
    }

    // Run after all AML mods have loaded so this check is load-order independent.
    g_bSkyGfxMobileLoaded = aml->HasMod(kSkyGfxMobileGuid);

    if (g_bSkyGfxMobileLoaded)
    {
        SAVE_LOGI("SkyGFX Mobile detected (GUID: %s); SAVE TimeCycle and extra cloud overrides disabled",
                  kSkyGfxMobileGuid);
    }
    else
    {
        SAVE_LOGI("SkyGFX Mobile not detected (GUID checked: %s)", kSkyGfxMobileGuid);
    }

    if (g_bSkyGfxMobileLoaded)
    {
        // SkyGFX owns the PS2 colour, lighting and cloud pipeline.
    }
    else if (!CTimeCycle::Update)
    {
        SAVE_LOGE("CTimeCycle::Update symbol unavailable; native lighting enhancement disabled");
    }
    else
    {
        HOOK(SAVE_TimeCycleUpdate, CTimeCycle::Update);

        if (SAVE_TimeCycleUpdate)
            SAVE_LOGI("Native ambient +10%% and directional illumination +8%% enabled");
        else
            SAVE_LOGE("Failed to install CTimeCycle::Update hook");
    }

    // This optimization is independent of the TimeCycle override and remains
    // available with or without SkyGFX Mobile.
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

    // Add the game's existing high-volume cloud pass only when SkyGFX is absent.
    if (g_bSkyGfxMobileLoaded)
        return;

    if (!CClouds::Render || !CClouds::VolumetricCloudsRender)
    {
        SAVE_LOGE("CClouds render symbols unavailable; native volumetric clouds disabled");
        return;
    }

    if (!CClouds::VolumetricCloudsGetMaxDistance)
    {
        SAVE_LOGE("CClouds::VolumetricCloudsGetMaxDistance unavailable; cloud distance cap disabled");
        return;
    }

    if (!HOOK(SAVE_CloudsGetMaxDistance, CClouds::VolumetricCloudsGetMaxDistance))
    {
        SAVE_LOGE("Failed to hook cloud max-distance function; native volumetric clouds disabled");
        return;
    }

    if (HOOK(SAVE_CloudsRender, CClouds::Render))
        SAVE_LOGI("Native volumetric cloud pass enabled (distance cap 220-420m; config: NativeVolumetricClouds, VolumetricCloudDistance)");
    else
        SAVE_LOGE("Failed to hook CClouds::Render; native volumetric clouds disabled");
}
