#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3MovementPrimaryMove.h>
#include <BloodMoney/Game/ZHM3MovementGuide.h>
#include <BloodMoney/Game/ZHM3MovementFall.h>
#include <BloodMoney/Game/ZHM3MovementStates.h>
#include <BloodMoney/Game/ZHM3MovementClimbWall.h>
#include <BloodMoney/Game/ZHM3MovementClimbBox.h>
#include <BloodMoney/Game/ZHM3MovementClimbThroughWindow.h>
#include <BloodMoney/Game/ZHM3MovementClimbLadder.h>
#include <BloodMoney/Game/ZHM3MovementClimbDrainPipe.h>
#include <BloodMoney/Game/ZHM3MovementObstacle.h>
#include <BloodMoney/Game/ZHM3MovementJumpBalcony.h>
#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/ZHM3MovementOnTable.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    // PC slot 390, 0x7914A4 -> 0x5F1D80. ZPlayer::CreateMovements calls this virtually.
    Glacier::ZMovementBase* ZHitman3::CreateMovementBaseMove()
    {
        return ZUniMemory::New<ZHM3MovementPrimaryMove>(this, 3);
    }

    // PC slot 392, 0x7914AC -> 0x5F1DF0: native 0x534-byte type-5 guide.
    Glacier::ZMovementBase* ZHitman3::CreateMovementGuide()
    {
        return ZUniMemory::New<ZHM3MovementGuide>(this, 5);
    }

    // PC 0x5F18C0. Preserve registration order; VerticalLine is never allocated.
    void ZHitman3::CreateMovements()
    {
        Glacier::ZPlayer::CreateMovements();
        RegisterMovement(ZUniMemory::New<ZHM3MovementFall>(this, Glacier::HM3MC_FALL));
        m_pMovementGuideToMatPos = ZUniMemory::New<ZHM3MovementGuideToMatPos>(this, Glacier::HM3MC_GUIDEMATPOS);
        RegisterMovement(m_pMovementGuideToMatPos);
        RegisterMovement(ZUniMemory::New<ZHM3MovementHumanShield>(this, Glacier::HM3MC_HUMANSHIELD));
        RegisterMovement(ZUniMemory::New<ZHM3MovementClimbWall>(this, Glacier::HM3MC_CLIMBWALL));
        RegisterMovement(ZUniMemory::New<ZHM3MovementHugWall>(this, Glacier::HM3MC_WALLHUG));
        RegisterMovement(ZUniMemory::New<ZHM3MovementClimbBox>(this, Glacier::HM3MC_CLIMBONTO));
        RegisterMovement(ZUniMemory::New<ZHM3MovementPassObstacle>(this, Glacier::HM3MC_PASSOBSTACLE));
        RegisterMovement(ZUniMemory::New<ZHM3MovementClimbThroughWindow>(this, Glacier::HM3MC_CLIMBWINDOW));
        RegisterMovement(ZUniMemory::New<ZHM3MovementScaleWall>(this, Glacier::HM3MC_PULLUPONTOWALL));
        RegisterMovement(ZUniMemory::New<ZHM3MovementClimbLadder>(this, Glacier::HM3MC_CLIMBLADDER));
        RegisterMovement(ZUniMemory::New<ZHM3MovementClimbDrainPipe>(this, Glacier::HM3MC_CLIMBDRAINPIPE));
        RegisterMovement(ZUniMemory::New<ZHM3MovementJumpBalcony>(this, Glacier::HM3MC_JUMPBALCONY));
        RegisterMovement(ZUniMemory::New<ZHM3MovementDead>(this, Glacier::HM3MC_DEAD));
        RegisterMovement(ZUniMemory::New<ZHM3MovementKillTargetAnimLineup>(this, Glacier::HM3MC_KILLTARGETLINEUP));
        RegisterMovement(ZUniMemory::New<ZHM3MovementCutsequence>(this, Glacier::HM3MC_CUTSEQUENCE));
        RegisterMovement(ZUniMemory::New<ZHM3MovementDialog>(this, Glacier::HM3MC_DIALOG));
        RegisterMovement(ZUniMemory::New<ZHM3MovementOnTable>(this, Glacier::HM3MC_M13TABLE));
    }
}
