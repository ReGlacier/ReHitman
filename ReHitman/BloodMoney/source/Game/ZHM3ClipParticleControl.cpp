#include <BloodMoney/Game/ZHM3ClipParticleControl.h>

#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Physics/CRigidBody.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    using Glacier::ZAllocMany;

    ZHM3ClipParticleControl::ZHM3ClipParticleControl(const char* name, Glacier::ZBaseGeom* baseGeom)
        : ZAllocMany(name, baseGeom)
        , m_iClipNr(0)
    {
    }

    ZHM3ClipParticleControl::~ZHM3ClipParticleControl() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3ClipParticleControl::GetProperties() const
    {
        return Info;
    }

    uint32_t ZHM3ClipParticleControl::GetObjectId() const
    {
        return m_Id;
    }

    void ZHM3ClipParticleControl::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZHM3ClipParticleControl::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    // PC 0x649D00 -> 0x4257B0 -> 0x4715C0: intentionally no parent ClassInit call.
    void ZHM3ClipParticleControl::ClassInit()
    {
    }

    // PC 0x64CED0. Non-actor owners bypass the in-view and player-distance checks.
    void ZHM3ClipParticleControl::SpawnClipAtMatPosSpeed(
        const Glacier::ZMat3x3& mat,
        const Glacier::ZVector3& pos,
        const Glacier::ZVector3& speed,
        ZHM3ItemWeapon* pWeapon,
        bool bSixShooter)
    {
        if (!pWeapon->IsDerivedFrom<ZHM3ItemWeapon>())
            return;

        Glacier::ZGEOM* pOwner = pWeapon->GetItemOwner();
        if (pOwner == nullptr)
            return;

        if ((Glacier::ZActor::m_Mask & pOwner->GetObjectId()) == Glacier::ZActor::m_Id)
        {
            if ((pOwner->BaseGeom()->m_lControl & Glacier::ZCINVIEW) == 0)
                return;

            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            ZASSERT(pGameData != nullptr);

            Glacier::ZVector3 vPlayerPos;
            Glacier::ZVector3 vOwnerPos;
            pGameData->m_Hitman3->GetRootPoint(vPlayerPos);
            pOwner->GetRootPoint(vOwnerPos);
            if (Glacier::vdist2(vPlayerPos.Get(), vOwnerPos.Get()) > 4000000.0f)
                return;
        }

        auto* pShell = static_cast<Glacier::ZGEOM*>(AllocOne(Glacier::g_pSysInterface->m_pEngineData->m_pRoot, true));
        if (pShell == nullptr)
            return;

        // Reset every sub-geom of the freshly popped casing back to the origin.
        for (Glacier::ZBaseGeom* pBase = static_cast<Glacier::ZGROUP*>(pShell)->m_pGroupFirst;
             pBase != nullptr; pBase = pBase->Next())
        {
            Glacier::ZMat3x3 matReset;
            Glacier::ZVector3 posReset;
            Glacier::mreset(matReset.Get());
            Glacier::vreset(posReset.Get());
            pBase->SetMatPos(matReset.Get(), posReset.Get());
        }

        pShell->SetRootTM(mat, pos);
        pShell->MakeActive();
        pShell->MakeDynamic(true);
        pShell->SetAutoRoomAssign(true);

        auto* pRigidBody = static_cast<CRigidBody*>(pShell->FindEvent(CRigidBody::Name));
        if (pRigidBody == nullptr)
            pRigidBody = static_cast<CRigidBody*>(pShell->AddEvent(CRigidBody::ClassName));

        const Glacier::ZMSGID lSetVelocity = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("SetVelocity", 0, __FILE__, __LINE__);

        // The casing is launched by reporting an old position ahead of the current one: SetVelocity
        // derives its impulse from (m_vOldPos - m_vPos).
        Glacier::SRigidBodyVelocity velocity{};
        velocity.m_mOldMat = mat;
        velocity.m_mMat = mat;
        velocity.m_vOldPos = pos;
        Glacier::vaddscalar(velocity.m_vOldPos.Get(), velocity.m_vOldPos.Get(), speed.Get(), bSixShooter ? 1.3f : 5.0f);
        velocity.m_vPos = pos;
        velocity.m_fTime = 0.1f;

        pShell->SendCommandRecursive(m_msgActivate, nullptr, nullptr);
        pShell->SendCommandRecursive(lSetVelocity, &velocity, nullptr);

        pRigidBody->m_bDoNotAddSoundEvent = true;
    }

    namespace ClipParticleControlProperties
    {
        static Glacier::RTP::ZDataProperty<uint32_t> ClipNr{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3ClipParticleControl, m_iClipNr)};
    }

    STATIC_CLASS_VAR_IMPL(ZHM3ClipParticleControl, const char*, FactoryName, 0, "ZHM3ClipParticleControl");
    STATIC_CLASS_VAR_IMPL(ZHM3ClipParticleControl, Glacier::RTP::ZPropertyInfo, Info, 0x80FC28,
        (Glacier::RTP::ZPropertyInfo{ClipParticleControlProperties::ClipNr, &Glacier::ZAllocMany::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZHM3ClipParticleControl, 0x9B1558, 0x9B155C);
    REGISTER_GLACIER_GEOM_CLASS(ZHM3ClipParticleControl, ZAllocMany,
        ZHM3ClipParticleControl::m_TypeId, 0x9B1980);
}
