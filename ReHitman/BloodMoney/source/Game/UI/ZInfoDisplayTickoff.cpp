#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZInfoDisplay::ShowTickoffMark(bool show, float displayTime)
    {
        if (!show)
        {
            m_fTickOffTargetVisibility = m_fTickOffVisibility = 0.0f;
            return;
        }
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(19);
        m_fTickOffDisplayTime = displayTime;
        m_fTickOffTargetVisibility = 1.0f;
        m_fTickOffVisibility = 0.01f;
        m_bTickOffFadingIn = true;
        m_fTickOffShowTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
        ActivateFrameUpdate(false);
    }
}
