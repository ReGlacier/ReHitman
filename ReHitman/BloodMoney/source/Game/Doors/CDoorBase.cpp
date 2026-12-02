#include <BloodMoney/Game/Doors/CDoorBase.h>

#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZUniMemory.h>
#include <BloodMoney/Game/Doors/CDoorAnim.h>
#include <BloodMoney/Game/Doors/CSwingDoorAnim.h>
#include <BloodMoney/Game/Doors/CMatPosDoorAnim.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/SHitInfo.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

#include <cstring>

namespace Hitman
{
    namespace
    {
        constexpr uint16_t BeingLockpicked = 1u << 0;
        constexpr uint16_t AutoClose = 1u << 2;
        constexpr uint16_t Locked = 1u << 3;
        constexpr uint16_t OpenSlow = 1u << 9;
        Glacier::ZMessageResolver s_msgOperateDoor{"OperateDoor"};
        Glacier::ZMessageResolver s_msgRequestDoorInfo{"RequestDoorInfo"};
        Glacier::ZMessageResolver s_msgPreventOpen{"DoorPreventOpen"};
        Glacier::ZMessageResolver s_msgProjectileHit{"ProjectileHit"};
        Glacier::ZMessageResolver s_msgDoorStatus{"DoorStatus"};
        Glacier::ZMessageResolver s_msgDoorProtect{"DoorProtect"};
        Glacier::ZMessageResolver s_msgDoorUnprotect{"DoorUnProtect"};
        Glacier::ZMessageResolver s_msgLock{"MSG_LOCKDOOR"};
        Glacier::ZMessageResolver s_msgUnlock{"MSG_UNLOCKDOOR"};
        Glacier::ZMessageResolver s_msgPickRequest{"MSG_PICKLOCKREQUEST"};
        Glacier::ZMessageResolver s_msgPickStart{"MSG_PICKLOCKSTART"};
        Glacier::ZMessageResolver s_msgPickReset{"MSG_PICKLOCKPROGESSRESET"};
        Glacier::ZMessageResolver s_msgPickStop{"MSG_PICKLOCKSTOP"};
        Glacier::ZMessageResolver s_msgPeekRequest{"MSG_PEEKHOLEREQUEST"};
        Glacier::ZMessageResolver s_msgKeyholePos{"MSG_REQUESTKEYHOLEPOS"};
        Glacier::ZMessageResolver s_msgSoundStopped{"MSG_SOUNDNOTIFYSTOPPED"};
        Glacier::ZMessageResolver s_msgLockability{"MSG_SETLOCKABILITY"};
        Glacier::ZMessageResolver s_msgRegisterReader{"MSG_REGISTERKEYCARDREADER"};
        Glacier::ZMessageResolver s_msgDoorClosed{"MSG_DOORCLOSED"};
        Glacier::ZMessageResolver s_msgIgnoreBlocking{"SetIgnoreBlockingProperty"};
        Glacier::ZMessageResolver s_msgLinkedDoor{"SetLinkedDoor"};
        Glacier::ZMessageResolver s_msgLinkedBlocked{"IsLinkedDoorBlocked"};
        Glacier::ZMessageResolver s_msgLinkedPercent{"GetLinkedDoorPercentage"};
        Glacier::ZMessageResolver s_msgCanUnlock{"CanHMUnlockDoor"};
        Glacier::ZMessageResolver s_msgRegisterUser{"RegisterNearbyUser"};
        Glacier::ZMessageResolver s_msgUnregisterUser{"UnregisterNearbyUser"};
        Glacier::ZMessageResolver s_msgUserInFront{"GetUserInFrontOfMe"};
        Glacier::ZMessageResolver s_msgForceClose{"ForceFastCloseDoor"};
        Glacier::ZMessageResolver s_msgAutoClose{"SetAutoClose"};
        Glacier::ZMessageResolver s_msgPenetrate{"CanPenetrate"};
        Glacier::ZMessageResolver s_msgInventory{"MSG_GETINVENTORYLISTPTR"};

        bool IsMessage(Glacier::ZMessageResolver& resolver, Glacier::ZMSGID message)
        {
            ZASSERT(resolver);
            return static_cast<Glacier::ZMSGID>(resolver) == message;
        }
    }

    void NearbyUser::Set(int32_t time, Glacier::ZREF actor, uint32_t direction, bool keepDoorOpen)
    {
        m_lTime = time;
        m_rActor = actor;
        m_lDirection ^= (direction ^ m_lDirection) & 1u;
        m_bKeepDoorOpen ^= (static_cast<uint32_t>(keepDoorOpen) ^ m_bKeepDoorOpen) & 1u;
    }

    void NearbyUser::Reset()
    {
        m_lTime = 0;
        m_rActor = 0;
        m_lDirection &= ~1u;
        m_bKeepDoorOpen &= ~1u;
    }

    CDoorBase::CDoorBase()
        : m_pAction(nullptr)
        , m_fPercentOpen(0.0f)
        , m_fOpenTime(0.1f)
        , m_fNormalOpenTime(0.1f)
        , m_fSlowOpenTime(0.1f)
        , m_fPickLockProgress(0.0f)
        , m_fPauseEnd(0.0f)
        , m_iPathfinderDoorKeyMask(0)
        , m_pProtectors(nullptr)
        , m_DoorParts(4, 1)
        , m_sndOpen(0)
        , m_sndOpened(0)
        , m_sndClose(0)
        , m_sndClosed(0)
        , m_sndOpenLoop(0)
        , m_sndCloseLoop(0)
        , m_fSoundInsulation(1.0f)
        , m_rFirstSound(0)
        , m_rSecondSound(0)
        , m_rThirdSound(0)
        , m_rKeyCardReader(0)
        , m_rKeyCardReader2(0)
        , m_rLinkedDoor(0)
        , m_vOpenPosCen{}
        , m_vOpenSize{1.0f, 1.0f, 1.0f}
        , m_vOpenNegCen{}
        , m_vStartPos{}
        , m_qStartMat{}
        , m_Flags(AutoClose)
        , m_eDoorState(EDoorState::Closed)
        , m_eSoundState(ESoundState::Default)
        , m_eOpenDirection(EOpenDirection::Away)
        , m_eLockPickable(ELockPickable::Impossible)
        , m_eShotResponse(EShotResponse::Nothing)
        , m_eDoorType(EDoorType::Normal)
        , m_eStartSoundState(ESoundState::Parallel)
        , m_eStopSoundState(ESoundState::Serial)
        , m_ePenetrableBy(EPenetrableBy::Nothing)
        , m_lOpenedDirection(0)
        , m_fSwingStartTime(0.0f)
        , m_NearbyUser{}
    {
        for (NearbyUser& user : m_NearbyUser)
            user.Reset();
    }

    CDoorBase::~CDoorBase()
    {
        if (m_pProtectors)
            Glacier::REFTAB::DeleteReftab(m_pProtectors);
    }

    void CDoorBase::Init()
    {
        ZOpeningBase::Init();
        CreateAnimations(m_eDoorType);
        if (m_eDoorState == EDoorState::Open)
        {
            m_lOpenedDirection = 1;
            SetPercentOpen(1.0f);
        }
    }

    void CDoorBase::Init2()
    {
        ZOpeningBase::Init2();
        AdjustOpenness(m_fPercentOpen, m_fSoundInsulation);
        if (m_eDoorState == EDoorState::Open)
            AdjustOpenness(1.0f, m_fSoundInsulation);
        else
            CloseGates();
        ZASSERT(m_vOpenSize.x > 0.0f && m_vOpenSize.y > 0.0f && m_vOpenSize.z > 0.0f);
        GetBaseGeom().GetRootPoint(m_vOpenPosCen);
        GetBaseGeom().GetRootPoint(m_vOpenNegCen);
    }

    void CDoorBase::PostInit2()
    {
        if (!m_pAction && !(m_Flags & (1u << 5)))
        {
            if (auto* action = static_cast<Glacier::ZAction*>(GetBaseGeom().FindEvent("Action")))
                m_pAction = action->FindAction(nullptr, nullptr, static_cast<Glacier::EActionType>(29), 0);
            if (!(m_Flags & (1u << 5)) && !m_pAction)
                m_pAction = Glacier::ZAction::AddAction(&GetBaseGeom(),
                    "AllLevels/Actions/OperateDoor", "AllLevels/Actions/OperateDoor",
                    static_cast<Glacier::EActionType>(29), static_cast<Glacier::ZMSGID>(s_msgOperateDoor), 0, 0, 400);
            GetBaseGeom().SetMoving(true);
        }
    }

