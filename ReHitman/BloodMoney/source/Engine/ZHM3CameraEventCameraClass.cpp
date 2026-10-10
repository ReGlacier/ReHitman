#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>

#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>


namespace Hitman
{
    void ZHM3CameraEventCameraClass::SetPipCamEnabled(bool bEnabled)
    {
        m_bPipCamEnabled = bEnabled;
        Glacier::g_pSysInterface->GetConfiguration()->SetGenericOption("PipCamEnabled", m_bPipCamEnabled);
    }
}
