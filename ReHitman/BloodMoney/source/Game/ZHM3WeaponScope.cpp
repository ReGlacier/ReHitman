#include <BloodMoney/Game/ZHM3WeaponScope.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC producer 0x64AEE0 constructs the event and clears all four pointers.
    ZHM3WeaponScope::ZHM3WeaponScope()
        : m_pScopeOverlay(nullptr)
        , m_pUpgradeScopeOverlay1(nullptr)
        , m_pUpgradeScopeOverlay2(nullptr)
        , m_pRedDotSightScopeOverlay(nullptr)
    {
    }

    ZHM3WeaponScope::~ZHM3WeaponScope() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3WeaponScope::GetProperties() const
    {
        return Info;
    }

    void ZHM3WeaponScope::GetOverlayReference(Glacier::ZGEOMREF&)
    {
        ZASSERT(false);
    }

    // PC 0x6A0C50 / 0x6A0CA0 / 0x6A0CF0 / 0x6A0D40.
    void ZHM3WeaponScope::SetScopeOverlay(const Glacier::ZGEOMREF& value)
    {
        m_pScopeOverlay = Glacier::geom_cast<Glacier::ZGROUP>(Glacier::ZGEOM::RefToPtr(value.GetRef()));
    }

    void ZHM3WeaponScope::SetUpgradeScopeOverlay1(const Glacier::ZGEOMREF& value)
    {
        m_pUpgradeScopeOverlay1 = Glacier::geom_cast<Glacier::ZGROUP>(Glacier::ZGEOM::RefToPtr(value.GetRef()));
    }

    void ZHM3WeaponScope::SetUpgradeScopeOverlay2(const Glacier::ZGEOMREF& value)
    {
        m_pUpgradeScopeOverlay2 = Glacier::geom_cast<Glacier::ZGROUP>(Glacier::ZGEOM::RefToPtr(value.GetRef()));
    }

    void ZHM3WeaponScope::SetRedDotSightScopeOverlay(const Glacier::ZGEOMREF& value)
    {
        m_pRedDotSightScopeOverlay = Glacier::geom_cast<Glacier::ZGROUP>(Glacier::ZGEOM::RefToPtr(value.GetRef()));
    }

    namespace WeaponScopeProperties
    {
        using namespace Glacier::RTP;
        // PC nodes have null names, filter 1, and virtual ZGEOMREF accessors.
        static ZVirtualProperty<Glacier::ZGEOMREF> RedDotSight{
            {nullptr, nullptr, 1}, &VirtualTables::Virtual_ZGEOMREF,
            &ZHM3WeaponScope::GetOverlayReference, &ZHM3WeaponScope::SetRedDotSightScopeOverlay};
        static ZVirtualProperty<Glacier::ZGEOMREF> Upgrade2{
            {RedDotSight, nullptr, 1}, &VirtualTables::Virtual_ZGEOMREF,
            &ZHM3WeaponScope::GetOverlayReference, &ZHM3WeaponScope::SetUpgradeScopeOverlay2};
        static ZVirtualProperty<Glacier::ZGEOMREF> Upgrade1{
            {Upgrade2, nullptr, 1}, &VirtualTables::Virtual_ZGEOMREF,
            &ZHM3WeaponScope::GetOverlayReference, &ZHM3WeaponScope::SetUpgradeScopeOverlay1};
        static ZVirtualProperty<Glacier::ZGEOMREF> Scope{
            {Upgrade1, nullptr, 1}, &VirtualTables::Virtual_ZGEOMREF,
            &ZHM3WeaponScope::GetOverlayReference, &ZHM3WeaponScope::SetScopeOverlay};
    }

    // PC 0x746BC0: ZGEOM_ZHM3WeaponScope / ZHM3WeaponScope, size 0x40.
    DEFINE_ROUT_CLASS_NAMED(ZHM3WeaponScope, ZGEOM, ZHM3WeaponScope, 32, 0,
        0x80FC34, WeaponScopeProperties::Scope, Glacier::ZEventBase, nullptr);
}
