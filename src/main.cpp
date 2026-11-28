#include <android/log.h>
#include <mod/amlmod.h>

#include <aml-psdk/game_sa/other/TimeCycle.h>

#include "lighting.h"

#define SAVE_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE", __VA_ARGS__)
#define SAVE_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE", __VA_ARGS__)

MYMOD(net.hesta.san_andreas_vanilla_enhanced, San Andreas Vanilla Enhanced, 0.1.1-alpha, hesta-lang)
NEEDGAME(com.rockstargames.gtasa)

DECL_HOOKv(SAVE_TimeCycleUpdate);

namespace
{
    // SkyGFX Mobile owns its PS2-style TimeCycle, shading and colour pipeline.
    // SAVE must not stack a second lighting correction on top of it.
    constexpr const char* kSkyGfxMobileGuid = "net.tofw.rusjj.gtasa.skygfx";
    bool g_bSkyGfxMobileLoaded = false;
}

void HookOf_SAVE_TimeCycleUpdate()
{
    if (SAVE_TimeCycleUpdate)
        SAVE_TimeCycleUpdate();

    if (!g_bSkyGfxMobileLoaded)
        SAVE_ApplyTimeCycleLighting();
}

ON_ALL_MODS_LOAD()
{
    SAVE_LOGI("SAVE 0.1.1-alpha: checking GTA SA Android 2.00 / ARMv7 compatibility");

    if (!aml)
    {
        SAVE_LOGE("AML interface unavailable; SAVE cannot initialize");
        return;
    }

    // Run after mod loading so this check does not depend on mod load order.
    g_bSkyGfxMobileLoaded = aml->HasMod(kSkyGfxMobileGuid);

    if (g_bSkyGfxMobileLoaded)
    {
        SAVE_LOGI("SkyGFX Mobile detected; SAVE TimeCycle override disabled to preserve the PS2 pipeline");
        return;
    }

    if (!CTimeCycle::Update)
    {
        SAVE_LOGE("CTimeCycle::Update symbol unavailable; native ambient enhancement disabled");
        return;
    }

    HOOK(SAVE_TimeCycleUpdate, CTimeCycle::Update);

    if (!SAVE_TimeCycleUpdate)
    {
        SAVE_LOGE("Failed to install CTimeCycle::Update hook");
        return;
    }

    SAVE_LOGI("Native ambient enhancement enabled; no solar multiplier is applied in this alpha");
}
