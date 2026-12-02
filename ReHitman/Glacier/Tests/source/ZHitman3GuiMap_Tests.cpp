#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <type_traits>

// Compile-time contracts only: ZHitman3 has no constructible project factory/ctor.
static_assert(std::is_same_v<decltype(&Hitman::ZHitman3::OnMapOpened),
    void (Hitman::ZHitman3::*)()>);
static_assert(std::is_same_v<decltype(&Hitman::ZHitman3::OnMapClosed),
    void (Hitman::ZHitman3::*)()>);
static_assert(std::is_same_v<decltype(&Hitman::ZHitman3::GetIKBonePos),
    bool (Glacier::ZIKLNKOBJ::*)(int, Glacier::ZVector3&) const>);
static_assert(std::is_same_v<decltype(Hitman::ZHM3Actor::m_iDragBone), int8_t>);
static_assert(sizeof(Hitman::ZHitman3) == 0x1478);
static_assert(sizeof(Hitman::ZHM3Actor) == 0xB60);
static_assert(sizeof(Glacier::ZActor) == 0x900);

RE_VERIFY_OFFSET(Hitman::ZHitman3, m_rDragTarget, 0x3D4);
RE_VERIFY_OFFSET(Hitman::ZHitman3, m_CurrentStatus, 0x3D8);
RE_VERIFY_OFFSET(Hitman::ZHitman3, m_CurrentStatusExtended, 0xB64);
RE_VERIFY_OFFSET(Hitman::ZHitman3, m_fMapClosedTime, 0xF88);
RE_VERIFY_OFFSET(Hitman::ZHitman3, m_ForceFlags, 0x1048);
RE_VERIFY_OFFSET(Hitman::ZHitman3::SForceFlags, m_bForceCrouch, 0);
RE_VERIFY_OFFSET(Hitman::ZHitman3::SForceFlags, m_bDragPosForced, 1);
RE_VERIFY_OFFSET(Hitman::ZHitman3, m_vForceDragpos, 0x142C);
RE_VERIFY_OFFSET(Hitman::ZHM3Actor, m_iDragBone, 0x920);
RE_VERIFY_OFFSET(Glacier::ZActor, m_Mask2, 0x8DC);
RE_VERIFY_OFFSET(Hitman::ZHM3GameData, m_pEventCamera, 0x6974);
