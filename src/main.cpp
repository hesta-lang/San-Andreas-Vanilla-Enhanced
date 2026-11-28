#include <android/log.h>
#include <cmath>

#include <mod/amlmod.h>
#include <mod/config.h>

#include <aml-psdk/game_sa/other/TimeCycle.h>
#include <aml-psdk/game_sa/other/Clouds.h>
#include <aml-psdk/game_sa/engine/Shadows.h>

#include "lighting.h"

#define SAVE_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE", __VA_ARGS__)
#define SAVE_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE", __VA_ARGS__)

MYMODCFG(net.hesta.san_andreas_vanilla_enhanced, San Andreas Vanilla Enhanced, 0.1.3-alpha, hesta-lang)
NEEDGAME(com.rockstargames.gtasa)

DECL_HOOKv(SAVE_TimeCycleUpdate);
DECL_HOOK(RwCamera*, SAVE_ShadowCameraCreate, CShadowCamera*, RwInt32);
DECL_HOOKv(SAVE_CloudsRender);

namespace
{
    // SkyGFX Mobile owns its PS2-style TimeCycle, shading, colour and cloud pipeline.
    // SAVE must not stack a second correction or volumetric cloud pass on top of it.
    constexpr const char* kSkyGfxMobileGuid = "net.tofw.rusjj.gtasa.skygfx";

    constexpr RwInt32 kMaxDynamicShadowResolution = 128;
    constexpr float kMaxVolumetricCloudDistance = 420.0f;

    ConfigEntry* g_pNativeVolumetricClouds = nullptr;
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

    const RwInt32 cappedResolution =
        (resolution > kMaxDynamicShadowResolution)
            ? kMaxDynamicShadowResolution
            : resolution;

    if (cappedResolution != resolution && !g_bLoggedShadowResolutionCap)
    {
        g_bLoggedShadowResolutionCap = true;
        SAVE_LOGI("Dynamic shadow camera resolution capped: %d -> %d",
                  resolution, cappedResolution);
    }

    return SAVE_ShadowCameraCreate(shadowCamera, cappedResolution);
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

    // Limit the native effect's working radius for mobile GPUs.
    float& maxDistance = CClouds::m_fVolumetricCloudMaxDistance;
    if (!std::isfinite(maxDistance) ||
        maxDistance <= 0.0f ||
        maxDistance > kMaxVolumetricCloudDistance)
        maxDistance = kMaxVolumetricCloudDistance;

    CClouds::VolumetricCloudsRender();
}

ON_ALL_MODS_LOAD()
{
    SAVE_LOGI("SAVE 0.1.3-alpha: initializing GTA SA Android 2.00 / ARMv7");

    if (!aml)
    {
        SAVE_LOGE("AML interface unavailable; SAVE cannot initialize");
        return;
    }

    if (cfg)
        g_pNativeVolumetricClouds = cfg->Bind("NativeVolumetricClouds", true);

    // Run after all AML mods have loaded so this check is load-order independent.
    g_bSkyGfxMobileLoaded = aml->HasMod(kSkyGfxMobileGuid);

    if (g_bSkyGfxMobileLoaded)
    {
        SAVE_LOGI("SkyGFX Mobile detected; SAVE TimeCycle and native cloud overrides disabled");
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
        SAVE_LOGI("Native dynamic shadow resolution cap enabled (maximum 128x128)");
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

    if (HOOK(SAVE_CloudsRender, CClouds::Render))
        SAVE_LOGI("Native volumetric cloud pass enabled (420m maximum radius; config: NativeVolumetricClouds)");
    else
        SAVE_LOGE("Failed to hook CClouds::Render; native volumetric clouds disabled");
}
