#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>

#include <BloodMoney/Background/ZHFlow.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateBomb.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/SExplosionInfo.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>

#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstdlib>
#include <cstring>


namespace
{
    // The PC sorter (sub_64AB20, PC 0x64AB20) is a plain qsort callback that reads the blast
    // center from file-scope storage (iObjectIdx / flt_9B1564 / flt_9B1568 on the PC build);
    // mirror that here.
    Glacier::ZVector3 g_vExplosionCenter;

    // PC cstrcmp (0x438F70) searches for a case-insensitive substring, not equality.
    bool ContainsName(const char* pName, const char* pPart)
    {
        const size_t length = std::strlen(pPart);
        for (; *pName; ++pName)
            if (_strnicmp(pName, pPart, length) == 0)
                return true;
        return false;
    }

    int CompareExplosionTargets(const void* pLhs, const void* pRhs)
    {
        const Glacier::ZBaseGeom* pLeft = *static_cast<Glacier::ZBaseGeom* const*>(pLhs);
        const Glacier::ZBaseGeom* pRight = *static_cast<Glacier::ZBaseGeom* const*>(pRhs);

        Glacier::ZVector3 vLeft(pLeft->m_vCen);
        Glacier::ZVector3 vRight(pRight->m_vCen);
        pLeft->GetRootPoint(vLeft);
        pRight->GetRootPoint(vRight);

        vLeft -= g_vExplosionCenter;
        vRight -= g_vExplosionCenter;

        const double fLeft = std::sqrt(static_cast<double>(vLeft.x) * vLeft.x +
            static_cast<double>(vLeft.y) * vLeft.y + static_cast<double>(vLeft.z) * vLeft.z);
        const double fRight = std::sqrt(static_cast<double>(vRight.x) * vRight.x +
            static_cast<double>(vRight.y) * vRight.y + static_cast<double>(vRight.z) * vRight.z);

        if (fLeft >= fRight)
            return fLeft > fRight;

        return -1;
    }
}

