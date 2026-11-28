#include <android/log.h>
#include <mod/amlmod.h>

#include <aml-psdk/game_sa/other/TimeCycle.h>

#include "lighting.h"

#define SAVE_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE", __VA_ARGS__)
#define SAVE_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE", __VA_ARGS__)

MYMOD(net.hesta.san_andreas_vanilla_enhanced, San Andreas Vanilla Enhanced, 0.1.0-alpha, hesta-lang)

DECL_HOOKv(SAVE_TimeCycleUpdate);

void HookOf_SAVE_TimeCycleUpdate()
{
    if (SAVE_TimeCycleUpdate)
        SAVE_TimeCycleUpdate();

    SAVE_ApplyTimeCycleLighting();
}

ON_MOD_LOAD()
{
    SAVE_LOGI("SAVE 0.1.0-alpha loading for GTA SA Android 2.00 / ARMv7");

    if (!aml)
    {
        SAVE_LOGE("AML interface is unavailable; lighting hook was not installed");
        return;
    }

    if (!CTimeCycle::Update)
    {
        SAVE_LOGE("CTimeCycle::Update symbol was not found; lighting hook was not installed");
        return;
    }

    HOOK(SAVE_TimeCycleUpdate, CTimeCycle::Update);

    if (!SAVE_TimeCycleUpdate)
    {
        SAVE_LOGE("Failed to install CTimeCycle::Update hook");
        return;
    }

    SAVE_LOGI("TimeCycle hook installed; native ambient and solar lighting enhancement enabled");
}