    void CDoorBase::SetPercentOpen(float percentOpen)
    {
        if (percentOpen < -1.0f)
            percentOpen = -1.0f;
        else if (percentOpen > 1.0f)
            percentOpen = 1.0f;
        m_fPercentOpen = percentOpen;
        if (m_rLinkedDoor)
        {
            GetBaseGeom().SendCommand(m_rLinkedDoor, static_cast<Glacier::ZMSGID>(s_msgLinkedPercent), &m_fPercentOpen);
            percentOpen = m_fPercentOpen;
        }
        Glacier::RefRun run;
        m_DoorParts.RunInitNxtRef(&run);
        while (uint32_t* part = m_DoorParts.RunNxtRefPtr(&run))
            reinterpret_cast<CDoorAnim*>(part[1])->Animate(percentOpen);
    }

    void CDoorBase::CreateAnimations(EDoorType type)
    {
        AddDoorPart(type, GetBaseGeom().GetRef());
    }

    void CDoorBase::DeleteAnimations()
    {
        Glacier::RefRun run;
        m_DoorParts.RunInitNxtRef(&run);
        while (auto* part = m_DoorParts.RunNxtRefPtr(&run))
            ZUniMemory::Delete(reinterpret_cast<CDoorAnim*>(part[1]));
        m_DoorParts.Clear();
    }

    void CDoorBase::ExchangeState(Glacier::ISerializerStream& stream)
    {
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            return;

        stream.Exchange("m_fPercentOpen", m_fPercentOpen);
        stream.Exchange("m_fOpenTime", m_fOpenTime);
        stream.Exchange("m_fNormalOpenTime", m_fNormalOpenTime);
        stream.Exchange("m_fSlowOpenTime", m_fSlowOpenTime);
        stream.Exchange("m_fSwingStartTime", m_fSwingStartTime);
        stream.Exchange("m_fPickLockProgress", m_fPickLockProgress);
        stream.Exchange("m_fPauseEnd", m_fPauseEnd);
        stream.Exchange("m_rFirstSound", m_rFirstSound);
        stream.Exchange("m_rSecondSound", m_rSecondSound);
        stream.Exchange("m_rThirdSound", m_rThirdSound);

        bool flag = (m_Flags & BeingLockpicked) != 0;
        stream.Exchange("m_bBeingLockpicked", flag);
        m_Flags = flag ? m_Flags | BeingLockpicked : m_Flags & ~BeingLockpicked;
        flag = (m_Flags & (1u << 1)) != 0;
        stream.Exchange("m_bHitmanOperator", flag);
        m_Flags = flag ? m_Flags | (1u << 1) : m_Flags & ~(1u << 1);
        flag = (m_Flags & Locked) != 0;
        stream.Exchange("m_bLocked", flag);
        m_Flags = flag ? m_Flags | Locked : m_Flags & ~Locked;
        flag = (m_Flags & (1u << 7)) != 0;
        stream.Exchange("m_bIgnoreBlockingObject", flag);
        m_Flags = flag ? m_Flags | (1u << 7) : m_Flags & ~(1u << 7);
        flag = (m_Flags & (1u << 8)) != 0;
        stream.Exchange("m_bOpenedByShot", flag);
        m_Flags = flag ? m_Flags | (1u << 8) : m_Flags & ~(1u << 8);
        flag = (m_Flags & OpenSlow) != 0;
        stream.Exchange("m_bOpenSlow", flag);
        m_Flags = flag ? m_Flags | OpenSlow : m_Flags & ~OpenSlow;
        flag = (m_Flags & (1u << 10)) != 0;
        stream.Exchange("m_bHitmanSneaking", flag);
        m_Flags = flag ? m_Flags | (1u << 10) : m_Flags & ~(1u << 10);
        flag = (m_Flags & AutoClose) != 0;
        stream.Exchange("m_bAutoClose", flag);
        m_Flags = flag ? m_Flags | AutoClose : m_Flags & ~AutoClose;

        int32_t openedDirection = m_lOpenedDirection;
        stream.Exchange("m_lOpenedDirection", openedDirection);
        m_lOpenedDirection = static_cast<int8_t>(openedDirection);
        uint32_t value = static_cast<uint32_t>(m_eDoorState);
        stream.Exchange("m_eDoorState", value);
        m_eDoorState = static_cast<EDoorState>(value);
        value = static_cast<uint32_t>(m_eSoundState);
        stream.Exchange("m_eSoundState", value);
        m_eSoundState = static_cast<ESoundState>(value);
        value = static_cast<uint32_t>(m_eLockPickable);
        stream.Exchange("m_eLockPickable", value);
        m_eLockPickable = static_cast<ELockPickable>(value);

        for (NearbyUser& user : m_NearbyUser)
        {
            stream.Exchange("time", user.m_lTime);
            stream.Exchange("actor", user.m_rActor);
            flag = (user.m_lDirection & 1) != 0;
            stream.Exchange("direction", flag);
            user.m_lDirection = flag ? user.m_lDirection | 1 : user.m_lDirection & ~1u;
            flag = (user.m_bKeepDoorOpen & 1) != 0;
            stream.Exchange("keepDoorOpen", flag);
            user.m_bKeepDoorOpen = flag ? user.m_bKeepDoorOpen | 1 : user.m_bKeepDoorOpen & ~1u;
        }
    }

    void CDoorBase::LoadObject(Glacier::IInputSerializerStream& stream) { ExchangeState(stream); }
    void CDoorBase::SaveObject(Glacier::IOutputSerializerStream& stream) { ExchangeState(stream); }
    void CDoorBase::ExpandBounds(Glacier::ZMat3x3& mat, Glacier::ZVector3& center,
        Glacier::ZVector3& size, Glacier::ZBaseGeom*)
    {
        FindReferenceNormal();
        CreateAnimations(m_eDoorType);
        CalcSizes();
        DeleteAnimations();
        auto maximum = m_vOpenNegCen + m_vOpenSize;
        auto minimum = m_vOpenNegCen - m_vOpenSize;
        const auto positiveMaximum = m_vOpenPosCen + m_vOpenSize;
        const auto positiveMinimum = m_vOpenPosCen - m_vOpenSize;
        for (int i = 0; i < 3; ++i)
        {
            maximum.Get()[i] = (std::max)(maximum.Get()[i], positiveMaximum.Get()[i]);
            minimum.Get()[i] = (std::min)(minimum.Get()[i], positiveMinimum.Get()[i]);
        }
        center = (maximum + minimum) * 0.5f;
        size = (maximum - minimum) * 0.5f;
        for (int i = 0; i < 3; ++i)
            size.Get()[i] = std::fabs(size.Get()[i]);
        Glacier::ZMat3x3 start;
        Glacier::quattomat(start, &m_qStartMat.x);
        mat = start;
        GetBaseGeom().GetRootMatPos(mat, center);
        mat = start;
    }
    void CDoorBase::End() { DeleteAnimations(); }

    void CDoorBase::RegisterNearbyUser(Glacier::ZGEOM* user, int side, bool hitman)
    {
        ZASSERT(user);
        CheckForNearbyUserTimeouts();
        const auto ref = user->GetRef();
        if (!ref)
            return;
        int freeIndex = -1;
        for (int i = 0; i < 3; ++i)
        {
            auto& entry = m_NearbyUser[i];
            if (entry.m_rActor == ref)
            {
                entry.m_lTime = Glacier::g_pSysInterface->FrameTime.secs;
                entry.m_bKeepDoorOpen ^= (static_cast<uint32_t>(hitman) ^ entry.m_bKeepDoorOpen) & 1u;
                return;
            }
            if (freeIndex < 0 && !entry.m_rActor)
                freeIndex = i;
        }
        if (freeIndex < 0)
        {
            Glacier::ZVector3 doorPos;
            GetBaseGeom().GetWorldPosition(doorPos);
            int farthest = -1;
            float farthestDistance = -1.0f;
            for (int i = 0; i < 3; ++i)
            {
                auto* other = Glacier::ZGEOM::RefToPtr(m_NearbyUser[i].m_rActor);
                if (!other)
                {
                    freeIndex = i;
                    break;
                }
                Glacier::ZVector3 pos;
                other->GetWorldPosition(pos);
                const double distance = Glacier::vdist(doorPos, pos);
                if (distance > farthestDistance)
                {
                    farthestDistance = static_cast<float>(distance);
                    farthest = i;
                }
            }
            if (freeIndex < 0)
            {
                Glacier::ZVector3 pos;
                user->GetWorldPosition(pos);
                // PC 0x5B71E0 converts the selected integer index, not the distance, to x87 here.
                if (static_cast<double>(farthest) >= Glacier::vdist(doorPos, pos))
                    return;
                freeIndex = farthest;
            }
        }
        m_NearbyUser[freeIndex].Set(Glacier::g_pSysInterface->FrameTime.secs, ref, static_cast<uint32_t>(side), hitman);
    }

