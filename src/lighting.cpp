#include "lighting.h"

#include <cmath>

#include <aml-psdk/game_sa/other/TimeCycle.h>

namespace
{
    // Restrained native ambient enhancement. This does not alter the sun vector,
    // directional light state, weather tables, or SkyGFX's rendering pipeline.
    constexpr float kAmbientMultiplier = 1.10f;

    float EnhanceAmbient(float value)
    {
        return std::isfinite(value) ? value * kAmbientMultiplier : value;
    }
}

void SAVE_ApplyTimeCycleLighting()
{
    CColourSet& colours = CTimeCycle::m_CurrentColours;

    // World ambient light.
    colours.m_fAmbientRed   = EnhanceAmbient(colours.m_fAmbientRed);
    colours.m_fAmbientGreen = EnhanceAmbient(colours.m_fAmbientGreen);
    colours.m_fAmbientBlue  = EnhanceAmbient(colours.m_fAmbientBlue);

    // Ambient light for objects / peds.
    colours.m_fAmbientRed_Obj   = EnhanceAmbient(colours.m_fAmbientRed_Obj);
    colours.m_fAmbientGreen_Obj = EnhanceAmbient(colours.m_fAmbientGreen_Obj);
    colours.m_fAmbientBlue_Obj  = EnhanceAmbient(colours.m_fAmbientBlue_Obj);
}
