#pragma once

#include <array>
#include <cstddef>

namespace gainzero
{
enum class ElementId : std::size_t
{
    Kick = 0,
    Bass808,
    SnareClap,
    HiHat,
    OpenHatPerc,
    LeadVocal,
    BackingVocals,
    Adlibs,
    KeysMelody,
    PadsFx,
    Count
};

struct ElementInfo
{
    ElementId id;
    const char* name;
    const char* group;
};

inline constexpr std::size_t elementCount =
    static_cast<std::size_t>(ElementId::Count);

inline constexpr std::array<ElementInfo, elementCount> elements {{
    { ElementId::Kick,          "Kick",             "Drums" },
    { ElementId::Bass808,       "808 / Bass",       "Low End" },
    { ElementId::SnareClap,     "Snare / Clap",     "Drums" },
    { ElementId::HiHat,         "Hi-hat",           "Drums" },
    { ElementId::OpenHatPerc,   "Open Hat / Perc",  "Drums" },
    { ElementId::LeadVocal,     "Lead Vocal",       "Vocals" },
    { ElementId::BackingVocals, "Backing Vocals",   "Vocals" },
    { ElementId::Adlibs,        "Ad-libs",          "Vocals" },
    { ElementId::KeysMelody,    "Keys / Melody",    "Music" },
    { ElementId::PadsFx,        "Pads / FX",        "Music" }
}};

// Fixed factory starting profile for Trap / Hip-Hop. Values are relative to
// the Kick peak. These are practical starting points, not claimed to be the
// proprietary Freakaholics table. They can be replaced when that exact table
// is supplied and verified.
inline constexpr std::array<float, elementCount> trapHipHopOffsetsDb {{
     0.0f,  // Kick
    -3.0f,  // 808 / Bass
    -1.0f,  // Snare / Clap
    -8.0f,  // Hi-hat
   -10.0f,  // Open Hat / Perc
     4.0f,  // Lead Vocal
    -7.0f,  // Backing Vocals
    -4.0f,  // Ad-libs
    -3.0f,  // Keys / Melody
   -11.0f   // Pads / FX
}};

constexpr const ElementInfo& getElementInfo(ElementId id) noexcept
{
    return elements[static_cast<std::size_t>(id)];
}

constexpr float getTargetOffsetDb(ElementId id) noexcept
{
    const auto index = static_cast<std::size_t>(id);
    return index < elementCount ? trapHipHopOffsetsDb[index] : 0.0f;
}

constexpr float calculateTargetDb(float referencePeakDb,
                                  float elementOffsetDb) noexcept
{
    return referencePeakDb + elementOffsetDb;
}
} // namespace gainzero
