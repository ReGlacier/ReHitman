#pragma once

#include <BloodMoney/Game/UI/Elements/ZHM3NextPrev.h>

namespace Hitman
{
    class ZHM3TrainingPrev : public ZHM3NextPrev
    {
    public:
        ZHM3TrainingPrev();
        void Update(bool active) override;
        void Click(Glacier::eZWUserEvents event, int id, Glacier::ZXMLGUISystem* system) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
    };
    RE_VERIFY_SIZE(ZHM3TrainingPrev, 0x9C);
}
