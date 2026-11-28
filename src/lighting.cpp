#include "lighting.h"

#include <cmath>

#include <aml-psdk/game_sa/other/TimeCycle.h>

namespace
{
    // Conservative first-pass values. They are multipliers, not fixed colours,
    // so the original TimeCycle/weather/day-night colour changes are preserved.
    constexpr float kAmbientMultiplier = 1.10f;
    constexpr float kSolarMultiplier   = 1.08f;

    float Enhance(float value, float multiplier)
    {
        return std::isfinite(value) ? value * multiplier : value;
    }
}

void SAVE_ApplyTimeCycleLighting()
{
    // CTimeCycle::Update has just recalculated these values from the active
    // hour, weather and interior/exterior state. Modify that frame's native
    // RenderWare lighting inputs instead of replacing the renderer.
    CColourSet& colours = CTimeCycle::m_CurrentColours;

    colours.m_fAmbientRed   = Enhance(colours.m_fAmbientRed,   kAmbientMultiplier);
    colours.m_fAmbientGreen = Enhance(colours.m_fAmbientGreen, kAmbientMultiplier);
    colours.m_fAmbientBlue  = Enhance(colours.m_fAmbientBlue,  kAmbientMultiplier);

    colours.m_fAmbientRed_Obj   = Enhance(colours.m_fAmbientRed_Obj,   kAmbientMultiplier);
    colours.m_fAmbientGreen_Obj = Enhance(colours.m_fAmbientGreen_Obj, kAmbientMultiplier);
    colours.m_fAmbientBlue_Obj  = Enhance(colours.m_fAmbientBlue_Obj,  kAmbientMultiplier);

    // Keep GTA's own m_vecDirnLightToSun direction. Only enhance the native
    // directional/sun colour channels, avoiding a fabricated sun direction.
    colours.m_fDirectionalRed   = Enhance(colours.m_fDirectionalRed,   kSolarMultiplier);
    colours.m_fDirectionalGreen = Enhance(colours.m_fDirectionalGreen, kSolarMultiplier);
    colours.m_fDirectionalBlue  = Enhance(colours.m_fDirectionalBlue,  kSolarMultiplier);
}
