#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Game/CEaseInOut.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/ZUniMemory.h>
#include <type_traits>

namespace Hitman
{
    static_assert(!std::is_abstract_v<ZHitman3ControlMouseStrafe>);
    static_assert(!std::is_abstract_v<ZHitman3ControlMouse>);
    static_assert(!std::is_abstract_v<ZHitman3ControlConsoleStrafe>);
    static_assert(!std::is_abstract_v<ZHitman3ControlConsole>);
    static_assert(!std::is_polymorphic_v<ZHitman3ControlTurnCalcFacingBase>);
    static_assert(!std::has_virtual_destructor_v<ZHitman3ControlBase>);
    static_assert(!std::has_virtual_destructor_v<ZHM3MovementControl>);

    // PC 0x62DE20. Turn input, current control and turn-to-walk angle are not
    // explicitly assigned here; Init selects and activates the current control.
    ZHM3MovementControl::ZHM3MovementControl()
    {
        m_vTurnMultiplier.x = 1.0f;
        m_vTurnMultiplier.y = 1.0f;
        CreateControls();
        m_pTurnEaseInOut = ZUniMemory::New<CEaseInOut>();
        m_pTurnEaseInOut->m_fValueOn = 1.0f;
        m_pTurnEaseInOut->m_fValueOff = 0.05f;
        m_pTurnEaseInOut->m_fDiff = 3.5f;
        m_pTurnEaseInOut->m_fValue = 0.05f;
        m_pTurnEaseInOut->m_bActive = false;
        m_bDisableMovement = false;
        m_bStrafeModeActive = false;
        m_bNoTurnStrafeMode = false;
        m_bForceFaceCamera = false;
        m_fMovementSpeedPrc = 0.0f;
        m_vMoveSpeed = Glacier::ZVector3(0.0f);
    }

    // PC 0x62D4F0 deliberately has no free of m_pControlConsoleStrafe (+0x34).
    // Preserve that native omission rather than silently changing its ownership.
    ZHM3MovementControl::~ZHM3MovementControl()
    {
        ZUniMemory::Delete(static_cast<ZHitman3ControlMouse*>(m_pControlMouse));
        ZUniMemory::Delete(static_cast<ZHitman3ControlMouseStrafe*>(m_pControlMouseStrafe));
        ZUniMemory::Delete(static_cast<ZHitman3ControlConsole*>(m_pControlConsole));
        ZUniMemory::Delete(m_pTurnEaseInOut);
    }

    // PC 0x62D570. These are the native concrete types, not base-class substitutes.
    void ZHM3MovementControl::CreateControls()
    {
        m_pControlMouseStrafe = ZUniMemory::New<ZHitman3ControlMouseStrafe>(this);
        m_pControlMouse = ZUniMemory::New<ZHitman3ControlMouse>(this);
        m_pControlConsoleStrafe = ZUniMemory::New<ZHitman3ControlConsoleStrafe>(this);
        m_pControlConsole = ZUniMemory::New<ZHitman3ControlConsole>(this);
    }

    // PC 0x62C3E0 uses IsSneaking(true), not the inherited virtual IsSneaking().
    double ZHM3MovementControl::GetMovementSpeedPrc() const
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        const uint32_t extended = hitman->m_CurrentStatusExtended;
        const bool sneaking = (extended & 0x80000u) == 0
            && ((hitman->m_CurrentStatus & 0x400u) != 0 || (extended & 0x100000u) != 0);
        if (sneaking && Glacier::ZGEOM::RefToPtr(hitman->m_rNearestFrontEnemy))
            return 1.0;
        if ((hitman->m_CurrentStatus & 0x800u) != 0 || (extended & 0x80000u) != 0)
            return 0.0;
        return m_fMovementSpeedPrc;
    }
}