    void CDoorBase::UnregisterNearbyUser(Glacier::ZGEOM* user)
    {
        ZASSERT(user);
        const auto ref = user->GetRef();
        if (ref)
        {
            for (auto& entry : m_NearbyUser)
            {
                if (entry.m_rActor == ref)
                {
                    entry.Reset();
                    return;
                }
            }
        }
    }

    void CDoorBase::GetUserInFrontOfMe(Glacier::ZGEOM* user, SDoorUserInfo& info)
    {
        Glacier::ZVector3 doorPos, userPos;
        GetBaseGeom().GetWorldPosition(doorPos);
        user->GetWorldPosition(userPos);
        const float distance = static_cast<float>(Glacier::vdist(doorPos, userPos));
        float nearestDifference = 1000000.0f;
        info.pUser = nullptr;
        for (const auto& entry : m_NearbyUser)
        {
            auto* other = Glacier::ZGEOM::RefToPtr(entry.m_rActor);
            if (other && other != user)
            {
                Glacier::ZVector3 pos;
                other->GetWorldPosition(pos);
                const double otherDistance = Glacier::vdist(doorPos, pos);
                if (distance >= otherDistance && distance - otherDistance < nearestDifference)
                {
                    nearestDifference = static_cast<float>(distance - otherDistance);
                    info.pUser = other;
                    info.vPosition = pos;
                    info.fDistance = static_cast<float>(otherDistance);
                    info.lDirection ^= (entry.m_lDirection ^ info.lDirection) & 1u;
                }
            }
        }
    }

    bool CDoorBase::HasNearbyUser() const { for (const NearbyUser& e : m_NearbyUser) if (e.m_rActor) return true; return false; }
    bool CDoorBase::KeepDoorOpen() const { for (const NearbyUser& e : m_NearbyUser) if (e.m_rActor && (e.m_bKeepDoorOpen & 1)) return true; return false; }
    void CDoorBase::CheckForNearbyUserTimeouts()
    {
        const double now = Glacier::g_pSysInterface->FrameTime.secs;
        for (auto& entry : m_NearbyUser)
            if (entry.m_rActor && now - entry.m_lTime >= 5120.0)
                entry.Reset();
    }
    void CDoorBase::AddDoorPart(EDoorType type, uint32_t ref)
    {
        auto* base = Glacier::ZBaseGeom::RefToPtr(ref);
        auto* slot = m_DoorParts.Add(ref);
        auto* collision = FindColiObject(base);
        CDoorAnim* animation = nullptr;
        if (type == EDoorType::MatPosAnim && base->GetGeom()
            && base->GetGeom()->GetChunkData(1262836051))
            animation = ZUniMemory::New<CMatPosDoorAnim>(collision, base);
        else
        {
            ZASSERT(type == EDoorType::Normal || type == EDoorType::MatPosAnim);
            Glacier::ZVector3 direction(GetRefNormal());
            GetBaseGeom().GetRootVect(direction);
            base->GetLocalVect(direction);
            animation = ZUniMemory::New<CSwingDoorAnim>(collision, base, direction);
        }
        slot[0] = reinterpret_cast<uint32_t>(animation);
        m_fOpenTime = (std::max)(m_fOpenTime, animation->GetAnimationTime());
        m_fSlowOpenTime = m_fOpenTime + m_fOpenTime;
        m_fNormalOpenTime = m_fOpenTime;
    }
    void CDoorBase::CalcBox(float percent, float* center, float* size)
    {
        const float savedPercent = m_fPercentOpen;
        auto* base = GetBaseGeom().BaseGeom();
        const auto savedPos = base->m_vPos;
        const auto savedMat = base->m_mMat;
        SetPercentOpen(percent);
        Glacier::ZVector3 minimum(1.0e38f);
        Glacier::ZVector3 maximum(-1.0e38f);
        Glacier::RefRun run;
        m_DoorParts.RunInitNxtRef(&run);
        for (auto ref = m_DoorParts.RunNxtRef(&run); run; ref = m_DoorParts.RunNxtRef(&run))
        {
            auto* part = Glacier::ZBaseGeom::RefToPtr(ref);
            part->SetControl(0x20000000u, 0);
            part->ForceCalcMaxMin();
            Glacier::ZVector3 partCenter;
            Glacier::ZVector3 partSize;
            part->GetCen(partCenter);
            part->GetSize(partSize);
            auto high = partCenter + partSize;
            auto low = partCenter - partSize;
            part->GetRootPoint(high);
            part->GetRootPoint(low);
            GetBaseGeom().BaseGeom()->ParentGroup()->GetLocalPoint(low);
            GetBaseGeom().BaseGeom()->ParentGroup()->GetLocalPoint(high);
            high -= savedPos;
            Glacier::vmtmul(high, savedMat);
            low -= savedPos;
            Glacier::vmtmul(low, savedMat);
            for (int i = 0; i < 3; ++i)
            {
                maximum.Get()[i] = (std::max)(maximum.Get()[i], high.Get()[i]);
                maximum.Get()[i] = (std::max)(maximum.Get()[i], low.Get()[i]);
                minimum.Get()[i] = (std::min)(minimum.Get()[i], high.Get()[i]);
                minimum.Get()[i] = (std::min)(minimum.Get()[i], low.Get()[i]);
            }
        }
        SetPercentOpen(savedPercent);
        for (int i = 0; i < 3; ++i)
        {
            center[i] = (maximum.Get()[i] + minimum.Get()[i]) * 0.5f;
            size[i] = std::fabs((maximum.Get()[i] - minimum.Get()[i]) * 0.5f);
        }
    }
    Glacier::ZBaseGeom* CDoorBase::FindColiObject(Glacier::ZBaseGeom* geom)
    {
        if (!geom->IsDerivedFrom<Glacier::ZGROUP>())
            return geom;
        auto* group = static_cast<Glacier::ZGROUP*>(geom->GetGeom());
        Glacier::ZBaseGeom* largest = nullptr;
        float largestVolume = 0.0f;
        for (auto* child = group->FirstChild(); child; child = child->Next())
        {
            ZASSERT(!child->IsDerivedFrom<Glacier::ZGROUP>());
            if (child->m_lControl & 0x20u)
            {
                Glacier::ZVector3 size;
                child->GetSize(size);
                const double volume = static_cast<double>(size.z) * size.y * size.x;
                if (volume > largestVolume)
                {
                    largestVolume = static_cast<float>(volume);
                    largest = child;
                }
            }
        }
        if (largest)
        {
            for (auto* child = group->FirstChild(); child; child = child->Next())
            {
                ZASSERT(!child->IsDerivedFrom<Glacier::ZGROUP>());
                if (child != largest && (child->m_lControl & 0x20u)
                    && !Glacier::cstrcmp(child->Name(), "glas") && !Glacier::cstrcmp(child->Name(), "shatter"))
                    child->SetControl(0, 0x20u);
            }
        }
        return largest;
    }
    void CDoorBase::VerifyCollision(Glacier::ZBaseGeom* geom)
    {
        // VERIFIED WITH PC AT 0x5BA280
        auto* collision = FindColiObject(geom);
        ZASSERT(collision);
        auto prim = collision->Prim();
        for (;;)
        {
            if (Glacier::g_pRenderDll->m_pPrimControl->GetCollisionFlags(prim) & 0x20u)
            {
                const auto entries = static_cast<int32_t>(
                    Glacier::g_pRenderDll->m_pPrimControl->GetNumEntries(prim, 1));
                if (entries > 256)
                {
                    ZASSERT(geom->GetGeom());
                    collision->SetControl(0, 0x20u);
                }
                else if (entries > 128)
                {
                    ZASSERT(geom->GetGeom());
                    return;
                }
            }
            prim = Glacier::g_pRenderDll->m_pPrimControl->GetSubPrim(prim, 1);
            if (!prim)
                return;
        }
    }
    void CDoorBase::OpenGates()
    {
        auto* room = GetCurrentRoom();
        if (m_bNotifyGate && m_ExitIndex != IllegalExitIndex)
        {
            auto& exit = room->m_pExits[m_ExitIndex];
            exit.m_lControl &= ~1u;
            exit.m_pNeighbor->m_pExits[exit.m_lNeighborExitIndex].m_lControl &= ~1u;
        }
    }
    void CDoorBase::CloseGates()
    {
        auto* room = GetCurrentRoom();
        if (m_bNotifyGate && m_ExitIndex != IllegalExitIndex)
        {
            auto& exit = room->m_pExits[m_ExitIndex];
            exit.m_lControl |= 1u;
            exit.m_pNeighbor->m_pExits[exit.m_lNeighborExitIndex].m_lControl |= 1u;
        }
        AdjustOpenness(0.0f, m_fSoundInsulation);
    }
    namespace
    {
        // PC 0x436630 / 0x437BC0 / 0x437C50: six face axes only; touching is separated.
        bool DoorBoxFacesOverlap(const Glacier::ZMat3x3& axes, const Glacier::ZVector3& center,
            const Glacier::ZMat3x3& otherAxes, const Glacier::ZVector3& otherCenter)
        {
            const auto plusX = otherCenter + otherAxes.XAxis();
            const auto minusX = otherCenter - otherAxes.XAxis();
            const auto plusYZ = otherAxes.YAxis() + otherAxes.ZAxis();
            const auto minusYZ = otherAxes.YAxis() - otherAxes.ZAxis();
            const Glacier::ZVector3 vertices[8] = {plusX + plusYZ, plusX + minusYZ, plusX - plusYZ, plusX - minusYZ,
                minusX + plusYZ, minusX + minusYZ, minusX - plusYZ, minusX - minusYZ};
            Glacier::ZVector3 normals[6] = {axes.ZAxis(), axes.YAxis(), axes.XAxis(), axes.ZAxis(), axes.YAxis(), axes.XAxis()};
            for (int i = 3; i < 6; ++i)
                Glacier::vneg(normals[i]);
            for (const auto& normal : normals)
            {
                const auto planePoint = normal + center;
                bool vertexInside = false;
                for (const auto& vertex : vertices)
                {
                    const auto relative = vertex - planePoint;
                    if (Glacier::vdot(relative, normal) < 0.0f)
                    {
                        vertexInside = true;
                        break;
                    }
                }
                if (!vertexInside)
                    return false;
            }
            return true;
        }

