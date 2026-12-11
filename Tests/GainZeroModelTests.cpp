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
    static_assert(getTargetOffsetDb(ElementId::Kick) == 0.0f,
                  "Kick must remain the zero-offset reference");
    static_assert(getTargetOffsetDb(ElementId::Bass808) == -3.0f,
                  "Factory 808 offset changed unexpectedly");

    assert(getElementInfo(ElementId::LeadVocal).name[0] == 'L');
    assert(std::fabs(calculateTargetDb(-6.0f, -4.0f) - (-10.0f)) < 0.0001f);
    assert(std::fabs(calculateTargetDb(-12.0f, 3.0f) - (-9.0f)) < 0.0001f);
    assert(std::fabs(calculateTargetDb(-8.0f, 0.0f) - (-8.0f)) < 0.0001f);

    assert(std::fabs(peakToDbfs(1.0f)) < 0.0001f);
    assert(std::fabs(peakToDbfs(0.5f) - (-6.0206f)) < 0.01f);
    assert(std::fabs(dbfsToLinear(-6.0206f) - 0.5f) < 0.001f);
    assert(peakToDbfs(0.0f) == -100.0f);
    assert(std::fabs(peakToDbfs(2.0f) - 6.0206f) < 0.01f);

    auto& bus = ReferenceBus::instance();
    auto snapshot = bus.readElementPeak(RegistryMode::Manual, 15, 0);
    assert(!snapshot.available);

    bus.publishElementPeak(RegistryMode::Manual, 15, 0, 0.75f);
    snapshot = bus.readElementPeak(RegistryMode::Manual, 15, 0);
    assert(snapshot.available);
    assert(snapshot.sequence > 0);
    assert(std::fabs(snapshot.linearPeak - 0.75f) < 0.0001f);

    bus.publishElementPeak(RegistryMode::Manual, 15, 0, 2.0f);
    snapshot = bus.readElementPeak(RegistryMode::Manual, 15, 0);
    assert(std::fabs(snapshot.linearPeak - 2.0f) < 0.0001f);

    // Mode namespaces are isolated.
    assert(!bus.readElementPeak(RegistryMode::Sidechain, 15, 0).available);

    bus.publishElementPeak(RegistryMode::Sidechain, 15, 0, 0.25f);
    const auto sidechainElement =
        bus.readElementPeak(RegistryMode::Sidechain, 15, 0);
    assert(sidechainElement.available);
    assert(std::fabs(sidechainElement.linearPeak - 0.25f) < 0.0001f);

    assert(!bus.readSidechainReference(15, 0).available);
    bus.publishSidechainReference(15, 0, 0.5f);
    const auto sidechainReference = bus.readSidechainReference(15, 0);
    assert(sidechainReference.available);
    assert(std::fabs(sidechainReference.linearPeak - 0.5f) < 0.0001f);

    return 0;
}