namespace Hitman
{
    // PC 0x6506E0. Forward to the weapon ctor, then clear the explosion state and construct
    // the (empty) room-shatter list.
    ZHM3ItemBomb::ZHM3ItemBomb(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZHM3ItemWeapon(psName, pBaseGeom)
        , m_bExploded(false)
        , m_bExploding(false)
        , m_bTimerActivated(false)
        , m_ttTimeToExplode(0)
        , m_Lines()
        , m_nTopEvCamId(0)
        , m_ttTopViewCamStartTime(0)
    {
    }

    // PC 0x64AA20; slot 0's deleting wrapper is 0x64CC70.
    ZHM3ItemBomb::~ZHM3ItemBomb() = default;

    // PC 0x64AAA0, slot 82. The qualified base initialization is a no-op on PC.
    void ZHM3ItemBomb::ClassInit()
    {
        Glacier::ZGEOM::ClassInit();
        EnableClassCall(32);
        EnableClassCall(16);
    }


    // PC 0x64AAD0, slot 151. Set state before the weapon call in the hidden branch.
    bool ZHM3ItemBomb::SetState(Glacier::ITEMSTATE state, Glacier::CCom* pCom)
    {
        m_baseGeom->Hide(state == Glacier::IS_HIDE);
        if (state == Glacier::IS_HIDE)
            m_lCurrentState = Glacier::IS_HIDE;
        return Glacier::ZItemWeapon::SetState(state, pCom);
    }

    // PC 0x650760, slot 89. IDA labels this address ClassFrameUpdate incorrectly.
    int32_t ZHM3ItemBomb::ClassCommand(Glacier::ZMSGID msg, void* pData)
    {
        ZASSERT(m_msgHM3ExplodeBomb.m_MessageID != 0);
        if (msg == static_cast<Glacier::ZMSGID>(m_msgHM3ExplodeBomb))
        {
            if (!m_bExploded && !m_bTimerActivated)
            {
                m_bTimerActivated = true;
                m_ttTimeToExplode.secs = Glacier::g_pSysInterface->FrameTime.secs -
                    static_cast<int32_t>(GetHM3ItemTemplateBomb()->m_fExplodeTimer * -1024.0);
                EnablePickup(false);

                Glacier::ZGEOM* pOwner = GetItemOwner();
                if (pOwner != nullptr && pOwner->IsDerivedFrom<ZHM3ItemContainer>())
                    pOwner = static_cast<ZHM3ItemContainer*>(pOwner)->GetItemOwner();

                auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                if (pOwner != nullptr && pOwner->IsDerivedFrom<Glacier::ZLNKOBJ>())
                {
                    m_nTopEvCamId = pGameData->m_pEventCamera->PushEvent(
                        pOwner, eEventCamera_Follow, nullptr, nullptr, nullptr, eViewPosition_Default);
                    m_ttTopViewCamStartTime = Glacier::g_pSysInterface->FrameTime;
                }
                else
                {
                    Glacier::ZGEOM* pCameraTarget = GetItemOwner();
                    if (pCameraTarget == nullptr)
                        pCameraTarget = this;
                    pGameData->m_pEventCamera->PushEvent(
                        pCameraTarget, eEventCamera_TimedFollow, nullptr, nullptr, nullptr, eViewPosition_Default);
                }
            }
        }
        else
        {
            ZASSERT(m_msgHM3ExplodeBombNoDelay.m_MessageID != 0);
            bool explodeNow = msg == static_cast<Glacier::ZMSGID>(m_msgHM3ExplodeBombNoDelay);
            if (!explodeNow)
            {
                ZASSERT(m_msgProjectileHit.m_MessageID != 0);
                explodeNow = msg == static_cast<Glacier::ZMSGID>(m_msgProjectileHit);
            }
            if (explodeNow && !m_bExploded)
            {
                ZASSERT(m_msgProjectileHit.m_MessageID != 0);
                if (msg == static_cast<Glacier::ZMSGID>(m_msgProjectileHit))
                {
                    auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                    ZHM3ItemBomb* pBomb = this;
                    const int32_t index = pGameData->m_Hitman3->m_PlantedBombs.Find(&pBomb);
                    if (index >= 0)
                        pGameData->m_Hitman3->m_PlantedBombs.Remove(static_cast<uint32_t>(index));
                }

                m_bExploded = true;
                const Glacier::ZMSGID message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                    "RemoveTriggerLine", 0, __FILE__, __LINE__);
                SendCommand(message, nullptr, nullptr);
                Explode();
                if (m_pPlaceBombActionGeom != nullptr)
                {
                    ZASSERT(m_msgHM3ExplodeBomb.m_MessageID != 0);
                    m_pPlaceBombActionGeom->SendCommand(
                        static_cast<Glacier::ZMSGID>(m_msgHM3ExplodeBomb), nullptr, nullptr);
                }
            }
        }
        return ZHM3ItemWeapon::ClassCommand(msg, pData);
    }

    // PC 0x64B400 (also inlined by Explode and ActivateEffect).
    ZHM3ItemTemplateBomb* ZHM3ItemBomb::GetHM3ItemTemplateBomb() const
    {
        Glacier::ZItemTemplate* pTemplate = const_cast<ZHM3ItemBomb*>(this)->GetItemTemplate();
        ZASSERT(pTemplate != nullptr);
        ZASSERT(pTemplate->IsDerivedFrom<ZHM3ItemTemplateBomb>());
        return static_cast<ZHM3ItemTemplateBomb*>(pTemplate);
    }

