#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    // PC 0x516060. Required before sampling the human-shield victim's frame animation.
    void ZLNKOBJ::ResetFrameAnims()
    {
        m_Model->PostAnim(g_pSysInterface->DeltaFrameTime);
        m_FramesReset = true;
    }
}