        // PC 0x5B5A70; raw instructions confirm later samples' X components feed all three extrema.
        Glacier::ZVector3 DoorActorBoundingBox(Glacier::ZLNKOBJ* actor)
        {
            const uint32_t bones[5] = {7, 12, 16, 20, 25};
            Glacier::ZMat3x3 mat;
            Glacier::ZVector3 origin, points[5];
            actor->GetRootTM(mat, origin);
            for (int i = 0; i < 5; ++i)
            {
                actor->GetBoneMatPos(&mat, &points[i], bones[i]);
                actor->GetRootPoint(points[i]);
                points[i] -= origin;
            }
            auto minimum = points[0];
            auto maximum = points[0];
            for (int i = 1; i < 5; ++i)
            {
                const float value = points[i].x;
                if (value > maximum.x) maximum.x = value;
                if (value > maximum.y) maximum.y = value;
                if (value > maximum.z) maximum.z = value;
                if (value < minimum.x) minimum.x = value;
                if (value < minimum.y) minimum.y = value;
                if (value < minimum.z) minimum.z = value;
            }
            auto size = maximum - minimum;
            Glacier::vscalar(size, 0.5f);
            if (size.x > 90.0f) size.x = 90.0f;
            if (size.y > 90.0f) size.y = 90.0f;
            if (size.z > 90.0f) size.z = 90.0f;
            return size;
        }

        void DoorLocalVectorBase(const Glacier::ZBaseGeom* base, Glacier::ZVector3& vector)
        {
            if (auto* parent = base->Parent())
            {
                DoorLocalVectorBase(parent, vector);
                Glacier::vmtmul(vector, base->m_mMat);
            }
        }

        void DoorLocalVector(Glacier::ZGEOM& geom, Glacier::ZVector3& vector)
        {
            // PC 0x4E6980 -> 0x431970: inverse vector rotation, with the root's own matrix omitted.
            DoorLocalVectorBase(geom.BaseGeom(), vector);
        }
    }