    // PC 0x651260, slot 87. IDA labels this address ClassCommand incorrectly.
    void ZHM3ItemBomb::ClassFrameUpdate()
    {
        if (m_bTimerActivated && !m_bExploding && !m_bExploded &&
            Glacier::g_pSysInterface->FrameTime > m_ttTimeToExplode)
        {
            Glacier::ZGEOM* pOwner = GetItemOwner();
            if (pOwner != nullptr)
            {
                if (pOwner->IsDerivedFrom<ZHM3ItemContainer>())
                {
                    auto* pContainer = static_cast<ZHM3ItemContainer*>(pOwner);
                    pContainer->Hide(true);
                    pContainer->EnablePickup(false);
                    Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableItem(pContainer);
                    pContainer->RemoveItem(GetRef());
                }
                else if (pOwner->IsDerivedFrom<ZHM3Actor>())
                {
                    auto* pActor = static_cast<ZHM3Actor*>(pOwner);
                    if (pActor->GetLHandItem() != this && pActor->GetRHandItem() != this)
                    {
                        SetItemOwner(0, nullptr, true, true);
                        Glacier::ZMat3x3 mat;
                        Glacier::ZVector3 pos;
                        pActor->GetRootTM(mat, pos);
                        SetRootTM(mat, pos);
                    }
                }
            }

            const Glacier::ZMSGID message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "RemoveTriggerLine", 0, __FILE__, __LINE__);
            SendCommand(message, nullptr, nullptr);
            Explode();
            if (m_pPlaceBombActionGeom != nullptr)
            {
                ZASSERT(m_msgHM3ExplodeBomb.m_MessageID != 0);
                m_pPlaceBombActionGeom->SendCommand(
                    static_cast<Glacier::ZMSGID>(m_msgHM3ExplodeBomb), nullptr, nullptr);
            }
        }

        if (m_bExploding)
            UpdateExplosion();

