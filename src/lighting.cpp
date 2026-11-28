#include "lighting.h"

#include <cmath>

#include <aml-psdk/game_sa/other/TimeCycle.h>

namespace
{
    // Keep the changes small and relative to the game's current TimeCycle.
    constexpr float kAmbientMultiplier = 1.10f;
    constexpr float kSolarMultiplier = 1.08f;

    float Enhance(float value, float multiplier)
    {
        return std::isfinite(value) ? value * multiplier : value;
    }
}

void SAVE_ApplyTimeCycleLighting()
{
    CColourSet& colours = CTimeCycle::m_CurrentColours;

    // World ambient light.
    colours.m_fAmbientRed   = Enhance(colours.m_fAmbientRed, kAmbientMultiplier);
    colours.m_fAmbientGreen = Enhance(colours.m_fAmbientGreen, kAmbientMultiplier);
    colours.m_fAmbientBlue  = Enhance(colours.m_fAmbientBlue, kAmbientMultiplier);

    // Ambient light used for objects and peds.
    colours.m_fAmbientRed_Obj   = Enhance(colours.m_fAmbientRed_Obj, kAmbientMultiplier);
    colours.m_fAmbientGreen_Obj = Enhance(colours.m_fAmbientGreen_Obj, kAmbientMultiplier);
    colours.m_fAmbientBlue_Obj  = Enhance(colours.m_fAmbientBlue_Obj, kAmbientMultiplier);

    // On the Android layout this slot is CColourSet::m_fIllumination.
    // SkyGFX Mobile maps the same slot to its directional-light multiplier,
    // which feeds DirectionalLightColourForFrame. Boost the scalar only;
    // preserve GTA's native sun direction and weather/time-cycle calculation.
    colours.m_fIllumination = Enhance(colours.m_fIllumination, kSolarMultiplier);
}
