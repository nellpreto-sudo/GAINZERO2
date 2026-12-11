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

constexpr const ElementInfo& getElementInfo(ElementId id) noexcept
{
    return elements[static_cast<std::size_t>(id)];
}

// The Kick is the 0 dB reference. Other offsets must come from a verified
// reference table; this function deliberately does not invent defaults.
constexpr float calculateTargetDb(float kickPeakDb,
                                  float elementOffsetDb) noexcept
{
    return kickPeakDb + elementOffsetDb;
}
} // namespace gainzero