        if (m_nTopEvCamId != 0 &&
            Glacier::g_pSysInterface->FrameTime.secs > m_ttTopViewCamStartTime.secs + 4096)
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            pGameData->m_pEventCamera->PopEventById(static_cast<int32_t>(m_nTopEvCamId));
            m_nTopEvCamId = 0;
        }
    }

    // vtbl slot 12 (RTTI)  PC 0x64AA80
    const Glacier::RTP::ZPropertyInfo& ZHM3ItemBomb::GetProperties() const
    {
        return ZHM3ItemBomb::Info;
    }

    // vtbl slot 13 (RTTI)  PC 0x64B3D0
    uint32_t ZHM3ItemBomb::GetObjectId() const
    {
        return ZHM3ItemBomb::m_Id;
    }

    // vtbl slot 14 (RTTI)  PC 0x64B3E0
    void ZHM3ItemBomb::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZHM3ItemBomb::m_Id;
        mask = ZHM3ItemBomb::m_Mask;
    }

    // vtbl slot 15 (RTTI)  PC 0x64AA90 -> &ZHM3ItemBomb::m_OldClassInfo
    Glacier::ZGEOMCLASSINFO* ZHM3ItemBomb::GetOldClassInfo() const
    {
        return ZHM3ItemBomb::m_OldClassInfo;
    }

    // PC 0x009B1A08 / 0x009B1A14, constructed by sub_746B60 / sub_746B80.
    STATIC_CLASS_VAR_IMPL(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgGetRoomShatterList, 0x009B1A08, { "GetRoomShatterList" });
    STATIC_CLASS_VAR_IMPL(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgGetRoomShotActivateList, 0x009B1A14, { "GetRoomShotActivateList" });
    STATIC_CLASS_VAR_IMPL(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgProjectileHit, 0x009B19CC, { "ProjectileHit" });
    STATIC_CLASS_VAR_IMPL(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgHM3ExplodeBomb, 0x009B19D8, { "HM3ExplodeBomb" });
    STATIC_CLASS_VAR_IMPL(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgHM3ExplodeBombNoDelay, 0x009B19E4, { "HM3ExplodeBombNoDelay" });
    STATIC_CLASS_VAR_IMPL(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgExplodeBomb, 0x009B19F0, { "ExplodeBomb" });
    STATIC_CLASS_VAR_IMPL(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgExplosionSplash, 0x009B1A20, { "ExplosionSplash" });

    // PC 0x64F810
    void ZHM3ItemBomb::Explode()
    {
        EnablePickup(false);
        Hide(true);

        if (m_bVisibleToNPCs)
            Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableItem(this);

        m_bExploded = true;
        m_bExploding = true;
        m_bTimerActivated = false;

        const float fRange = GetHM3ItemTemplateBomb()->m_fMaxRange;

        m_iTargetCheck = 0;

        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetMainItemRootTM(mat.data, pos.Get());
        Glacier::mreset(mat.data);

        // The query box is lifted by 20% of the blast radius and spans {range, 0.7*range, range}.
        const double lift = fRange * 0.2;
        pos.y = static_cast<float>(pos.y + lift);
        const Glacier::ZVector3 size(fRange, static_cast<float>(fRange * 0.5 + lift), fRange);

        Glacier::ZBaseGeom* aGeoms[30];
        const uint32_t lGeomCount = Glacier::ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
            aGeoms, aGeoms + 30, Glacier::GT_StdObjs, mat.data, pos.Get(), size.Get(),
            2, false, true, true);

        m_iNumberOfTargets = 0;
        for (uint32_t i = 0; i < lGeomCount; ++i)
        {
            Glacier::ZBaseGeom* pBase = aGeoms[i];
            if (pBase == nullptr)
                continue;

            Glacier::ZGEOM* pGeom = pBase->GetGeom();
            const bool bIsLnkObj = pGeom != nullptr
                ? pGeom->IsDerivedFrom<Glacier::ZIKLNKOBJ>()
                : pBase->IsDerivedFromStdObj(Glacier::ZIKLNKOBJ::m_Id);

            if (bIsLnkObj || pGeom->FindEvent("ExplosionController") != nullptr)
                m_pTargets[m_iNumberOfTargets++] = pBase;
        }

        int rCrowd = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rCrowd", &rCrowd);
        if (rCrowd != 0)
        {
            // ZHFlow publishes its own ref as rCrowd (PC 0x5ABED0).
            auto* pCrowd = static_cast<ZHFlow*>(Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(rCrowd)));
            pCrowd->ExplodeBomb(pos.Get(), 500.0f);
        }

        // The blast center is the parent group's base-geom center, transformed to world space.
        Glacier::ZBaseGeom* pCenterBase = m_baseGeom->ParentGroup()->m_baseGeom;
        g_vExplosionCenter = pCenterBase->m_vCen;
        GetRootPoint(g_vExplosionCenter);

        qsort(m_pTargets, m_iNumberOfTargets, sizeof(Glacier::ZBaseGeom*), CompareExplosionTargets);

        Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("MSG_NOTIFYDUPLICATEGEOM", 0, __FILE__, __LINE__);

        Glacier::ZROOM* aRooms[32];
        const uint32_t lRoomCount = Glacier::ZCollisionBase::s_pCollisionBase->GetInnerRoomsLst(
            aRooms, aRooms + 32, mat.data, pos.Get(), size.Get(), false);

        if (Glacier::g_pSysInterface->m_pSoundDll != nullptr && lRoomCount != 0)
        {
            Glacier::ZMat3x3 soundMat = mat;
            Glacier::ZVector3 soundPos = pos;
            aRooms[0]->GetLocalMatPos(soundMat, soundPos);
            aRooms[0]->AddSound3d(soundMat.data, soundPos.Get(), 0, 14, 0, 0);
        }

        for (uint32_t i = 0; i < lRoomCount; ++i)
        {
            // Room shatter list: gather every shattered geom inside the blast radius.
            Glacier::REFTAB* pShatterList = nullptr;
            ZASSERT(m_msgGetRoomShatterList.m_MessageID != 0);
            SendCommand(aRooms[i], static_cast<Glacier::ZMSGID>(m_msgGetRoomShatterList), &pShatterList);

            if (pShatterList != nullptr)
            {
                Glacier::RefRun run;
                pShatterList->RunInitNxtRef(&run);
                for (uint32_t r = pShatterList->RunNxtRef(&run); run; r = pShatterList->RunNxtRef(&run))
                {
                    Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(r);
                    if (pGeom == nullptr)
                        continue;

                    if (m_iNumberOfTargets >= 30)
                        break;

                    Glacier::ZBaseGeom* pBase = pGeom->m_baseGeom;
                    Glacier::ZVector3 vGeom(pBase->m_vCen);
                    pGeom->GetRootPoint(vGeom);

                    if (Glacier::vdist(pos.Get(), vGeom.Get()) <= fRange)
                        m_pTargets[m_iNumberOfTargets++] = pBase;
                }
            }

            // PC reuses the same output pointer for the shot-activate query.
            ZASSERT(m_msgGetRoomShotActivateList.m_MessageID != 0);
            SendCommand(aRooms[i], static_cast<Glacier::ZMSGID>(m_msgGetRoomShotActivateList), &pShatterList);

            if (pShatterList != nullptr)
            {
                Glacier::RefRun run;
                pShatterList->RunInitNxtRef(&run);
                for (uint32_t r = pShatterList->RunNxtRef(&run); run; r = pShatterList->RunNxtRef(&run))
                {
                    Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(r);
                    if (pGeom == nullptr)
                        continue;

                    Glacier::ZBaseGeom* pBase = pGeom->m_baseGeom;
                    if ((pBase->m_lControl & 0x400) != 0)
                        continue;

                    if (m_iNumberOfTargets >= 30)
                        break;

                    Glacier::ZVector3 vGeom(pBase->m_vCen);
                    pGeom->GetRootPoint(vGeom);

                    if (Glacier::vdist(pos.Get(), vGeom.Get()) <= fRange)
                        m_pTargets[m_iNumberOfTargets++] = pBase;
                }
            }
        }

        if (GetHM3ItemTemplateBomb()->m_pEffectGroup != nullptr)
            ActivateEffect();

        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZHM3LevelControl* pLevelControl = pGameData->GetLevelControl();
        if (pLevelControl != nullptr)
            pLevelControl->BombExploded(this);
    }

    // PC 0x64CE00
    void ZHM3ItemBomb::ActivateEffect()
    {
        Glacier::ZROOM* pCurrentRoom = m_baseGeom->GetOwnerRoom();
        ZASSERT(pCurrentRoom != nullptr);
        ZASSERT((pCurrentRoom->GetObjectId() & Glacier::ZROOM::m_Mask) == Glacier::ZROOM::m_Id);

        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetMainItemRootTM(mat.data, pos.Get());
        Glacier::mreset(mat.data);

        Glacier::ZGROUP* pEffectGroup = GetHM3ItemTemplateBomb()->m_pEffectGroup;
        Glacier::ZGEOM* pEffect = pEffectGroup->DuplicateInit(
            Glacier::g_pSysInterface->m_pEngineData->m_pRoot, &mat, &pos, nullptr, false);
        pEffect->MakeDynamic(true);
        pEffect->SetAutoRoomAssign(true);
    }

    // PC 0x6509A0. Process at most three targets per frame, preserving the PC early return.
    void ZHM3ItemBomb::UpdateExplosion()
    {
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetMainItemRootTM(mat.data, pos.Get());

        Glacier::ZROOM* rooms[4];
        const uint32_t roomCount = Glacier::ZCollisionBase::s_pCollisionBase->GetInnerRoomsLst(
            rooms, rooms + 4, mat.data, pos.Get(), m_baseGeom->m_vSize.Get(), false);

        for (uint32_t processed = 0; processed < 3; ++processed)
        {
            if (m_iTargetCheck >= m_iNumberOfTargets)
            {
                m_iNumberOfTargets = 0;
                m_bExploding = false;
                return;
            }

            Glacier::ZBaseGeom* pBase = m_pTargets[m_iTargetCheck];
            Glacier::ZGEOM* pGeom = pBase->GetGeom();
            if (pGeom != nullptr)
            {
                bool sameRoom = false;
                Glacier::ZROOM* pOwnerRoom = pGeom->m_baseGeom->GetOwnerRoom();
                for (uint32_t i = 0; i < roomCount; ++i)
                {
                    if (rooms[i] == pOwnerRoom)
                    {
                        sameRoom = true;
                        break;
                    }
                }

                Glacier::COLI coli;
                coli.lp = m_baseGeom->m_vCen;
                Glacier::TransformRootVector(coli.lp, mat);
                coli.lp += pos;

                const bool isLinked = pGeom->IsDerivedFrom<Glacier::ZIKLNKOBJ>();
                Glacier::ZVector3 targetPos;
                if (isLinked)
                {
                    auto* pLinked = static_cast<Glacier::ZIKLNKOBJ*>(pGeom);
                    pLinked->GetIKBonePos(pLinked->PelvisBoneIndex(), targetPos);
                    pLinked->GetRootPoint(targetPos);
                }
                else
                {
                    targetPos = pBase->m_vCen;
                    pBase->GetRootPoint(targetPos);
                }
                coli.ln = targetPos - coli.lp;

                bool hitTarget = sameRoom;
                if (sameRoom)
                {
                    coli.ColiRef = pGeom->GetRef();
                    coli.cp = coli.lp + coli.ln;
                }
                else
                {
                    Glacier::vsetlen(coli.ln.Get(), coli.ln.Length() + 10.0f);
                    const uint32_t control = m_baseGeom->m_lControl & 2;
                    m_baseGeom->SetControl(0, control);
                    const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                        &coli, Glacier::GT_StdObjs, 2, 0x200002, false, true);
                    m_baseGeom->SetControl(control, 0);
                    if (hit)
                    {
                        Glacier::ZGEOM::RefToPtr(coli.ColiRef);
                        hitTarget = coli.ColiRef == pBase->GetGeom()->GetRef();
                    }
                }

                if (hitTarget)
                {
                    // PC rechecks the target's type after the collision callback.
                    Glacier::ZGEOM* pCurrentGeom = pBase->GetGeom();
                    const bool isCurrentLinked = pCurrentGeom != nullptr
                        ? pCurrentGeom->IsDerivedFrom<Glacier::ZIKLNKOBJ>()
                        : pBase->IsDerivedFromStdObj(Glacier::ZIKLNKOBJ::m_Id);
                    if (isCurrentLinked || pCurrentGeom->FindEvent("ExplosionController") != nullptr)
                    {
                        // Unlike PS2, PC exits the whole update without advancing this target.
                        const bool isHitman = pCurrentGeom != nullptr
                            ? pCurrentGeom->IsDerivedFrom<ZHitman3>()
                            : pBase->IsDerivedFromStdObj(ZHitman3::m_Id);
                        if (isHitman &&
                            ContainsName(Name() != nullptr ? Name() : "<NONAME>", "Item_WW_ovaloffice_bomb"))
                            return;
                        ApplyDamage(&coli);
                    }
                    else if (pCurrentGeom->FindEvent("ShotActivate") != nullptr)
                    {
                        Glacier::SExplosionInfo splash{coli.ln, 100.0f};
                        ZASSERT(m_msgExplosionSplash.m_MessageID != 0);
                        pGeom->SendCommand(static_cast<Glacier::ZMSGID>(m_msgExplosionSplash), &splash, nullptr);
                    }
                    else
                    {
                        SendDamageShatter(pGeom, pos);
                    }
                }
            }
            ++m_iTargetCheck;
        }
    }

    // PC 0x64FD70.
    void ZHM3ItemBomb::ApplyDamage(Glacier::COLI* pColi)
    {
        const float maxDamageRange = GetHM3ItemTemplateBomb()->m_fMaxDamageRange;
        const float maxRange = GetHM3ItemTemplateBomb()->m_fMaxRange;
        const float maxDamage = GetHM3ItemTemplateBomb()->m_fMaxDamage;
        const Glacier::ZVector3 delta = pColi->lp - pColi->cp;
        const double length = std::sqrt(static_cast<double>(delta.x) * delta.x +
            static_cast<double>(delta.y) * delta.y + static_cast<double>(delta.z) * delta.z);
        const float distance = static_cast<float>(length);
        if (length < maxDamageRange)
            ProjectileHitEvent(maxDamage, pColi);
        else if (distance < maxRange)
            ProjectileHitEvent(static_cast<float>((1.0 -
                (static_cast<double>(distance) - maxDamageRange) /
                (static_cast<double>(maxRange) - maxDamageRange)) * maxDamage), pColi);
    }

    // PC 0x64CC90. The packet constructor is 0x5BB050 (misnamed COLI::COLI in IDA).
    void ZHM3ItemBomb::ProjectileHitEvent(float fDamage, Glacier::COLI* pColi)
    {
        ZHM3Damage damage{};
        damage.m_Coli.m_bBothSides = false;
        damage.HitInfo.pColi = pColi;
        damage.m_fBaseDamage = fDamage;
        damage.m_eDamageType = EXPLOSIVE;
        damage.HitInfo.rWeapon = GetRef();
        damage.HitInfo.rWeaponOwner = GetRef();

        Glacier::ZGEOM* pTarget = Glacier::ZGEOM::RefToPtr(pColi->ColiRef);
        if (pTarget != nullptr && pTarget->IsDerivedFrom<Glacier::ZIKLNKOBJ>())
        {
            auto* pLinked = static_cast<Glacier::ZIKLNKOBJ*>(pTarget);
            Glacier::ZVector3 hitPos;
            const int choice = static_cast<int>(Glacier::g_pSysInterface->FRand(
                const_cast<char*>(__FILE__), __LINE__) * 5.0);
            switch (choice)
            {
                case 0: pLinked->GetIKBonePos(pLinked->HeadBoneIndex(), hitPos); break;
                case 1: pLinked->GetIKBonePos(pLinked->GetBoneNrFromId(24), hitPos); break;
                case 2: pLinked->GetIKBonePos(pLinked->GetBoneNrFromId(19), hitPos); break;
                case 3: pLinked->GetIKBonePos(pLinked->GetBoneNrFromId(9), hitPos); break;
                case 4: pLinked->GetIKBonePos(pLinked->GetBoneNrFromId(13), hitPos); break;
                default: break;
            }
            pLinked->GetRootPoint(hitPos);
            pColi->cp = hitPos;
        }

        ZASSERT(m_msgProjectileHit.m_MessageID != 0);
        SendCommand(pColi->ColiRef, static_cast<Glacier::ZMSGID>(m_msgProjectileHit), &damage);
    }

    // PC 0x64AC20.
    void ZHM3ItemBomb::SendDamageShatter(Glacier::ZGEOM* pGeom, const Glacier::ZVector3& vPosition)
    {
        Glacier::SExplosionInfo explosion{vPosition, 1.0f};
        ZASSERT(m_msgExplodeBomb.m_MessageID != 0);
        pGeom->SendCommand(static_cast<Glacier::ZMSGID>(m_msgExplodeBomb), &explosion, nullptr);
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // The PC chain is laid out tail-first; the head (m_bExploded) is the FirstProperty passed
        // to DECLARE_GEOM_CLASS_IMPL. Game offset -> class offset = +4
        // (ZHM3ItemBomb::Info.First is 0x80FBF4).
        static Glacier::RTP::ZDataProperty<Glacier::TIMETYPE> TopViewCamStartTime{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_ttTopViewCamStartTime", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_TIMETYPE,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_ttTopViewCamStartTime)};

        static Glacier::RTP::ZDataProperty<uint32_t> TopEvCamId{
            .m_Node = {.m_Next = TopViewCamStartTime, .m_Name = "m_nTopEvCamId", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_nTopEvCamId)};

        using ActionGeomProperty = Glacier::RTP::ZDataProperty<Glacier::ZGEOM*>;

        // PC 0x6A3160 -> 0x6A1E70. PC uses scalar refs, not ExchangeREF's converter API.
        static void LoadActionGeom(ActionGeomProperty* pProperty, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            Glacier::ZREF ref = 0;
            const char* name = pProperty->m_Node.m_Name;
            if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            {
                stream.Exchange(name, ref);
            }
            else
            {
                const char* refName = nullptr;
                stream.Exchange(name, refName);
                ref = Glacier::g_pSysInterface->m_pEngineData->GetREFByName(refName);
            }
            static_cast<ZHM3ItemBomb&>(object).m_pPlaceBombActionGeom = Glacier::ZGEOM::RefToPtr(ref);
        }

        // PC 0x6A2E60 -> 0x6A2200.
        static void SaveActionGeom(ActionGeomProperty* pProperty, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            ZASSERT(stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame));
            auto* pGeom = static_cast<ZHM3ItemBomb&>(object).m_pPlaceBombActionGeom;
            Glacier::ZREF ref = pGeom != nullptr ? pGeom->GetRef() : 0;
            stream.Exchange(pProperty->m_Node.m_Name, ref);
        }

        static Glacier::RTP::tVirtualTable<ActionGeomProperty> ActionGeomTable{LoadActionGeom, SaveActionGeom};
        // PC 0x80FB40, pointer load/save table 0x80655C.
        static ActionGeomProperty PlaceBombActionGeom{
            .m_Node = {.m_Next = TopEvCamId, .m_Name = "m_pPlaceBombActionGeom", .m_Filter = 2},
            .m_VirtualTable = &ActionGeomTable,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_pPlaceBombActionGeom)};

        static Glacier::RTP::ZDataProperty<Glacier::REFTAB32> Lines{
            .m_Node = {.m_Next = PlaceBombActionGeom, .m_Name = "m_Lines", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_Lines)};

        static Glacier::RTP::ZDataProperty<uint32_t> NumberOfLines{
            .m_Node = {.m_Next = Lines, .m_Name = "m_iNumberOfLines", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_iNumberOfLines)};

        static Glacier::RTP::ZDataProperty<Glacier::TIMETYPE> TimeToExplode{
            .m_Node = {.m_Next = NumberOfLines, .m_Name = "m_ttTimeToExplode", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_TIMETYPE,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_ttTimeToExplode)};

        static Glacier::RTP::ZDataProperty<uint32_t> TargetCheck{
            .m_Node = {.m_Next = TimeToExplode, .m_Name = "m_iTargetCheck", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_iTargetCheck)};

        using TargetArrayProperty = Glacier::RTP::ZDataProperty<Glacier::ZBaseGeom*[30]>;

        // PC 0x6A3AB0 -> 0x6A3930, table 0x80647C. All 30 entries are serialized.
        static void LoadTargets(TargetArrayProperty* pProperty, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            auto& targets = static_cast<ZHM3ItemBomb&>(object).m_pTargets;
            const char* name = pProperty->m_Node.m_Name;
            stream.BeginArray(stream.GetToken(name), 30);
            for (auto& target : targets)
            {
                Glacier::ZREF ref = 0;
                if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
                {
                    stream.Exchange(name, ref);
                }
                else
                {
                    const char* refName = nullptr;
                    stream.Exchange(name, refName);
                    ref = Glacier::g_pSysInterface->m_pEngineData->GetREFByName(refName);
                }
                target = Glacier::ZBaseGeom::RefToPtr(ref);
            }
            stream.EndArray();
        }

        // PC 0x6A3A90 -> 0x6A3980 -> 0x6A2000.
        static void SaveTargets(TargetArrayProperty* pProperty, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            auto& targets = static_cast<ZHM3ItemBomb&>(object).m_pTargets;
            const char* name = pProperty->m_Node.m_Name;
            stream.BeginArray(stream.GetToken(name), 30);
            for (auto* target : targets)
            {
                ZASSERT(stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame));
                Glacier::ZREF ref = target != nullptr ? target->GetRef() : 0;
                stream.Exchange(name, ref);
            }
            stream.EndArray();
        }

        static Glacier::RTP::tVirtualTable<TargetArrayProperty> TargetArrayTable{LoadTargets, SaveTargets};
        static TargetArrayProperty Targets{
            .m_Node = {.m_Next = TargetCheck, .m_Name = "m_pTargets", .m_Filter = 2},
            .m_VirtualTable = &TargetArrayTable,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_pTargets)};

        static Glacier::RTP::ZDataProperty<uint32_t> NumberOfTargets{
            .m_Node = {.m_Next = Targets, .m_Name = "m_iNumberOfTargets", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_iNumberOfTargets)};

        static Glacier::RTP::ZDataProperty<bool> TimerActivated{
            .m_Node = {.m_Next = NumberOfTargets, .m_Name = "m_bTimerActivated", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_bTimerActivated)};

        static Glacier::RTP::ZDataProperty<bool> Exploding{
            .m_Node = {.m_Next = TimerActivated, .m_Name = "m_bExploding", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_bExploding)};

        static Glacier::RTP::ZDataProperty<bool> Exploded{
            .m_Node = {.m_Next = Exploding, .m_Name = "m_bExploded", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemBomb, m_bExploded)};
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZHM3ItemBomb,        // ClassName
        ZHM3ItemWeapon,      // BaseClass
        0x009B1928,          // OldClassInfoAddr
        "ZHM3ItemBomb",      // FactoryName
        0x0,                 // FactoryNameAddr (documentation only; not bound by the macro)
        cProperties::Exploded, // FirstProperty
        0x0080FC08,          // PropertiesAddr (ZHM3ItemBomb::Info)
        0x009B1548,          // IdAddr (ZHM3ItemBomb::m_Id)
        0x009B154C           // MaskAddr (ZHM3ItemBomb::m_Mask)
    );
#   pragma endregion
}