    Glacier::ZBaseGeom* CDoorBase::BlockingObject(int direction)
    {
        if (m_Flags & 0x80u)
            return nullptr;
        if (!direction)
            direction = m_lOpenedDirection;
        if (m_rLinkedDoor)
        {
            SDoorBlockedRequest request{direction, 0};
            ZASSERT(s_msgLinkedBlocked);
            GetBaseGeom().SendCommand(m_rLinkedDoor, static_cast<Glacier::ZMSGID>(s_msgLinkedBlocked), &request);
            return request.rBlocker ? Glacier::ZGEOM::RefToPtr(request.rBlocker)->BaseGeom() : nullptr;
        }
        auto center = direction >= 0 ? m_vOpenPosCen : m_vOpenNegCen;
        Glacier::ZVector3 origin{};
        GetBaseGeom().GetRootPoint(origin);
        center -= m_vStartPos;
        center = center + origin;
        Glacier::ZMat3x3 mat;
        Glacier::quattomat(mat, &m_qStartMat.x);
        Glacier::ZBaseGeom* groups[32];
        const auto count = Glacier::ZCollisionBase::s_pCollisionBase->GetGeomsInBox(groups, groups + 32,
            Glacier::GT_Groups, mat, center, m_vOpenSize, 0x12, false, true, true);
        auto box = mat;
        if (count)
        {
            Glacier::vscalar(box.XAxis(), m_vOpenSize.x);
            Glacier::vscalar(box.YAxis(), m_vOpenSize.y);
            Glacier::vscalar(box.ZAxis(), m_vOpenSize.z);
        }
        Glacier::ZBaseGeom* ordered[32];
        uint32_t orderedCount = 0;
        int hitmanGroup = -1;
        for (uint32_t i = 0; i < count; ++i)
        {
            auto* group = static_cast<Glacier::ZGROUP*>(groups[i]->GetGeom());
            for (auto* child = group->FirstChild(); child; child = child->Next())
            {
                auto* childGeom = child->GetGeom();
                const bool isActor = childGeom
                    ? childGeom->IsDerivedFrom<Glacier::ZActor>()
                    : child->IsDerivedFromStdObj(Glacier::ZActor::m_Id);
                if (isActor)
                    ordered[orderedCount++] = groups[i];
                else if (childGeom ? childGeom->IsDerivedFrom<ZHitman3>() : child->IsDerivedFromStdObj(ZHitman3::m_Id))
                    hitmanGroup = static_cast<int>(i);
            }
        }
        if (hitmanGroup >= 0)
            ordered[orderedCount++] = groups[hitmanGroup];
        for (uint32_t i = 0; i < orderedCount; ++i)
        {
            auto* group = static_cast<Glacier::ZGROUP*>(ordered[i]->GetGeom());
            for (auto* child = group->FirstChild(); child; child = child->Next())
            {
                if (!child->IsDerivedFrom<Glacier::ZLNKOBJ>())
                    continue;
                auto* link = static_cast<Glacier::ZLNKOBJ*>(child->GetGeom());
                auto actorCenter = link->GetBoneModifier()->m_vCenter;
                Glacier::ZVector3 size;
                if (link->IsDerivedFrom<ZHitman3>()
                    || (link->IsDerivedFrom<Glacier::ZActor>()
                        && static_cast<Glacier::ZActor*>(link)->GetActorState() == Glacier::ZActor::ACTORSTATE_AWAKE))
                    size = Glacier::ZVector3(35.0f, 100.0f, 35.0f);
                else if (link->IsDerivedFrom<Glacier::ZActor>())
                {
                    auto* actor = static_cast<ZHM3Actor*>(link);
                    if ((!actor->m_pDragPerson || !actor->m_pDragPerson->GetRef()) && m_eDoorType != EDoorType::Normal)
                        continue;
                    size = DoorActorBoundingBox(link);
                    Glacier::ZMat3x3 boneMat;
                    link->GetBoneMatPos(&boneMat, &actorCenter, 2);
                }
                else
                    continue;
                Glacier::ZMat3x3 actorBox;
                Glacier::mreset(actorBox);
                link->BaseGeom()->GetRootMat(actorBox);
                link->GetRootPoint(actorCenter);
                Glacier::vscalar(actorBox.XAxis(), size.x);
                Glacier::vscalar(actorBox.YAxis(), size.y);
                Glacier::vscalar(actorBox.ZAxis(), size.z);
                if (DoorBoxFacesOverlap(box, center, actorBox, actorCenter) && DoorBoxFacesOverlap(actorBox, actorCenter, box, center))
                    return child;
            }
        }
        return nullptr;
    }
    void CDoorBase::Open(int direction)
    {
        if (m_eDoorState != EDoorState::Opening && m_eDoorState != EDoorState::Open)
        {
            m_eDoorState = EDoorState::Opening;
            m_eSoundState = ESoundState::Open;
            m_lOpenedDirection = static_cast<int8_t>(direction);
            GetBaseEvent()->ActivateFrameUpdate(false);
            OpenGates();
        }
    }
    void CDoorBase::Close()
    {
        if (m_eDoorState != EDoorState::Closing && m_eDoorState != EDoorState::Closed)
        {
            m_eDoorState = EDoorState::Closing;
            m_eSoundState = ESoundState::Close;
            m_fPauseEnd = 0;
            GetBaseEvent()->ActivateFrameUpdate(false);
        }
    }
    void CDoorBase::OnClosed()
    {
        m_eDoorState = EDoorState::Closed;
        GetBaseEvent()->DeactivateFrameUpdate();
        if (m_rKeyCardReader)
            GetBaseGeom().SendCommand(m_rKeyCardReader, static_cast<Glacier::ZMSGID>(s_msgDoorClosed), nullptr);
        if (m_rKeyCardReader2)
            GetBaseGeom().SendCommand(m_rKeyCardReader2, static_cast<Glacier::ZMSGID>(s_msgDoorClosed), nullptr);
        if (m_sndClosed)
        {
            if (m_eStopSoundState == ESoundState::Serial)
            {
                StopSound(m_rFirstSound);
                StopSound(m_rSecondSound);
                m_rThirdSound = PlaySound(m_sndClosed);
            }
            else if (m_eStopSoundState == ESoundState::Parallel)
                m_rThirdSound = PlaySound(m_sndClosed);
        }
        CloseGates();
    }
    void CDoorBase::OnOpened()
    {
        if (m_sndOpened)
        {
            if (m_eStopSoundState == ESoundState::Serial)
            {
                StopSound(m_rFirstSound);
                StopSound(m_rSecondSound);
                m_rThirdSound = PlaySound(m_sndOpened);
            }
            else if (m_eStopSoundState == ESoundState::Parallel)
                m_rThirdSound = PlaySound(m_sndOpened);
        }
        if (m_Flags & AutoClose)
        {
            m_eDoorState = EDoorState::CloseWait;
            m_fOpenTime = m_fNormalOpenTime;
            m_fPauseEnd = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs + 5120) * (1.0f / 1024.0f);
        }
        else
        {
            m_eDoorState = EDoorState::Open;
            GetBaseEvent()->DeactivateFrameUpdate();
        }
    }

    void CDoorBase::OpenSound()
    {
        StopSound(m_rFirstSound);
        StopSound(m_rSecondSound);
        if (m_eStartSoundState == ESoundState::Serial || m_eStartSoundState == ESoundState::Parallel)
            m_rFirstSound = PlaySound(m_sndOpen);
        if (m_eStartSoundState == ESoundState::Parallel)
            m_rSecondSound = PlaySound(m_sndOpenLoop);
    }

    void CDoorBase::CloseSound()
    {
        StopSound(m_rFirstSound);
        if (m_eStartSoundState == ESoundState::Serial || m_eStartSoundState == ESoundState::Parallel)
            m_rFirstSound = PlaySound(m_sndClose);
        if (m_eStartSoundState == ESoundState::Parallel)
        {
            StopSound(m_rSecondSound);
            m_rSecondSound = PlaySound(m_sndCloseLoop);
        }
    }
    void CDoorBase::StopSound(uint32_t sound)
    {
        if (sound)
            if (auto* object = Glacier::g_pEngineData->SRefToPtr(sound))
                Glacier::ZSoundObject::DestroyAndRelease(object);
    }
    Glacier::SREF CDoorBase::PlaySound(uint32_t sound)
    {
        auto* soundDll = static_cast<Glacier::ZSoundDllBase*>(Glacier::g_pSysInterface->m_pSoundDll);
        if (!soundDll)
            return 0;
        auto* parent = GetBaseGeom().Parent();
        if (!sound)
            return 0;
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetBaseGeom().GetMatPos(mat, pos);
        const auto ref = parent->AddSound3d(mat, pos, static_cast<int>(sound), 16, GetBaseGeom().GetRef(), 0);
        auto* object = Glacier::g_pEngineData->SRefToPtr(ref);
        bool local = false;
        if (object)
        {
            object->m_lSoundFlags |= 0x8000000u;
            object->AddNotifyTarget(GetBaseGeom().GetRef());
            if (m_Flags & 2u)
            {
                if (m_eDoorState == EDoorState::Opening)
                {
                    object->m_lSoundFlags |= 0x200u;
                    local = true;
                    object->m_vLocalPos = {};
                }
                if (m_Flags & 0x200u)
                    object->SetVolumeAttenuation(object->GetVolumeDistance() * ((m_Flags & 0x400u) ? 0.16666667f : 0.33333334f));
            }
            if (!local)
            {
                if (auto* listener = soundDll->GetPlayerListener())
                {
                    auto* listenerRoom = listener->BaseGeom()->GetOwnerRoom();
                    auto* parentRoom = parent->BaseGeom()->GetOwnerRoom();
                    for (uint32_t i = 0; i < listenerRoom->m_lNrExits; ++i)
                    {
                        if (listenerRoom->m_pExits[i].m_pNeighbor == parentRoom)
                        {
                            object->m_lSoundFlags &= ~4u;
                            break;
                        }
                    }
                }
            }
        }
        return ref;
    }
    void CDoorBase::CalcSizes()
    {
        Glacier::ZMat3x3 mat;
        GetBaseGeom().GetRootTM(mat, m_vStartPos);
        Glacier::mattoquat(&m_qStartMat.x, mat);
        Glacier::ZVector3 closedCenter, closedSize, positiveCenter, positiveSize;
        CalcBox(0.0f, closedCenter, closedSize);
        const auto closedHigh = closedCenter + closedSize;
        const auto closedLow = closedCenter - closedSize;
        CalcBox(1.0f, positiveCenter, positiveSize);
        auto high = positiveCenter + positiveSize;
        auto low = positiveCenter - positiveSize;
        for (int i = 0; i < 3; ++i)
        {
            high.Get()[i] = (std::max)(high.Get()[i], closedHigh.Get()[i]);
            low.Get()[i] = (std::min)(low.Get()[i], closedLow.Get()[i]);
        }
        m_vOpenPosCen = (high + low) * 0.5f;
        m_vOpenSize = (high - low) * 0.5f;
        ZASSERT(m_vOpenSize.x > 0.0f && m_vOpenSize.y > 0.0f && m_vOpenSize.z > 0.0f);
        Glacier::ZVector3 negativeCenter, negativeSize;
        CalcBox(-1.0f, negativeCenter, negativeSize);
        high = negativeCenter + negativeSize;
        low = negativeCenter - negativeSize;
        for (int i = 0; i < 3; ++i)
        {
            high.Get()[i] = (std::max)(high.Get()[i], closedHigh.Get()[i]);
            low.Get()[i] = (std::min)(low.Get()[i], closedLow.Get()[i]);
        }
        m_vOpenNegCen = (high + low) * 0.5f;
    }
    Glacier::ZROOM* CDoorBase::GetCurrentRoom() { return GetBaseGeom().m_baseGeom ? GetBaseGeom().m_baseGeom->GetOwnerRoom() : nullptr; }

    bool CDoorBase::CanOpen(Glacier::ZGEOM*) const { return !IsLocked(); }
    bool CDoorBase::CanClose(Glacier::ZGEOM* user) const
    {
        for (const auto& entry : m_NearbyUser)
            if (entry.m_rActor && (entry.m_bKeepDoorOpen & 1u))
                return false;
        auto* blocker = const_cast<CDoorBase*>(this)->BlockingObject(0);
        return !blocker || (user && blocker == user->BaseGeom());
    }
    bool CDoorBase::CanUnlock(Glacier::ZGEOM* user) const
    {
        if (!user->IsDerivedFrom<ZHitman3>())
            return true;
        const char* key = m_szKeyCard.c_str();
        if (!key)
            return false;
        return IsItemInInventory(user, key, false);
    }
    bool CDoorBase::CanLockUnlock(Glacier::ZGEOM*) const { return m_pProtectors == nullptr || m_pProtectors->Count() == 0; }
    bool CDoorBase::RequestPickLock(Glacier::ZGEOM*) { if (m_eLockPickable == ELockPickable::Impossible) return false; m_Flags |= BeingLockpicked; return true; }
    void CDoorBase::AddProtector(uint32_t ref)
    {
        if (!m_pProtectors)
            m_pProtectors = ZUniMemory::New<Glacier::REFTAB>(2, 0);
        if (!m_pProtectors->Exists(ref))
        {
            m_pProtectors->Add(ref);
            if (m_eDoorState == EDoorState::Open || m_eDoorState == EDoorState::Opening)
                Close();
        }
    }
    void CDoorBase::RemoveProtector(uint32_t ref) { if (m_pProtectors) m_pProtectors->RemoveIfExists(ref); }
    bool CDoorBase::IsItemInInventory(Glacier::ZGEOM* user, const char* item, bool templateName) const
    {
        ZASSERT(user);
        ZASSERT(s_msgInventory);
        Glacier::REFTAB* inventory = nullptr;
        user->SendCommand(static_cast<Glacier::ZMSGID>(s_msgInventory), &inventory, nullptr);
        if (!inventory)
            return false;
        Glacier::RefRun run;
        inventory->RunInitNxtRef(&run);
        auto ref = inventory->RunNxtRef(&run);
        while (run)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (geom && geom->IsDerivedFrom<Glacier::ZItem>())
            {
                char name[256] = {}, last[256] = {};
                const char* candidate;
                if (templateName)
                    candidate = static_cast<Glacier::ZItem*>(geom)->GetItemTemplate()->Name();
                else
                {
                    std::strcpy(name, geom->Name());
                    for (char* token = std::strtok(name, "!"); token; token = std::strtok(nullptr, "!"))
                        std::strcpy(last, token);
                    candidate = last;
                }
                if (Glacier::cstrcmp(item, candidate))
                    return true;
            }
            ref = inventory->RunNxtRef(&run);
        }
        return false;
    }
    bool CDoorBase::IsLocked() const { return (m_Flags & Locked) != 0; }
    void CDoorBase::Lock() { m_Flags |= Locked; }
    void CDoorBase::Unlock() { m_Flags &= ~Locked; }
    const Glacier::REFTAB* CDoorBase::GetProtectors() const { return m_pProtectors; }
    EDoorState CDoorBase::GetState() const { return m_eDoorState; }
    float CDoorBase::GetPercentOpen() const { return m_fPercentOpen; }
    bool CDoorBase::RequestOpen(Glacier::ZGEOM* user)
    {
        Glacier::ZVector3 position{};
        if (user)
            user->GetRootPoint(position);
        if (m_Flags & BeingLockpicked)
        {
            auto* player = Glacier::g_pGameData->GetPlayer(0);
            GetBaseGeom().SendCommand(player->GetRef(), static_cast<Glacier::ZMSGID>(s_msgPickStop), nullptr);
        }
        auto& geom = GetBaseGeom();
        geom.GetLocalPoint(position);
        position = geom.Cen() - position;
        const float side = Glacier::vdot(position, GetRefNormal());
        if (m_Flags & 0x100u)
        {
            m_Flags &= ~0x100u;
            m_fOpenTime = m_fNormalOpenTime * 0.5f;
        }
        else
            UpdateOpenTime(user);
        if (m_eDoorState == EDoorState::Closed || m_eDoorState == EDoorState::Closing)
        {
            int direction;
            if (m_eDoorState == EDoorState::Closing)
                direction = m_fPercentOpen >= 0.0f ? 1 : -1;
            else
            {
                if (m_eOpenDirection == EOpenDirection::Towards)
                    direction = side >= 0.0f ? -1 : 1;
                else
                    direction = m_eOpenDirection != EOpenDirection::In
                        && (m_eOpenDirection == EOpenDirection::Out || side < 0.0f) ? -1 : 1;
                if (static_cast<uint32_t>(m_eOpenDirection) <= 1u && BlockingObject(direction) && !BlockingObject(-direction))
                    direction = -direction;
            }
            m_Flags = user && user->IsDerivedFrom<ZHitman3>() ? m_Flags | 2u : m_Flags & ~2u;
            Open(direction);
            if (m_pProtectors && m_pProtectors->Count())
            {
                const auto message = Glacier::g_pEngineData->RegisterZMsg("DoorProtectOpen", 0, __FILE__, __LINE__);
                const auto doorRef = geom.GetRef();
                Glacier::REFTAB snapshot(2, 0);
                Glacier::RefRun run;
                m_pProtectors->RunInitNxtRef(&run);
                auto ref = m_pProtectors->RunNxtRef(&run);
                while (run)
                {
                    snapshot.Add(ref);
                    ref = m_pProtectors->RunNxtRef(&run);
                }
                snapshot.RunInitNxtRef(&run);
                ref = snapshot.RunNxtRef(&run);
                bool remainedOpening = false;
                while (run)
                {
                    Glacier::ZREF payload[2] = {doorRef, user ? user->GetRef() : 0};
                    geom.SendCommand(ref, message, payload);
                    remainedOpening = m_eDoorState == EDoorState::Opening;
                    ref = snapshot.RunNxtRef(&run);
                }
                if (remainedOpening)
                    return false;
            }
            return true;
        }
        if (m_eDoorState == EDoorState::CloseWait)
            m_fPauseEnd = static_cast<float>((Glacier::g_pSysInterface->FrameTime.secs + 5120) * 0.0009765625);
        return true;
    }
    bool CDoorBase::RequestClose(Glacier::ZGEOM* user)
    {
        if (!CanClose(user))
            return false;
        m_fPauseEnd = 0;
        UpdateOpenTime(user);
        if (m_eDoorState != EDoorState::Open && m_eDoorState != EDoorState::Opening && m_eDoorState != EDoorState::CloseWait)
            return false;
        Close();
        return true;
    }
    bool CDoorBase::RequestUnlock(Glacier::ZGEOM* user) { if (!CanUnlock(user)) return false; Unlock(); return true; }
    bool CDoorBase::RequestLock(Glacier::ZGEOM* user) { if (!CanLockUnlock(user)) return false; Lock(); return true; }
    bool CDoorBase::DoItSlow(Glacier::ZGEOM*) const { return (m_Flags & OpenSlow) != 0; }
    void CDoorBase::SetPause(float duration)
    {
        const auto ticks = static_cast<int32_t>(duration * -1024.0f);
        m_fPauseEnd = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs - ticks) * (1.0f / 1024.0f);
    }
    void CDoorBase::UnPause() { m_fPauseEnd = 0.0f; }
    void CDoorBase::FrameUpdate()
    {
        if (Glacier::g_pSysInterface->FrameTime.secs < static_cast<int32_t>(m_fPauseEnd * 1024.0f))
            return;
        CheckForNearbyUserTimeouts();
        const float oldPercent = m_fPercentOpen;
        float percent = oldPercent;
        const float step = static_cast<float>(m_lOpenedDirection) / m_fOpenTime
            * Glacier::g_pSysInterface->DeltaFrameTime;
        switch (m_eDoorState)
        {
        case EDoorState::Opening:
            percent += step;
            if ((step < 0.0f && percent <= -1.0f) || (step > 0.0f && percent >= 1.0f))
            {
                percent = step < 0.0f ? -1.0f : 1.0f;
                if (m_fOpenTime == m_fNormalOpenTime * 0.5f && m_eDoorType == EDoorType::Normal)
                {
                    m_fOpenTime = m_fSlowOpenTime;
                    m_eDoorState = EDoorState::Swinging;
                    m_fSwingStartTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) / 1024.0f;
                }
                else
                    OnOpened();
            }
            break;
        case EDoorState::Closing:
            percent -= step;
            if (percent * oldPercent <= 0.0f)
                percent = 0.0f;
            break;
        case EDoorState::CloseWait:
            if (BlockingObject(0) || KeepDoorOpen())
                SetPause(5.0f);
            else
                Close();
            break;
        case EDoorState::Swinging:
            if (Glacier::g_pSysInterface->FrameTime.secs
                < static_cast<int32_t>((m_fSwingStartTime + 0.25f) * 1024.0f))
                percent = -step + percent;
            else
            {
                percent += step;
                if (step < 0.0f && percent <= -1.0f)
                {
                    percent = -1.0f;
                    OnOpened();
                }
                else if (step > 0.0f && percent >= 1.0f)
                {
                    percent = 1.0f;
                    m_fSwingStartTime = 0.0f;
                    OnOpened();
                }
            }
            break;
        default:
            GetBaseEvent()->DeactivateFrameUpdate();
            break;
        }
        Glacier::RefRun run;
        m_DoorParts.RunInitNxtRef(&run);
        while (auto* part = m_DoorParts.RunNxtRefPtr(&run))
        {
            const float allowed = reinterpret_cast<CDoorAnim*>(part[1])->CheckAnimate(m_fPercentOpen, percent);
            if (percent > m_fPercentOpen)
            {
                if (percent > allowed)
                    percent = allowed;
            }
            else if (percent < allowed)
                percent = allowed;
        }
        SetPercentOpen(percent);
        if (m_eDoorState == EDoorState::Closing && percent == 0.0f)
            OnClosed();
        if (m_eSoundState == ESoundState::Open && percent >= -0.2f && percent <= 0.2f
            && m_fPercentOpen != 1.0f && m_fPercentOpen != 0.0f)
        {
            OpenSound();
            m_eSoundState = ESoundState::Default;
        }
        else if (m_eSoundState == ESoundState::Close && percent >= -0.8f && percent <= 0.8f
            && m_fPercentOpen != 1.0f && m_fPercentOpen != 0.0f)
        {
            CloseSound();
            m_eSoundState = ESoundState::Default;
        }
        if (m_fPercentOpen != 1.0f && m_fPercentOpen != 0.0f)
        {
            if (oldPercent == m_fPercentOpen)
            {
                StopSound(m_rFirstSound);
                m_rFirstSound = 0;
                StopSound(m_rSecondSound);
                m_rSecondSound = 0;
            }
            else
            {
                // PC 0x5B9BB4 / 0x5B9C25 really use these disjoint bounds.
                if (m_eDoorState == EDoorState::Opening && percent >= 0.2f && percent <= -0.2f)
                {
                    if ((m_eStartSoundState == ESoundState::Serial || m_eStartSoundState == ESoundState::Parallel)
                        && !m_rFirstSound)
                        m_rFirstSound = PlaySound(m_sndOpen);
                    if (m_eStartSoundState == ESoundState::Parallel && !m_rSecondSound)
                        m_rSecondSound = PlaySound(m_sndOpenLoop);
                }
                if ((m_eDoorState == EDoorState::Opening || m_eDoorState == EDoorState::Closing)
                    && percent >= 0.8f && percent <= -0.8f)
                {
                    if ((m_eStartSoundState == ESoundState::Serial || m_eStartSoundState == ESoundState::Parallel)
                        && !m_rFirstSound)
                        m_rFirstSound = PlaySound(m_sndClose);
                    if (m_eStartSoundState == ESoundState::Parallel && !m_rSecondSound)
                        m_rSecondSound = PlaySound(m_sndCloseLoop);
                }
            }
        }
        AdjustOpenness(m_fPercentOpen, m_fSoundInsulation);
    }
    void CDoorBase::GetInitialState(EInitialDoorState& state)
    {
        state = IsLocked() ? EInitialDoorState::Locked
                           : (m_eDoorState == EDoorState::Open ? EInitialDoorState::Open : EInitialDoorState::Closed);
    }
    void CDoorBase::SetInitialState(const EInitialDoorState& state)
    {
        m_eDoorState = state == EInitialDoorState::Open ? EDoorState::Open : EDoorState::Closed;
        if (state == EInitialDoorState::Locked)
            Lock();
        else
            Unlock();
    }

    void CDoorBase::GetAutoClose(bool& value) { value = (m_Flags & AutoClose) != 0; }
    void CDoorBase::SetAutoClose(const bool& value) { m_Flags = value ? m_Flags | AutoClose : m_Flags & ~AutoClose; }
    void CDoorBase::GetHideAction(bool& value) { value = (m_Flags & (1u << 5)) != 0; }
    void CDoorBase::SetHideAction(const bool& value) { m_Flags = value ? m_Flags | (1u << 5) : m_Flags & ~(1u << 5); }
    void CDoorBase::GetIgnoreBlockObj(bool& value) { value = (m_Flags & (1u << 7)) != 0; }
    void CDoorBase::SetIgnoreBlockObj(const bool& value) { m_Flags = value ? m_Flags | (1u << 7) : m_Flags & ~(1u << 7); }
    void CDoorBase::GetSyncSound(bool& value) { value = (m_Flags & (1u << 6)) != 0; }
    void CDoorBase::SetSyncSound(const bool& value) { m_Flags = value ? m_Flags | (1u << 6) : m_Flags & ~(1u << 6); }
    void CDoorBase::GetKeyHole(bool& value) { value = (m_Flags & (1u << 4)) != 0; }
    void CDoorBase::SetKeyHole(const bool& value) { m_Flags = value ? m_Flags | (1u << 4) : m_Flags & ~(1u << 4); }

    void CDoorBase::UpdateOpenTime(Glacier::ZGEOM* user)
    {
        if (user && user->IsDerivedFrom<ZHitman3>())
        {
            auto* player = static_cast<ZHitman3*>(Glacier::g_pGameData->GetPlayer(0));
            ZASSERT(player);
            if (player->IsSneaking())
            {
                m_fOpenTime = m_fSlowOpenTime;
                m_Flags |= 0x600u;
                return;
            }
            if (!player->IsRunning() && (!player->m_bUseAction || !player->ZHM3InputControl::m_Movements.m_bRun))
            {
                m_fOpenTime = m_fSlowOpenTime;
                m_Flags = (m_Flags & ~0x600u) | 0x200u;
                return;
            }
        }
        m_fOpenTime = m_fNormalOpenTime;
        m_Flags &= ~0x600u;
    }

    bool CDoorBase::AdvancePickLock(Glacier::ZGEOM* user)
    {
        m_fPickLockProgress += Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        // PC reuses the argument's stack slot for the threshold; invalid lockability values leave its bits untouched.
        float threshold;
        const uintptr_t argumentBits = reinterpret_cast<uintptr_t>(user);
        static_assert(sizeof(uintptr_t) == sizeof(float));
        std::memcpy(&threshold, &argumentBits, sizeof(threshold));
        if (m_eLockPickable == ELockPickable::Hard)
            threshold = static_cast<float>(static_cast<ZHitman3*>(user)->m_fLockPickTimeMultiplier * 0.7);
        else if (m_eLockPickable == ELockPickable::Easy)
            threshold = static_cast<float>(static_cast<ZHitman3*>(user)->m_fLockPickTimeMultiplier * 0.3);
        sSuitcaseItem lockpick;
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3Lockpick, lockpick))
        {
            if (lockpick.m_lUpgradeMask & 4u)
                threshold *= 0.75f;
            else if (lockpick.m_lUpgradeMask & 0x100u)
                threshold *= 0.5f;
        }
        return threshold <= m_fPickLockProgress;
    }

    void CDoorBase::GetKeyholePosition(Glacier::ZVector3& position)
    {
        Glacier::ZVector3 up(0.0f, 1.0f, 0.0f);
        if (m_DoorParts.Count() == 1)
        {
            auto* part = Glacier::ZGEOM::RefToPtr(m_DoorParts.GetRefNr(0));
            ZASSERT(part);
            Glacier::ZVector3 center, size;
            part->GetCen(center);
            part->GetSize(size);
            const auto minimum = center - size;
            part->GetRootVect(center);
            DoorLocalVector(GetBaseGeom(), center);
            DoorLocalVector(GetBaseGeom(), up);
            Glacier::ZVector3 cross;
            Glacier::vcross(cross, GetRefNormal(), up);
            const double twiceProjection = 2.0 * Glacier::vdot(center, cross);
            const float projection = static_cast<float>(twiceProjection >= 0.0 ? twiceProjection - 10.0 : twiceProjection + 10.0);
            Glacier::vscalar(cross, projection);
            GetBaseGeom().GetRootVect(cross);
            cross.y = minimum.y + 90.0f;
            position = cross;
            DoorLocalVector(*part, position);
            part->GetRootPoint(position);
            GetBaseGeom().GetLocalPoint(position);
        }
        else
        {
            GetBaseGeom().GetCen(position);
            position.y = position.y - GetBaseGeom().Size().y + 90.0f;
        }
    }

    void CDoorBase::GetPeekKeyholeRequest(SPeekKeyHoleRequest& request)
    {
        if (m_eDoorState != EDoorState::Closed)
        {
            request.bDeny = true;
            return;
        }
        request.bDeny = false;
        if (request.rPeeker)
        {
            Glacier::ZVector3 up(0.0f, 1.0f, 0.0f), position;
            GetKeyholePosition(position);
            DoorLocalVector(GetBaseGeom(), up);
            auto* peeker = Glacier::ZGEOM::RefToPtr(request.rPeeker);
            ZASSERT(peeker);
            Glacier::ZVector3 peekerPos{};
            peeker->GetRootPoint(peekerPos);
            GetBaseGeom().GetLocalPoint(peekerPos);
            Glacier::ZVector3 normal(GetRefNormal());
            Glacier::ZMat3x3 mat;
            if (Glacier::vdot(peekerPos, normal) <= 0.0f)
            {
                Glacier::vaddscalar(position, position, normal, 10.0f);
                Glacier::createmat(mat, normal, up);
            }
            else
            {
                Glacier::vaddscalar(position, position, normal, -10.0f);
                Glacier::vneg(normal);
                Glacier::createmat(mat, normal, up);
            }
            GetBaseGeom().GetRootMatPos(mat, position);
            request.mCamMat = mat;
            request.vCamPos = position;
        }
    }

    void CDoorBase::ForceFastCloseDoor()
    {
        m_fPercentOpen = 0.0f;
        Glacier::RefRun run;
        m_DoorParts.RunInitNxtRef(&run);
        while (auto* part = m_DoorParts.RunNxtRefPtr(&run))
            reinterpret_cast<CDoorAnim*>(part[1])->Animate(m_fPercentOpen);
        OnClosed();
        AdjustOpenness(m_fPercentOpen, m_fSoundInsulation);
    }

    int32_t CDoorBase::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        if (command == 0x82A)
        {
            RequestClose(data ? Glacier::ZGEOM::RefToPtr(*static_cast<Glacier::ZREF*>(data)) : nullptr);
            return 0;
        }
        if (command == 0x82B)
        {
            Close();
            return 0;
        }
        if (command == 0x82F)
        {
            auto* user = data ? Glacier::ZGEOM::RefToPtr(*static_cast<Glacier::ZREF*>(data)) : nullptr;
            if (!user || !IsLocked())
                RequestOpen(user);
            else if (CanUnlock(user))
            {
                RequestOpen(user);
                if (user->IsDerivedFrom<ZHitman3>())
                    Unlock();
            }
            else if (user->IsDerivedFrom<Glacier::ZCTRLIKLNKOBJ>())
                static_cast<Glacier::ZCTRLIKLNKOBJ*>(user)->GetController();
            return 0;
        }
        if (IsMessage(s_msgOperateDoor, command))
            return 0;
        if (IsMessage(s_msgRequestDoorInfo, command))
        {
            auto& request = *static_cast<SDoorInfoRequest*>(data);
            request.eDoorState = m_eDoorState;
            request.bLocked = IsLocked();
            request.bKeyHole = (m_Flags & 0x10u) != 0;
            request.szKeyName = m_szKeyCard.c_str();
            request.rKeyCardReader = m_rKeyCardReader;
            request.rKeyCardReader2 = m_rKeyCardReader2;
            request.vReferenceNormal = Glacier::ZVector3(GetRefNormal());
            request.vRootNormal = m_vRootNormal;
            request.bLockPickable = m_eLockPickable != ELockPickable::Impossible;
        }
        else if (IsMessage(s_msgPreventOpen, command))
            Close();
        else if (IsMessage(s_msgProjectileHit, command))
        {
            const auto& hit = *static_cast<Glacier::SHitInfo*>(data);
            auto position = hit.pColi->cp;
            GetBaseGeom().GetLocalPoint(position);
            Glacier::ZVector3 keyhole;
            GetKeyholePosition(keyhole);
            position -= keyhole;
            if (position.Length() < 20.0f && (m_eDoorState == EDoorState::Closed || m_eDoorState == EDoorState::Closing))
            {
                if (m_eShotResponse == EShotResponse::Open)
                {
                    Unlock();
                    m_Flags |= 0x100u;
                    RequestOpen(Glacier::ZGEOM::RefToPtr(hit.rWeaponOwner));
                }
                else if (m_eShotResponse == EShotResponse::Unlock)
                {
                    if (!IsLocked())
                    {
                        m_Flags |= 0x100u;
                        RequestOpen(Glacier::ZGEOM::RefToPtr(hit.rWeaponOwner));
                    }
                    if (IsLocked())
                        Unlock();
                }
            }
        }
        else if (IsMessage(s_msgDoorStatus, command))
            *static_cast<EDoorState*>(data) = m_eDoorState;
        else if (IsMessage(s_msgDoorProtect, command))
        {
            if (data)
                AddProtector(*static_cast<Glacier::ZREF*>(data));
        }
        else if (IsMessage(s_msgDoorUnprotect, command))
        {
            if (m_pProtectors)
                m_pProtectors->RemoveIfExists(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data)));
        }
        else if (IsMessage(s_msgLock, command))
            Lock();
        else if (IsMessage(s_msgUnlock, command))
            Unlock();
        else if (IsMessage(s_msgPickRequest, command))
        {
            auto& request = *static_cast<SDoorPickLockRequest*>(data);
            auto* user = Glacier::ZGEOM::RefToPtr(request.rPicker);
            if (m_eLockPickable != ELockPickable::Impossible && IsLocked() && !CanUnlock(user))
            {
                if (IsLocked() && (m_eDoorState == EDoorState::Open || m_eDoorState == EDoorState::Opening))
                {
                    Unlock();
                    m_pAction->Show();
                    request.bUnlocked = true;
                }
                else if (request.bAdvance)
                {
                    request.bUnlocked = false;
                    if ((m_Flags & BeingLockpicked) && AdvancePickLock(user))
                    {
                        m_pAction->Show();
                        Unlock();
                        RequestOpen(Glacier::ZGEOM::RefToPtr(request.rPicker));
                        m_Flags &= ~BeingLockpicked;
                        request.bUnlocked = true;
                    }
                }
            }
            else
            {
                request.bUnlocked = true;
                if (IsLocked() && CanUnlock(user))
                    m_pAction->Show();
            }
        }
        else if (IsMessage(s_msgPickStart, command))
            m_Flags |= BeingLockpicked;
        else if (IsMessage(s_msgPickReset, command))
        {
            m_fPickLockProgress = 0.0f;
            m_Flags &= ~BeingLockpicked;
        }
        else if (IsMessage(s_msgPeekRequest, command))
            GetPeekKeyholeRequest(*static_cast<SPeekKeyHoleRequest*>(data));
        else if (IsMessage(s_msgKeyholePos, command))
            GetKeyholePosition(*static_cast<Glacier::ZVector3*>(data));
        else if (IsMessage(s_msgSoundStopped, command))
        {
            const auto& notification = *static_cast<Glacier::SSndMsg*>(data);
            if (notification.rSound == m_sndOpen)
            {
                if (m_eStartSoundState == ESoundState::Serial)
                    m_rSecondSound = PlaySound(m_sndOpenLoop);
            }
            else if (notification.rSound == m_sndClose)
            {
                if (m_eStartSoundState == ESoundState::Serial)
                    m_rSecondSound = PlaySound(m_sndCloseLoop);
            }
            else if ((notification.rSound == m_sndOpened || notification.rSound == m_sndClosed)
                && m_eStopSoundState == ESoundState::Parallel)
                StopSound(m_rSecondSound);
        }
        else if (IsMessage(s_msgLockability, command))
            m_eLockPickable = static_cast<ELockPickable>(reinterpret_cast<uintptr_t>(data));
        else if (IsMessage(s_msgRegisterReader, command))
        {
            if (!m_rKeyCardReader)
                m_rKeyCardReader = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
            else if (!m_rKeyCardReader2)
                m_rKeyCardReader2 = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
        }
        else if (IsMessage(s_msgIgnoreBlocking, command))
            m_Flags = (m_Flags & ~0x80u) | ((static_cast<uint16_t>(*static_cast<uint8_t*>(data)) & 1u) << 7);
        else if (IsMessage(s_msgLinkedDoor, command))
            m_rLinkedDoor = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
        else if (IsMessage(s_msgLinkedBlocked, command))
        {
            auto& request = *static_cast<SDoorBlockedRequest*>(data);
            auto* blocker = BlockingObject(request.iDirection);
            request.rBlocker = blocker ? blocker->GetGeom()->GetRef() : 0;
        }
        else if (IsMessage(s_msgLinkedPercent, command))
            *static_cast<float*>(data) = m_fPercentOpen;
        else if (IsMessage(s_msgCanUnlock, command))
            *static_cast<bool*>(data) = CanUnlock(static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3);
        else if (IsMessage(s_msgRegisterUser, command))
        {
            ZASSERT(data);
            auto& request = *static_cast<SDoorUserInfo*>(data);
            RegisterNearbyUser(request.pUser, request.lDirection & 1u, (request.lKeepDoorOpen & 1u) != 0);
        }
        else if (IsMessage(s_msgUnregisterUser, command))
        {
            ZASSERT(data);
            UnregisterNearbyUser(static_cast<Glacier::ZGEOM*>(data));
        }
        else if (IsMessage(s_msgUserInFront, command))
        {
            ZASSERT(data);
            auto& request = *static_cast<SDoorUserInfo*>(data);
            GetUserInFrontOfMe(request.pUser, request);
        }
        else if (IsMessage(s_msgForceClose, command))
            ForceFastCloseDoor();
        else if (IsMessage(s_msgAutoClose, command))
            m_Flags ^= (m_Flags ^ (4u * *static_cast<uint8_t*>(data))) & 4u;
        else if (IsMessage(s_msgPenetrate, command))
        {
            auto& request = *static_cast<SDoorPenetrationRequest*>(data);
            if (request.pWeapon)
            {
                int ammunition = 0;
                if (request.pWeapon->IsDerivedFrom<ZHM3ItemWeaponCustom>())
                {
                    auto* weapon = static_cast<ZHM3ItemWeaponCustom*>(request.pWeapon);
                    ammunition = weapon->HasUpgrade(4) ? 1 : weapon->HasUpgrade(2) ? 2 : 0;
                }
                else
                {
                    const char* ammo = static_cast<Glacier::ZItemWeapon*>(request.pWeapon)->GetAmmoTemplate()->Name();
                    if (!stricmp(ammo, "Ammo_Magnum_01") || !stricmp(ammo, "Ammo_Magnum_02"))
                        ammunition = 1;
                }
                if (m_ePenetrableBy == EPenetrableBy::All)
                {
                    --request.iPenetrationCount;
                    request.bCanPenetrate = true;
                }
                else if (m_ePenetrableBy != EPenetrableBy::Nothing && ammunition)
                    request.bCanPenetrate = request.iPenetrationCount < (ammunition == 1 ? 2 : 3);
                else
                    request.bCanPenetrate = false;
            }
        }
        return 0;
    }
}
