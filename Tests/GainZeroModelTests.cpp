#include "../Source/GainZeroModel.h"
#include "../Source/GainZeroEngine.h"

#include <cassert>
#include <cmath>

int main()
{
    using namespace gainzero;

    static_assert(elementCount == 10, "Unexpected element count");
    static_assert(getElementInfo(ElementId::Kick).id == ElementId::Kick,
                  "Kick must be the reference element");

    assert(getElementInfo(ElementId::LeadVocal).name[0] == 'L');
    assert(std::fabs(calculateTargetDb(-6.0f, -4.0f) - (-10.0f)) < 0.0001f);
    assert(std::fabs(calculateTargetDb(-12.0f, 3.0f) - (-9.0f)) < 0.0001f);
    assert(std::fabs(calculateTargetDb(-8.0f, 0.0f) - (-8.0f)) < 0.0001f);

    assert(std::fabs(peakToDbfs(1.0f)) < 0.0001f);
    assert(std::fabs(peakToDbfs(0.5f) - (-6.0206f)) < 0.01f);
    assert(std::fabs(dbfsToLinear(-6.0206f) - 0.5f) < 0.001f);
    assert(peakToDbfs(0.0f) == -100.0f);

    auto& bus = ReferenceBus::instance();
    float reference = 0.0f;
    assert(!bus.readKickPeak(15, reference));
    bus.publishKickPeak(15, 0.75f);
    assert(bus.readKickPeak(15, reference));
    assert(std::fabs(reference - 0.75f) < 0.0001f);
    bus.publishKickPeak(15, 2.0f);
    assert(bus.readKickPeak(15, reference));
    assert(std::fabs(reference - 1.0f) < 0.0001f);

    return 0;
}
