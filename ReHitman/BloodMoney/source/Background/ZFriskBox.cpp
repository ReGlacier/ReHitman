#include <BloodMoney/Background/ZFriskBox.h>
#include <BloodMoney/Background/ZModifiableCloth.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    using namespace Glacier;
    RE_VERIFY_OFFSET(ZHitman3, m_pCurrentSuit, 0xFD0);
    RE_VERIFY_OFFSET(ZHM3Actor, m_tFriskBoxIntrusionStartTime, 0x9A4);
    namespace
    {
        ZHM3GameData& GameData() { return *static_cast<ZHM3GameData*>(g_pGameData); }
        float Now() { return static_cast<float>(static_cast<double>(g_pSysInterface->FrameTime.secs) / 1024.0); }
        double Distance(const ZVector3& a, const ZVector3& b)
        {
            const auto d = a - b;
            return std::sqrt(static_cast<double>(d.y) * d.y + static_cast<double>(d.z) * d.z + static_cast<double>(d.x) * d.x);
        }
        ZVector3 RootPosition(ZGEOM* geom)
        {
            ZVector3 position;
            geom->GetRootPoint(position);
            return position;
        }
        ZREF RefOf(ZGEOM* geom) { return ZGeomBuffer::Instance().GeomPtrToRef(geom); }
        ZREF SuitRef(ZGEOM* geom)
        {
            ZASSERT(geom->IsDerivedFrom<ZHitman3>());
            return RefOf(static_cast<ZHitman3*>(geom)->m_pCurrentSuit);
        }
        ZItem* SuitcaseItem(ZREF reference)
        {
            ZASSERT(reference);
            auto* geom = ZGEOM::RefToPtr(reference);
            ZASSERT(geom->IsDerivedFrom<ZItem>());
            return static_cast<ZItem*>(geom);
        }
        void AddSurrendAction(ZFriskBox* box, ZGEOM* guard, ZREF reference)
        {
            if (box->IsSurrendWeaponEnabled() && !box->GetSurrendWeaponAction(guard))
            {
                constexpr const char* name = "AllLevels/Actions/Surrend Weapons";
                auto* action = ZAction::AddAction(guard, name, name, AT_SURRENDWEAPON, 2123, reference, 100, 0);
                ZASSERT(action);
                action->m_msgActionHide = 2124;
                action->m_msgActionShow = 2125;
                action->Hide();
            }
        }
    }

    STATIC_CLASS_VAR_IMPL(ZFriskBox, ZMessageResolver, s_msgFriskAccessDenied, 0x009AF4C4, ZMessageResolver{"FriskAccessDenied"});
    STATIC_CLASS_VAR_IMPL(ZFriskBox, ZMessageResolver, s_msgDoorProtect, 0x009AF4D0, ZMessageResolver{"DoorProtect"});
    STATIC_CLASS_VAR_IMPL(ZFriskBox, ZMessageResolver, s_msgDoorProtectOpen, 0x009AF4E8, ZMessageResolver{"DoorProtectOpen"});

    sConfiscatedSuitcase::sConfiscatedSuitcase()
        : m_vPosition(), m_rSuitcase(0), m_bPlaced(false), m_fTime(Now()) {}
    sConfiscatedSuitcase::sConfiscatedSuitcase(ZREF reference)
        : m_rSuitcase(reference), m_bPlaced(false), m_fTime(Now())
    {
        ZMat3x3 matrix;
        static_cast<ZItem*>(ZGEOM::RefToPtr(reference))->GetItemRootTM(matrix, m_vPosition);
    }

    ZFriskBox::ZFriskBox(const char* name, ZBaseGeom* baseGeom)
        : ZSTDOBJ(name, baseGeom), m_fOuterExtra10(50.0f), m_fOuterExtra14(50.0f), m_fOuterExtra18(50.0f),
          m_Guards(2, 0), m_IgnoredHMA(2, 0), m_ForbiddenHMA(2, 0), m_ModifiableCloths(2, 0),
          m_Refs8C(2, 0), m_IgnoredWeapons(2, 0), m_Access(2, 2), m_Vars(Enabled | SurrendWeapon),
          m_vBoxSize(100.0f), m_eFriskOp(eFriskOp_Attack), m_vOuterBoxSize(150.0f, 100.0f, 150.0f), m_vHalfBoxSize()
    {
        EnableClassCall(0x10);
    }
    ZFriskBox::~ZFriskBox() = default;
    const RTP::ZPropertyInfo& ZFriskBox::GetProperties() const { return Info; }
    uint32_t ZFriskBox::GetObjectId() const { return m_Id; }
    void ZFriskBox::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    ZGEOMCLASSINFO* ZFriskBox::GetOldClassInfo() const { return m_OldClassInfo; }
    uint32_t ZFriskBox::GetClassId() { return m_Id; }

    bool ZFriskBox::PostLoad(ISerializerStream& stream)
    {
        Display(true);
        m_vHalfBoxSize = m_vBoxSize;
        m_vHalfBoxSize.z *= 0.5f;
        m_vOuterBoxSize = {(m_vBoxSize.x + m_vBoxSize.x + m_fOuterExtra18 + m_fOuterExtra10) * 0.5f,
            m_vBoxSize.y, (m_vBoxSize.z + m_fOuterExtra14) * 0.5f};
        if (stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
            stream.Exchange("Vars", m_Vars);
        return true;
    }
    void ZFriskBox::PostSave(ISerializerStream& stream) { stream.Exchange("Vars", m_Vars); }
    void ZFriskBox::CalcCenSize()
    {
        SetSize(m_vBoxSize);
        const auto& size = BaseGeom()->m_vSize;
        SetRadius(static_cast<float>(std::sqrt(static_cast<double>(size.x) * size.x
            + static_cast<double>(size.y) * size.y + static_cast<double>(size.z) * size.z) + 1.0));
    }
    bool ZFriskBox::CheckPointInside(ZVector3& position, float distance)
    {
        return m_vBoxSize.x - distance >= std::fabs(position.x)
            && m_vBoxSize.y - distance >= std::fabs(position.y)
            && m_vBoxSize.z - distance >= std::fabs(position.z);
    }
    void ZFriskBox::CopyData(const ZGEOM* source)
    {
        ZGEOM::CopyData(source);
        auto* box = static_cast<const ZFriskBox*>(source);
        m_vBoxSize = box->m_vBoxSize;
        SetSize(m_vBoxSize);
        RefRun run;
        box->m_Guards.RunInitNxtRef(&run);
        for (auto ref = box->m_Guards.RunNxtRef(&run); run; ref = box->m_Guards.RunNxtRef(&run))
            m_Guards.Add(ref);
        Display(true);
    }
    void ZFriskBox::PostClassInit2()
    {
        InitFriskBox();
        ZGEOM::PostClassInit2();
    }
    void ZFriskBox::InitFriskBox()
    {
        if (!m_Guards.Count())
        {
            DisableClassCall(0x10);
            return;
        }
        RefRun run;
        m_Guards.RunInitNxtRef(&run);
        for (auto ref = m_Guards.RunNxtRef(&run); run; ref = m_Guards.RunNxtRef(&run))
        {
            if (auto* guard = ZGEOM::RefToPtr(ref))
            {
                if (!GameData().m_FriskGuards.Exists(ref))
                    *GameData().m_FriskGuards.Add(ref) = GetRef();
                AddSurrendAction(this, guard, ref);
            }
        }
        if (m_rProtectedDoor)
        {
            auto ref = GetRef();
            ZASSERT(s_msgDoorProtect);
            SendCommand(m_rProtectedDoor, static_cast<ZMSGID>(s_msgDoorProtect), &ref);
        }
    }

    void ZFriskBox::AddGuardToFriskBox(ZREF reference)
    {
        if (!m_Guards.Exists(reference))
        {
            m_Guards.Add(reference);
            auto* guard = ZGEOM::RefToPtr(reference);
            if (!GameData().m_FriskGuards.Exists(reference))
                *GameData().m_FriskGuards.Add(reference) = GetRef();
            AddSurrendAction(this, guard, reference);
        }
        if (m_Guards.Count() == 1)
            EnableClassCall(0x10);
    }
    void ZFriskBox::RemoveGuardFromFriskBox(ZREF reference)
    {
        if (!m_Guards.Count())
            return;
        if (m_Guards.Exists(reference))
        {
            m_Guards.Remove(reference);
            if (GameData().m_FriskGuards.Exists(reference))
                GameData().m_FriskGuards.Remove(reference);
            auto* guard = ZGEOM::RefToPtr(reference);
            if (auto* action = GetSurrendWeaponAction(guard))
                guard->RemoveEventFromList(action);
        }
        if (!m_Guards.Count())
            DisableClassCall(0x10);
    }
    ZAction* ZFriskBox::GetSurrendWeaponAction(ZGEOM* guard)
    {
        ZASSERT(guard);
        if (!guard->ChkEvents() || guard->m_pExData == reinterpret_cast<ExGeomData*>(-2))
            return nullptr;
        auto& events = guard->m_pExData->_Events;
        ZGeomEventListBuffers::ValueRun run;
        events.InitValueRun(run);
        while (!run.m_bFin)
        {
            auto* event = ZEventBase::RefToPtr(events.GetValueFromValueRun(run));
            if (event && event->EventName() && strcasecmp(event->EventName(), "Action") == 0)
            {
                auto* action = static_cast<ZAction*>(event);
                if (action->m_eType == AT_SURRENDWEAPON)
                    return action;
            }
            events.NextValueRun(run);
        }
        return nullptr;
    }
    bool ZFriskBox::IsIgnoredWeapon(ZREF reference)
    {
        auto* geom = ZGEOM::RefToPtr(reference);
        ZASSERT(geom);
        if ((geom->IsDerivedFrom<ZItem>() && !geom->IsDerivedFrom<ZHM3ItemWeapon>())
            || (geom->IsDerivedFrom<ZItemTemplate>() && !geom->IsDerivedFrom<ZHM3ItemTemplateWeapon>()))
            return true;
        if (!m_IgnoredWeapons.Count())
            return false;
        auto* itemTemplate = static_cast<ZItem*>(ZGEOM::RefToPtr(reference))->GetItemTemplate();
        const auto templateRef = RefOf(itemTemplate);
        return m_IgnoredWeapons.Exists(reference) || m_IgnoredWeapons.Exists(templateRef);
    }

    bool ZFriskBox::IsEnabled() const { return (m_Vars & Enabled) != 0; }
    void ZFriskBox::SetEnabled(bool enabled) { m_Vars = (m_Vars & ~Enabled) | (enabled ? Enabled : 0); }
    bool ZFriskBox::IsSurrendWeaponEnabled() const { return (m_Vars & SurrendWeapon) != 0; }
    bool ZFriskBox::CanPickupWeaponsItems() const { return (m_Vars & PickupWeaponsItems) != 0; }
    void ZFriskBox::SetHitmansSuitcaseChecked(bool checked) { m_Vars = (m_Vars & ~SuitcaseChecked) | (checked ? SuitcaseChecked : 0); }
    void ZFriskBox::GetEnableSurrendWeapon(bool& value) { value = IsSurrendWeaponEnabled(); }
    void ZFriskBox::SetEnableSurrendWeapon(const bool& value) { m_Vars = (m_Vars & ~SurrendWeapon) | (value ? SurrendWeapon : 0); }
    void ZFriskBox::GetEnablePickupWeaponsItems(bool& value) { value = CanPickupWeaponsItems(); }
    void ZFriskBox::SetEnablePickupWeaponsItems(const bool& value) { m_Vars = (m_Vars & ~PickupWeaponsItems) | (value ? PickupWeaponsItems : 0); }
    void ZFriskBox::GetscaleX(float& value) { value = m_vBoxSize.x; }
    void ZFriskBox::SetscaleX(const float& value) { m_vBoxSize.x = value; }
    void ZFriskBox::GetscaleY(float& value) { value = m_vBoxSize.y; }
    void ZFriskBox::SetscaleY(const float& value) { m_vBoxSize.y = value; }
    void ZFriskBox::GetscaleZ(float& value) { value = m_vBoxSize.z; }
    void ZFriskBox::SetscaleZ(const float& value) { m_vBoxSize.z = value; }

    void ZFriskBox::AddSuitcase(ZREF reference)
    {
        SuitcaseItem(reference);
        for (uint32_t i = 0; i < m_AConfSuitCases.Count(); ++i)
            if (m_AConfSuitCases.Get(i)->m_rSuitcase == reference)
                return;
        ZASSERT(m_AConfSuitCases.Count() <= 10);
        sConfiscatedSuitcase suitcase(reference);
        m_AConfSuitCases.Add(&suitcase);
    }
    void ZFriskBox::RemoveSuitcase(ZREF reference)
    {
        SuitcaseItem(reference);
        for (uint32_t i = 0; i < m_AConfSuitCases.Count(); ++i)
        {
            if (m_AConfSuitCases.Get(i)->m_rSuitcase == reference)
            {
                m_AConfSuitCases.Remove(i);
                return;
            }
        }
    }
    void ZFriskBox::SetSuitcasePlaced(ZREF reference)
    {
        auto* item = SuitcaseItem(reference);
        for (;;)
        {
            for (uint32_t i = 0; i < m_AConfSuitCases.Count(); ++i)
            {
                auto* suitcase = m_AConfSuitCases.Get(i);
                if (suitcase->m_rSuitcase == reference)
                {
                    suitcase->m_bPlaced = true;
                    ZMat3x3 matrix;
                    item->GetMainItemRootTM(matrix, suitcase->m_vPosition);
                    return;
                }
            }
            AddSuitcase(reference);
        }
    }
    void ZFriskBox::UpdateSuitcaseStates()
    {
        for (uint32_t i = 0; i < m_AConfSuitCases.Count();)
        {
            const auto* suitcase = m_AConfSuitCases.Get(i);
            auto* item = static_cast<ZItem*>(ZGEOM::RefToPtr(suitcase->m_rSuitcase));
            bool remove;
            if (suitcase->m_bPlaced)
            {
                ZMat3x3 matrix;
                ZVector3 position;
                item->GetMainItemRootTM(matrix, position);
                remove = vdist(position, suitcase->m_vPosition) > 300.0f;
            }
            else
            {
                remove = g_pSysInterface->FrameTime.secs > static_cast<int>((static_cast<double>(suitcase->m_fTime) + 120.0) * 1024.0);
            }
            if (remove)
                m_AConfSuitCases.Remove(i);
            else
                ++i;
        }
    }
    bool ZFriskBox::IsHitmanCarryingConfSuitcase()
    {
        auto* hitman = GameData().m_Hitman3;
        if (!hitman->IsCarryingSuitcase(true))
            return false;
        for (uint32_t i = 0; i < m_AConfSuitCases.Count(); ++i)
        {
            const auto* suitcase = m_AConfSuitCases.Get(i);
            auto* item = static_cast<ZItem*>(ZGEOM::RefToPtr(suitcase->m_rSuitcase));
            if (item->GetItemOwner() && item->GetItemOwner() == hitman
                && static_cast<int>((static_cast<double>(suitcase->m_fTime) + 1.0) * 1024.0) < g_pSysInterface->FrameTime.secs)
                return true;
        }
        return false;
    }
    bool ZFriskBox::PlayFriskOKAnimMirrored(ZREF reference)
    {
        auto* actor = ZGEOM::RefToPtr(reference);
        ZVector3 forward(0.0f, 0.0f, -1.0f);
        GetRootVect(forward);
        auto boxPosition = RootPosition(this);
        ZVector3 left(-50.0f, 0.0f, 0.0f), right(50.0f, 0.0f, 0.0f);
        actor->GetRootPoint(left);
        actor->GetRootPoint(right);
        return Distance(boxPosition, right) <= Distance(boxPosition, left);
    }

    bool ZFriskBox::CheckGeomInsideEnterBox(ZGEOM* geom, float distance)
    {
        ZMat3x3 matrix;
        ZVector3 position, center;
        GetRootTM(matrix, position);
        geom->GetCen(center);
        geom->GetRootPoint(center);
        center -= position;
        vmtmul(center, matrix);
        center.z -= m_vHalfBoxSize.z;
        return m_vHalfBoxSize.x - distance >= std::fabs(center.x)
            && m_vHalfBoxSize.y - distance >= std::fabs(center.y)
            && m_vHalfBoxSize.z - distance >= std::fabs(center.z);
    }
    bool ZFriskBox::CheckGeomInsideExitBox(ZGEOM* geom, float distance)
    {
        ZMat3x3 matrix;
        ZVector3 position, center;
        GetRootTM(matrix, position);
        geom->GetCen(center);
        geom->GetRootPoint(center);
        center -= position;
        vmtmul(center, matrix);
        center.z += m_vHalfBoxSize.z;
        return m_vHalfBoxSize.x - distance >= std::fabs(center.x)
            && m_vHalfBoxSize.y - distance >= std::fabs(center.y)
            && m_vHalfBoxSize.z - distance >= std::fabs(center.z);
    }
    bool ZFriskBox::CheckGeomInsideOuterBox(ZGEOM* geom, float distance)
    {
        ZMat3x3 matrix;
        ZVector3 position, center;
        geom->GetCen(center);
        geom->GetRootPoint(center);
        GetRootTM(matrix, position);
        center -= position;
        vmtmul(center, matrix);
        center -= ZVector3((m_fOuterExtra10 - m_fOuterExtra18) * 0.5f, 0.0f, (m_vBoxSize.z + m_fOuterExtra14) * 0.5f);
        return m_vOuterBoxSize.x - distance >= std::fabs(center.x)
            && m_vOuterBoxSize.y - distance >= std::fabs(center.y)
            && m_vOuterBoxSize.z - distance >= std::fabs(center.z);
    }
    void ZFriskBox::UpdateOuterBox()
    {
        auto* hitman = GameData().m_Hitman3;
        if (!hitman)
            return;
        if (CheckGeomInsideOuterBox(hitman, -10.0f))
        {
            if (!(m_Vars & OuterBox))
            {
                SetHitmansSuitcaseChecked(hitman->IsCarryingSuitcase(false));
                m_Vars |= OuterBox;
            }
        }
        else if (m_Vars & OuterBox)
        {
            m_Vars &= ~OuterBox;
            if (!CheckGeomInsideExitBox(hitman, -10.0f))
            {
                if (GameData().m_rActorFriskingHM)
                    ZGEOM::RefToPtr(GameData().m_rActorFriskingHM)->SendCommand(2126, nullptr, nullptr);
                m_Vars &= ~FriskInitiated;
            }
        }
    }
    void ZFriskBox::UpdateWholeBox()
    {
        auto* hitman = GameData().m_Hitman3;
        if (!hitman)
            return;
        ZVector3 center;
        hitman->GetCen(center);
        hitman->GetRootPoint(center);
        GetLocalPoint(center);
        if (CheckPointInside(center, -10.0f))
            m_Vars |= WholeBox;
        else if (m_Vars & WholeBox)
        {
            m_Vars &= ~WholeBox;
            if ((m_Vars & EnterDirection) && (m_Vars & ExitBox))
                m_Vars &= ~FriskInitiated;
            m_Vars &= ~(EnterDirection | ExitDirection);
        }
    }
    bool ZFriskBox::IsIgnoredHMA(ZGEOM* geom) { return m_IgnoredHMA.Exists(SuitRef(geom)); }
    bool ZFriskBox::IsForbiddenHMA(ZGEOM* geom) { return m_ForbiddenHMA.Exists(SuitRef(geom)); }
    ZREF ZFriskBox::IsHMHasModifiableCloth(ZGEOM* geom)
    {
        ZASSERT(geom->IsDerivedFrom<ZHitman3>());
        if (!m_ModifiableCloths.Count())
            return 0;
        const auto suit = SuitRef(geom);
        RefRun run;
        m_ModifiableCloths.RunInitNxtRef(&run);
        for (auto ref = m_ModifiableCloths.RunNxtRef(&run); run; ref = m_ModifiableCloths.RunNxtRef(&run))
        {
            auto* cloth = static_cast<ZModifiableCloth*>(ZGEOM::RefToPtr(ref));
            if (cloth && cloth->m_rCloth == suit)
                return ref;
        }
        return 0;
    }
    int ZFriskBox::AccesDenied(ZGEOM* geom, bool increment)
    {
        const auto suit = SuitRef(geom);
        if (m_Access.Exists(suit))
        {
            auto* entry = reinterpret_cast<SFriskAccess*>(m_Access.Find(suit));
            if (increment)
                ++entry->iDenied;
            entry->iGranted = 0;
            return entry->iDenied;
        }
        struct Payload { int32_t denied; int32_t granted; };
        auto* entry = reinterpret_cast<Payload*>(m_Access.Add(suit));
        entry->denied = increment ? 1 : 0;
        entry->granted = 0;
        return entry->denied;
    }
    void ZFriskBox::ResetAccessGranted(ZGEOM* geom)
    {
        const auto suit = SuitRef(geom);
        if (m_Access.Exists(suit))
            reinterpret_cast<SFriskAccess*>(m_Access.Find(suit))->iGranted = 0;
        else
        {
            struct Payload { int32_t denied; int32_t granted; };
            *reinterpret_cast<Payload*>(m_Access.Add(suit)) = {0, 0};
        }
    }
    void ZFriskBox::AccessGranted(ZGEOM* geom)
    {
        const auto suit = SuitRef(geom);
        if (m_Access.Exists(suit))
        {
            auto* entry = reinterpret_cast<SFriskAccess*>(m_Access.Find(suit));
            entry->iDenied = 0;
            entry->iGranted = 1;
        }
        else
        {
            struct Payload { int32_t denied; int32_t granted; };
            *reinterpret_cast<Payload*>(m_Access.Add(suit)) = {0, 1};
        }
    }
    bool ZFriskBox::IsAccessGranted(ZGEOM* geom)
    {
        const auto suit = SuitRef(geom);
        if (m_Access.Exists(suit))
            return reinterpret_cast<SFriskAccess*>(m_Access.Find(suit))->iGranted == 1;
        struct Payload { int32_t denied; int32_t granted; };
        *reinterpret_cast<Payload*>(m_Access.Add(suit)) = {0, 0};
        return false;
    }
    void ZFriskBox::SendDirectIntrudedPerception(ZGEOM* guard)
    {
        auto* hitman = GameData().m_Hitman3;
        const auto position = RootPosition(hitman);
        const auto guardPosition = RootPosition(guard);
        SClothPerception perception{4, static_cast<float>(Distance(position, guardPosition)), position,
            GameData().m_rPlayer, 4, RefOf(hitman->m_pCurrentSuit), Now(), 0};
        guard->SendCommand(0x91F, &perception, nullptr);
    }
    void ZFriskBox::SetHitmanIntrudedFriskBox()
    {
        RefRun run;
        m_Guards.RunInitNxtRef(&run);
        for (auto ref = m_Guards.RunNxtRef(&run); run; ref = m_Guards.RunNxtRef(&run))
        {
            if (auto* guard = static_cast<ZHM3Actor*>(ZGEOM::RefToPtr(ref)))
            {
                if (Distance(RootPosition(GameData().m_Hitman3), RootPosition(guard)) < m_vBoxSize.x)
                    SendDirectIntrudedPerception(guard);
                guard->m_LoadSaveMask |= 0x40;
                guard->m_tFriskBoxIntrusionStartTime = g_pSysInterface->FrameTime;
            }
        }
        GameData().m_Hitman3->SendObjectVisibleUpdate();
    }

    ZREF ZFriskBox::GetClosestGuard(ZGEOM* geom)
    {
        ZVector3 position = RootPosition(geom);
        ZMat3x3 boneMatrix;
        ZVector3 targetBone;
        static_cast<ZLNKOBJ*>(geom)->GetBoneMatPos(&boneMatrix, &targetBone, 7);
        geom->GetRootPoint(targetBone);
        float closestDistance = 9.9999997e37f;
        ZREF closest = 0, visible = 0;
        RefRun run;
        m_Guards.RunInitNxtRef(&run);
        for (auto ref = m_Guards.RunNxtRef(&run); run; ref = m_Guards.RunNxtRef(&run))
        {
            auto* guard = static_cast<ZActor*>(ZGEOM::RefToPtr(ref));
            if (guard && static_cast<int>(guard->GetActorState()) == 1)
            {
                const double distance = Distance(position, RootPosition(guard));
                if (distance < closestDistance)
                {
                    closestDistance = static_cast<float>(distance);
                    closest = ref;
                }
            }
        }
        closestDistance = 9.9999997e37f;
        m_Guards.RunInitNxtRef(&run);
        for (auto ref = m_Guards.RunNxtRef(&run); run; ref = m_Guards.RunNxtRef(&run))
        {
            auto* guard = static_cast<ZActor*>(ZGEOM::RefToPtr(ref));
            if (guard && static_cast<int>(guard->GetActorState()) == 1
                && ZCheckVisible::m_pCheckVisible->IsObjectVisibleToSeer(guard, geom))
            {
                const double distance = Distance(position, RootPosition(guard));
                if (distance < closestDistance)
                {
                    closestDistance = static_cast<float>(distance);
                    visible = ref;
                }
            }
        }
        auto unobstructed = [&](ZLNKOBJ* guard)
        {
            ZVector3 bone;
            guard->GetBoneMatPos(&boneMatrix, &bone, 7);
            guard->GetRootPoint(bone);
            COLI collision;
            collision.lp = targetBone;
            collision.ln = bone - targetBone;
            collision.m_bBothSides = false;
            return !g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(&collision, GT_StdObjs, 16, -1, true, false);
        };
        if (visible)
        {
            if (closest && visible != closest)
            {
                auto* guard = static_cast<ZLNKOBJ*>(ZGEOM::RefToPtr(closest));
                ZMat3x3 guardMatrix, targetMatrix;
                ZVector3 unused;
                guard->GetRootTM(guardMatrix, unused);
                geom->GetRootTM(targetMatrix, unused);
                ZVector3 targetForward(-targetMatrix.data[0], -targetMatrix.data[1], -targetMatrix.data[2]);
                ZVector3 guardForward(-guardMatrix.data[0], -guardMatrix.data[1], -guardMatrix.data[2]);
                vnorm(targetForward);
                vnorm(guardForward);
                if (vdot(guardForward, targetForward) < 0.0f && unobstructed(guard))
                    visible = closest;
            }
            return visible;
        }
        m_Guards.RunInitNxtRef(&run);
        for (auto ref = m_Guards.RunNxtRef(&run); run; ref = m_Guards.RunNxtRef(&run))
        {
            auto* guard = static_cast<ZActor*>(ZGEOM::RefToPtr(ref));
            if (guard && static_cast<int>(guard->GetActorState()) == 1
                && Distance(position, RootPosition(guard)) < 100.0 && unobstructed(guard))
                return ref;
        }
        return 0;
    }
    void ZFriskBox::InitiateFrisk(ZGEOM* geom, int)
    {
        if (geom->IsDerivedFrom<ZActor>())
            return;
        const auto guardRef = GetClosestGuard(geom);
        auto* guard = ZGEOM::RefToPtr(guardRef);
        const auto clothRef = IsHMHasModifiableCloth(geom);
        if (IsIgnoredHMA(geom))
        {
            if (guard)
            {
                m_Vars |= FriskInitiated;
                struct Granted { ZREF actor; bool ignored; } data{geom->GetRef(), true};
                guard->SendCommand(2122, &data, nullptr);
            }
            AccessGranted(geom);
            return;
        }
        if (IsForbiddenHMA(geom))
        {
            if (guard)
            {
                m_Vars |= FriskInitiated;
                AccesDenied(geom, false);
                auto ref = geom->GetRef();
                guard->SendCommand(2120, &ref, nullptr);
            }
            return;
        }
        if (clothRef)
        {
            auto* cloth = static_cast<ZModifiableCloth*>(ZGEOM::RefToPtr(clothRef));
            if (cloth->IsClothModifiedToValidCloth())
            {
                ZASSERT(cloth);
                if (!cloth->ClothGetFrisked())
                {
                    if (guard)
                    {
                        m_Vars |= FriskInitiated;
                        struct Granted { ZREF actor; bool ignored; } data{geom->GetRef(), false};
                        guard->SendCommand(2122, &data, nullptr);
                    }
                    AccessGranted(geom);
                    return;
                }
            }
            else
            {
                if (guard)
                {
                    m_Vars |= FriskInitiated;
                    AccesDenied(geom, false);
                    auto ref = geom->GetRef();
                    guard->SendCommand(2121, &ref, nullptr);
                }
                return;
            }
        }
        if (!GameData().m_rActorFriskingHM && guard)
        {
            GameData().m_rActorFriskingHM = guardRef;
            GameData().m_eFriskOperation = static_cast<Hitman::EFriskOp>(m_eFriskOp);
            m_Vars |= FriskInitiated;
            ResetAccessGranted(geom);
            auto ref = geom->GetRef();
            guard->SendCommand(2118, &ref, nullptr);
        }
    }
    void ZFriskBox::UpdateBiDirectionalBox()
    {
        auto* hitman = GameData().m_Hitman3;
        if (!hitman)
            return;
        if (!CheckGeomInsideEnterBox(hitman, -10.0f))
            m_Vars &= ~EnterBox;
        else
        {
            if (!(m_Vars & EnterBox))
            {
                m_Vars |= EnterBox;
                if (!(m_Vars & ExitDirection))
                    m_Vars |= EnterDirection;
            }
            if ((m_Vars & EnterDirection) && !(m_Vars & FriskInitiated))
                InitiateFrisk(hitman, 0);
            if (hitman->IsDerivedFrom<ZHitman3>() && IsForbiddenHMA(hitman) && (m_Vars & ExitDirection))
                SetHitmanIntrudedFriskBox();
        }
        if (!CheckGeomInsideExitBox(hitman, -10.0f))
            m_Vars &= ~ExitBox;
        else
        {
            if (!(m_Vars & ExitBox))
            {
                m_Vars |= ExitBox;
                if (!(m_Vars & EnterDirection))
                    m_Vars |= ExitDirection;
            }
            if (hitman->IsDerivedFrom<ZHitman3>() && !IsAccessGranted(hitman) && (m_Vars & EnterDirection))
                SetHitmanIntrudedFriskBox();
        }
    }
    void ZFriskBox::ClassFrameUpdate()
    {
        if (!IsEnabled())
            return;
        UpdateOuterBox();
        UpdateWholeBox();
        UpdateBiDirectionalBox();
        UpdateSuitcaseStates();
        if ((m_Vars & OuterBox) && !(m_Vars & SuitcaseChecked) && GameData().m_Hitman3->IsCarryingSuitcase(true))
        {
            m_Vars &= ~FriskInitiated;
            m_Vars |= SuitcaseChecked;
        }
    }
    int32_t ZFriskBox::ClassCommand(ZMSGID message, void* data)
    {
        ZASSERT(s_msgFriskAccessDenied);
        struct Denied { ZREF actor; int32_t count; };
        if (s_msgFriskAccessDenied == message)
        {
            auto* args = static_cast<Denied*>(data);
            args->count = AccesDenied(ZGEOM::RefToPtr(args->actor), true);
        }
        else if (message == 2119)
        {
            AccessGranted(ZGEOM::RefToPtr(*static_cast<ZREF*>(data)));
        }
        else
        {
            ZASSERT(s_msgDoorProtectOpen);
            struct Door { ZREF door; ZREF actor; };
            auto* args = static_cast<Door*>(data);
            if (s_msgDoorProtectOpen == message && args->actor == GameData().m_rPlayer)
            {
                ZASSERT(m_rProtectedDoor == args->door);
                if ((m_Vars & EnterDirection) && (!IsAccessGranted(GameData().m_Hitman3) || IsForbiddenHMA(GameData().m_Hitman3)))
                    SetHitmanIntrudedFriskBox();
            }
        }
        return 0;
    }

    namespace ConfiscatedSuitcaseProperties
    {
        using namespace RTP;
        static ZDataProperty<float> Time{.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_float, .m_Offset = CLASS_PROPERTY(sConfiscatedSuitcase, m_fTime)};
        static ZDataProperty<bool> Placed{.m_Node = {.m_Next = Time, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool, .m_Offset = CLASS_PROPERTY(sConfiscatedSuitcase, m_bPlaced)};
        static ZDataProperty<ZGEOMREF> Reference{.m_Node = {.m_Next = Placed, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(sConfiscatedSuitcase, m_rSuitcase))};
        static ZDataProperty<float[3]> Position{.m_Node = {.m_Next = Reference, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(sConfiscatedSuitcase, m_vPosition))};
    }
    RTP::ZPropertyInfo sConfiscatedSuitcase::Info{ConfiscatedSuitcaseProperties::Position, nullptr, nullptr};

    namespace FriskBoxProperties
    {
        using namespace RTP;
        static ZEnumEntry Ops[] = {
            {nullptr, ZFriskBox::eFriskOp_Attack, "eFriskOp_Attack"},
            {&Ops[0], ZFriskBox::eFriskOp_DefendAreaNormal, "eFriskOp_DefendAreaNormal"},
            {&Ops[1], ZFriskBox::eFriskOp_DefendAreaAggressive, "eFriskOp_DefendAreaAggressive"},
            {&Ops[2], ZFriskBox::eFriskOp_TakeWeapons, "eFriskOp_TakeWeapons"}};
        static ZEnumInfo OpInfo{&Ops[3], "EFriskOp", 4};
        static ZEnumProperty FriskOp{.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Enum, .m_Offset = CLASS_PROPERTY(ZFriskBox, m_eFriskOp), .m_Info = &OpInfo};
#define FRISK_PROPERTY(Type, Name, Next, Table, Member, Filter) \
        static ZDataProperty<Type> Name{.m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZFriskBox, Member))}
        static ZDataProperty<float[3]> BoxSize{.m_Node = {.m_Next = FriskOp, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZFriskBox, m_vBoxSize))};
        FRISK_PROPERTY(REFTAB, Access, BoxSize, Data_REFTAB, m_Access, 2);

        void LoadSuitcases(ZDataProperty<ZFriskBox::Suitcases>*, ISerializerStream& stream, ZSerializableBase& object)
        {
            auto& suitcases = static_cast<ZFriskBox&>(object).m_AConfSuitCases;
            unsigned int count = 0;
            stream.ExchangeContainer(ZToken::Void, &count);
            suitcases.m_lNrEntries = count;
            for (uint32_t i = 0; i < count; ++i)
                LoadSerializable(suitcases.Get(i), &sConfiscatedSuitcase::Info, stream);
        }
        void SaveSuitcases(ZDataProperty<ZFriskBox::Suitcases>*, ISerializerStream& stream, ZSerializableBase& object)
        {
            auto& suitcases = static_cast<ZFriskBox&>(object).m_AConfSuitCases;
            unsigned int count = suitcases.Count();
            stream.ExchangeContainer(ZToken::Void, &count);
            for (uint32_t i = 0; i < count; ++i)
                SaveSerializable(suitcases.Get(i), &sConfiscatedSuitcase::Info, stream);
        }
        static tVirtualTable<ZDataProperty<ZFriskBox::Suitcases>> SuitcaseTable{LoadSuitcases, SaveSuitcases};
        static ZDataProperty<ZFriskBox::Suitcases> Suitcases{.m_Node = {.m_Next = Access, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &SuitcaseTable, .m_Offset = CLASS_PROPERTY(ZFriskBox, m_AConfSuitCases)};
        FRISK_PROPERTY(ZGEOMREF, Door, Suitcases, Data_ZGEOMREF, m_rProtectedDoor, 1);
        FRISK_PROPERTY(REFTAB, IgnoredWeapons, Door, Data_REFTAB, m_IgnoredWeapons, 1);
        FRISK_PROPERTY(REFTAB, Refs8C, IgnoredWeapons, Data_REFTAB, m_Refs8C, 1);
        FRISK_PROPERTY(REFTAB, ModifiableCloths, Refs8C, Data_REFTAB, m_ModifiableCloths, 1);
        FRISK_PROPERTY(REFTAB, ForbiddenHMA, ModifiableCloths, Data_REFTAB, m_ForbiddenHMA, 1);
        FRISK_PROPERTY(REFTAB, IgnoredHMA, ForbiddenHMA, Data_REFTAB, m_IgnoredHMA, 1);
        FRISK_PROPERTY(REFTAB, Guards, IgnoredHMA, Data_REFTAB, m_Guards, 3);
        FRISK_PROPERTY(float, Extra18, Guards, Data_float, m_fOuterExtra18, 1);
        FRISK_PROPERTY(float, Extra14, Extra18, Data_float, m_fOuterExtra14, 1);
        FRISK_PROPERTY(float, Extra10, Extra14, Data_float, m_fOuterExtra10, 1);
#undef FRISK_PROPERTY
        static ZVirtualProperty<bool> Pickup{.m_Node = {.m_Next = Extra10, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_bool,
            .m_Get = &ZFriskBox::GetEnablePickupWeaponsItems, .m_Set = &ZFriskBox::SetEnablePickupWeaponsItems};
        static ZVirtualProperty<bool> Surrend{.m_Node = {.m_Next = Pickup, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_bool,
            .m_Get = &ZFriskBox::GetEnableSurrendWeapon, .m_Set = &ZFriskBox::SetEnableSurrendWeapon};
        static ZVirtualProperty<float> VirtualScaleZ{.m_Node = {.m_Next = Surrend, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_float, .m_Get = &ZFriskBox::GetscaleZ, .m_Set = &ZFriskBox::SetscaleZ};
        static ZVirtualProperty<float> VirtualScaleY{.m_Node = {.m_Next = VirtualScaleZ, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_float, .m_Get = &ZFriskBox::GetscaleY, .m_Set = &ZFriskBox::SetscaleY};
        static ZVirtualProperty<float> VirtualScaleX{.m_Node = {.m_Next = VirtualScaleY, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_float, .m_Get = &ZFriskBox::GetscaleX, .m_Set = &ZFriskBox::SetscaleX};
    }
    STATIC_CLASS_VAR_IMPL(ZFriskBox, const char*, FactoryName, 0x0078B270, "ZFriskBox");
    STATIC_CLASS_VAR_IMPL(ZFriskBox, RTP::ZPropertyInfo, Info, 0x00809F6C,
        (RTP::ZPropertyInfo{FriskBoxProperties::VirtualScaleX, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZFriskBox, 0x009AF3F8, 0x009AF3FC);
    REGISTER_GLACIER_GEOM_CLASS(ZFriskBox, ZSTDOBJ, ZFriskBox::m_TypeId, 0x009AF458);
}
