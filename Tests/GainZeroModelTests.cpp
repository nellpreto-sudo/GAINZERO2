#include "../Source/GainZeroModel.h"
#include "../Source/GainZeroEngine.h"

#include <cmath>
#include <limits>

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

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

    CHECK(getElementInfo(ElementId::LeadVocal).name[0] == 'L');
    CHECK(std::fabs(calculateTargetDb(-6.0f, -4.0f) - (-10.0f)) < 0.0001f);
    CHECK(std::fabs(calculateTargetDb(-12.0f, 3.0f) - (-9.0f)) < 0.0001f);
    CHECK(std::fabs(calculateTargetDb(-8.0f, 0.0f) - (-8.0f)) < 0.0001f);

    CHECK(std::fabs(peakToDbfs(1.0f)) < 0.0001f);
    CHECK(std::fabs(peakToDbfs(0.5f) - (-6.0206f)) < 0.01f);
    CHECK(std::fabs(dbfsToLinear(-6.0206f) - 0.5f) < 0.001f);
    CHECK(peakToDbfs(0.0f) == -100.0f);
    CHECK(std::fabs(peakToDbfs(2.0f) - 6.0206f) < 0.01f);

    auto& bus = ReferenceBus::instance();
    auto snapshot = bus.readElementPeak(RegistryMode::Manual, 15, 0);
    CHECK(!snapshot.available);

    bus.publishElementPeak(RegistryMode::Manual, 15, 0, 0.75f);
    snapshot = bus.readElementPeak(RegistryMode::Manual, 15, 0);
    CHECK(snapshot.available);
    CHECK(snapshot.sequence > 0);
    CHECK(std::fabs(snapshot.linearPeak - 0.75f) < 0.0001f);

    const auto firstSequence = snapshot.sequence;
    bus.publishElementPeak(RegistryMode::Manual, 15, 0, 2.0f);
    snapshot = bus.readElementPeak(RegistryMode::Manual, 15, 0);
    CHECK(snapshot.sequence > firstSequence);
    CHECK(std::fabs(snapshot.linearPeak - 2.0f) < 0.0001f);
    CHECK(!bus.readElementPeak(RegistryMode::Manual, 14, 0).available);
    CHECK(!bus.readElementPeak(RegistryMode::Manual, 16, 0).available);

    bus.publishElementPeak(RegistryMode::Manual, 15, 1,
                           std::numeric_limits<float>::quiet_NaN());
    const auto sanitised = bus.readElementPeak(RegistryMode::Manual, 15, 1);
    CHECK(sanitised.available);
    CHECK(sanitised.linearPeak == 0.0f);

    // Mode namespaces are isolated.
    CHECK(!bus.readElementPeak(RegistryMode::Sidechain, 15, 0).available);

    bus.publishElementPeak(RegistryMode::Sidechain, 15, 0, 0.25f);
    const auto sidechainElement =
        bus.readElementPeak(RegistryMode::Sidechain, 15, 0);
    CHECK(sidechainElement.available);
    CHECK(std::fabs(sidechainElement.linearPeak - 0.25f) < 0.0001f);

    CHECK(!bus.readSidechainReference(15, 0).available);
    bus.publishSidechainReference(15, 0, 0.5f);
    const auto sidechainReference = bus.readSidechainReference(15, 0);
    CHECK(sidechainReference.available);
    CHECK(std::fabs(sidechainReference.linearPeak - 0.5f) < 0.0001f);

    return 0;
}
