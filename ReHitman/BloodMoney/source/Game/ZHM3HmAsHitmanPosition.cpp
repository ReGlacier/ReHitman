#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZGameData.h>

namespace Hitman::HmAsDetail
{
    // Keep the existing duplicate SAccessoryGeom declarations out of one translation unit.
    // PC 0x5D0A70 obtains this object from game data +0xA40.
    void GetHitmanWorldPosition(Glacier::ZVector3& position)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->GetWorldPosition(position);
    }
}
