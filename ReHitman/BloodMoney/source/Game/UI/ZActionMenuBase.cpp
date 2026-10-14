#include <BloodMoney/Game/UI/ZActionMenuBase.h>

namespace Hitman
{
    void ZActionMenuBase::ClearLastRetrieved()
    {
        // PC 0x669480 deliberately leaves the presentation fields and pExtra unchanged.
        m_LastRetrievedEntry.pAction = nullptr;
        m_LastRetrievedEntry.pActionObject = nullptr;
        m_LastRetrievedEntry.m_eActionType = eNone;
    }
}
