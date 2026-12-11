#include "../Source/GainZeroModel.h"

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

    return 0;
}
