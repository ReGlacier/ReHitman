#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>

namespace Hitman
{
    class ZReplayBriefing : public Glacier::ZNavigator
    {
    public:
        ZReplayBriefing();
        void Click(Glacier::eZWUserEvents event, int subId, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZReplayBriefing, 0x98);
}
