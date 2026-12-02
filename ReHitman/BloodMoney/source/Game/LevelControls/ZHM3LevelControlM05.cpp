#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM05.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    namespace
    {
        template<class T> T* Cast(Glacier::ZGEOM* geom)
        { return geom && (geom->GetObjectId() & T::m_Mask) == T::m_Id ? static_cast<T*>(geom) : nullptr; }
        ZHM3GameData* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        const char* Name(Glacier::ZGEOM* geom)
        { return geom->m_baseGeom->m_Name ? geom->m_baseGeom->m_Name : "<NONAME>"; }
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
        Glacier::ZAction* GarageAction(Glacier::ZREF ref)
        {
            ZASSERT(Glacier::ZEventBuffer::m_Instance);
            return static_cast<Glacier::ZAction*>(Glacier::ZEventBuffer::m_Instance->ConvEventRefToPtr(ref));
        }
        void Send(Glacier::ZGEOM* receiver, const char* message)
        { receiver->SendCommand(Message(message), nullptr, nullptr); }
        // PC 0x818A90 / 0x818C48. The DLL retains these arrays, including the
        // mission-specific shot distance and noise multipliers after base Init2.
        Glacier::SAudioEvent Events[] = {
            {0, "None", 0, 0, 0}, {1, "Shot", 40, 3, 10},
            {2, "ShotSilenced", 7, 0, 10}, {3, "ShotSilenced", 3, 0, 10},
            {4, "Pain", 7, 0, 10}, {5, "Die", 7, 0, 10},
            {6, "Strangulate", 5, 0, 10}, {7, "CutThroat", 5, 0, 10},
            {8, "FootStep", 5, 0, 1}, {9, "WeaponDrawn", 3, 0, 5},
            {10, "Weapon_Reload", 3, 0, 4}, {11, "BulletImpact", 4, 0, 5},
            {12, "Alarm_local", 30, 3, 10}, {13, "Alarm_global", 30, 3, 10},
            {14, "Explosion", 50, 3, 10}, {15, "HelpRequest", 5, 3, 8},
            {16, "DOOR", 4, 0, 3}, {17, "DISTRACTION", 6, 0, 3},
            {18, "Moaning", 3, 0, 4}, {19, "HitmanSuspicious", 5, 0, 4},
            {20, "HitmanThreatening", 10, 0, 4}, {21, "ShotLowVelAmmo", 10, 0, 10}};
        Glacier::SAudioEventNoiseLevel NoiseLevels[] = {
            {1, {}, 1.8f}, {2, {}, 1}, {3, {}, 0.61000001f}, {4, {}, 0.2f}, {5, {}, 0}};
    }

    ZHM3LevelControlM05::ZHM3LevelControlM05()
        : m_lBurn(10, 0), m_lBurnFireEmitters(10, 0), m_lBurnSmokeEmitters(10, 0)
    {
        // PC 0x6BF610 leaves the other scalar fields untouched.
        m_bBurnWife = false;
        m_fTimeSmokeWife = m_fTimeBurnWife = m_fTimeEmitBurnWife = 0;
        m_fNewEmitTime = 0.7f;
        m_bNecklacePickedUp = false;
        m_bSwapWifeModel = true;
        m_bWifeBurned = false;
    }
    ZHM3LevelControlM05::~ZHM3LevelControlM05() = default; // PC 0x6BF710.
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM05::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM05::GetProperties() const { return Info; }

    void ZHM3LevelControlM05::Init()
    {
        // PC 0x6BEE80.
        ZHM3LevelControl::Init();
        auto* linking = &Game()->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M05");
        }
        m_pDonutCrate = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rDonutCrate));
        m_pDonutHack = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rDonutHack));
        m_KilledFBIGuards = 0;
        m_bGetMoreGuards = true;
        m_iSuspiciousGuards = m_iThreateningGuards = m_iBodiesFound = 0;
        m_iAllowedSuspiciousGuards = 5;
        m_iAllowedThreateningGuards = 3 - Game()->GetDifficulty();
        m_iAllowedBodiesFound = 1;
        m_msgAddSuspiciousGuard = Message("M05_AddSuspiciousGuard");
        m_msgSubSuspiciousGuard = Message("M05_DecSuspiciousGuard");
        m_msgAddThreateningGuard = Message("M05_AddThreateningGuard");
        m_msgSubThreateningGuard = Message("M05_DecThreateningGuard");
        m_msgAddDeadBodyFound = Message("M05_AddDeadBodyFound");
        m_msgImmediateBackup = Message("M05_ImmediateBackup");
        m_LevelEnd = Message("M05_LevelComplete");
        SetTargetNum(m_rWitness, 1);
        ResetGasolineAndBurnEmitters();
    }
    void ZHM3LevelControlM05::Init2()
    {
        // PC 0x6BF060.
        m_pGarageGeom = Glacier::ZGEOM::RefToPtr(m_rGarageDoor);
        ZASSERT(m_pGarageGeom);
        m_pGarageGeom->GetRootTM(m_mGarageDoorOffset, m_vGarageDoorOffset);
        auto* chunk = m_pGarageGeom->GetChunkData(1262836051);
        ZASSERT(chunk);
        m_GarageAnim.Create(chunk, Glacier::TIMETYPE{}, false, 25);
        m_fGarageAnimTime = 0;
        m_eState = eGOpened;
        m_pGarageDoorActionArea = Glacier::ZGEOM::RefToPtr(m_rGarageDoorActionArea);
        ZASSERT(m_pGarageDoorActionArea);
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        auto* action = Glacier::ZAction::AddAction(m_pGarageDoorActionArea,
            locale->GetResourceText("AllLevels/Actions/OpenDoor", ""), "", Glacier::AT_GENERIC,
            2248, m_pBaseGeom->GetRef(), 1000, 0);
        m_rGarageDoorAction = action ? action->GetRef() : 0;
        ZASSERT(m_rGarageDoorAction);
        auto* box = Cast<Glacier::ZBoxPrimitive>(Glacier::ZGEOM::RefToPtr(m_rGaragePathfinderExitBox));
        box->GetScale(m_vGaragePathfinderLinksBoxMin);
        m_vGaragePathfinderLinksBoxMax = m_vGaragePathfinderLinksBoxMin;
        m_vGaragePathfinderLinksBoxMin = -1.0f * m_vGaragePathfinderLinksBoxMin;
        box->GetRootPoint(m_vGaragePathfinderLinksBoxMin);
        box->GetRootPoint(m_vGaragePathfinderLinksBoxMax);
        CloseGarage();
        if (m_rBBQ)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommandRecursive(m_rBBQ, Message("Deactivate"), nullptr);
        }
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->GetSoundDll()) sound->RegisterAudioEvents(Events, NoiseLevels);
        if (auto* sound = Glacier::ZGEOM::RefToPtr(m_rGarageDoorSound)) Send(sound, "Deactivate");
    }
    void ZHM3LevelControlM05::PostInit2()
    {
        // VERIFIED WITH PC AT 0x6BE070
        ZHM3LevelControl::PostInit2();
        if (m_eState == eGOpened)
            Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data->OpenLinks(
                m_vGaragePathfinderLinksBoxMin, m_vGaragePathfinderLinksBoxMax, 0xFFFF);
    }
    float ZHM3LevelControlM05::Animate(float time, Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        // PC 0x6BE190.
        const float frame = m_GarageAnim.Run(Glacier::TIMETYPE(time), matrix, position, -1);
        Glacier::mmmul(matrix, m_mGarageDoorOffset);
        position += m_vGarageDoorOffset;
        position -= Glacier::ZVector3(0, 150.407f, 164.82001f);
        return frame;
    }
    bool ZHM3LevelControlM05::OpenGarage()
    {
        // PC 0x6BE220 does not reverse an animation already in progress.
        auto* action = GarageAction(m_rGarageDoorAction);
        if (m_eState == eGOpening || m_eState == eGOpened || m_eState == eGClosing) return false;
        m_eState = eGOpening;
        m_fGarageAnimTime = m_GarageAnim.m_fFrameEnd * 0.039999999f;
        action->SetNames(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Actions/CloseDoor", ""), "");
        action->SetMessage(2249);
        Send(m_pGarageDoorActionArea, "ActionHide");
        if (auto* sound = Glacier::ZGEOM::RefToPtr(m_rGarageDoorSound)) Send(sound, "Activate");
        return true;
    }
    bool ZHM3LevelControlM05::CloseGarage()
    {
        // PC 0x6BE320.
        auto* action = GarageAction(m_rGarageDoorAction);
        if (m_eState == eGClosed || m_eState == eGClosing || m_eState == eGOpening) return false;
        m_eState = eGClosing;
        m_fGarageAnimTime = 0;
        if (action)
        {
            action->SetNames(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                "AllLevels/Actions/OpenDoor", ""), "");
            action->SetMessage(2248);
        }
        Send(m_pGarageDoorActionArea, "ActionHide");
        if (auto* sound = Glacier::ZGEOM::RefToPtr(m_rGarageDoorSound)) Send(sound, "Activate");
        Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data->CloseLinks(
            m_vGaragePathfinderLinksBoxMin, m_vGaragePathfinderLinksBoxMax, 0xFFFF);
        return true;
    }
    void ZHM3LevelControlM05::FrameUpdate()
    {
        // PC 0x6BF310.
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        if (m_eState == eGClosing || m_eState == eGOpening)
        {
            const bool closing = m_eState == eGClosing;
            const float frame = Animate(m_fGarageAnimTime, matrix, position);
            m_pGarageGeom->SetMatPos(matrix, position);
            m_fGarageAnimTime += closing ? Glacier::g_pSysInterface->DeltaFrameTime : -Glacier::g_pSysInterface->DeltaFrameTime;
            if ((closing && frame == -1) || (!closing && frame == 0))
            {
                Send(m_pGarageDoorActionArea, "ActionShow");
                if (auto* sound = Glacier::ZGEOM::RefToPtr(m_rGarageDoorSound)) Send(sound, "Deactivate");
                m_eState = closing ? eGClosed : eGOpened;
                if (!closing) Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data->OpenLinks(
                    m_vGaragePathfinderLinksBoxMin, m_vGaragePathfinderLinksBoxMax, 0xFFFF);
            }
        }
        if (m_pDonutCrate && m_pDonutHack)
        {
            m_pDonutCrate->GetMainItemRootTM(matrix, position);
            m_pDonutHack->SetRootTM(matrix, position);
        }
        ZHM3LevelControl::FrameUpdate();
        BurnWife();
    }
    void ZHM3LevelControlM05::GetMoreGuards()
    {
        // PC 0x6BF540 intentionally requires the two bound actors.
        if (!m_bGetMoreGuards) return;
        auto* first = Cast<ZHM3Actor>(Glacier::ZGEOM::RefToPtr(m_rCameraGuard01));
        auto* second = Cast<ZHM3Actor>(Glacier::ZGEOM::RefToPtr(m_rCameraGuard02));
        if (first->IsAwake() || second->IsAwake())
        {
            m_bGetMoreGuards = false;
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(2250, nullptr, nullptr);
            m_pMusicController->EventMusic(29, 1);
        }
    }
    void ZHM3LevelControlM05::CharacterKilled(Glacier::ZREF ref)
    {
        // PC 0x6BFB70.
        ZHM3LevelControl::CharacterKilled(ref);
        auto* actor = Glacier::ZGEOM::RefToPtr(ref);
        ZASSERT(actor);
        if (ref == m_rWitness) m_pMusicController->EventMusic(m_pMusicController->m_lCurrentLocationId == 10 ? 35 : 14, 3);
        else if (Glacier::cstrcmp(Name(actor->m_baseGeom->ParentGroup()), "FBI"))
        {
            ++m_KilledFBIGuards;
            if (m_KilledFBIGuards > 3 && m_KilledFBIGuards < 99)
            { GetMoreGuards(); m_KilledFBIGuards = 100; }
        }
    }
    void ZHM3LevelControlM05::HitmanDropDeadBody(Glacier::ZREF body, int)
    {
        // VERIFIED WITH PC AT 0x6BE610
        if (body == m_rWitnessWife && !m_bNecklacePickedUp)
            MissionFailed("/AllLevels/Interface/MissionFailed/m05_microfilmlost");
    }
    void ZHM3LevelControlM05::HitmanPickupItem(Glacier::ZItem* item)
    {
        // PC 0x6BF270.
        if (!Glacier::cstrcmp(Name(item), "Necklace")) return;
        m_bNecklacePickedUp = true;
        auto* geom = Glacier::ZGEOM::RefToPtr(m_rWitnessWife);
        auto* actor = Cast<ZHM3Actor>(geom);
        if (actor && !m_bWifeBurned && !actor->m_Flags.m_bIsBodyBag)
        {
            actor->m_lVariantId = 5;
            Glacier::IDraw::Instance()->RemoveBaseGeom(actor->m_baseGeom, true);
        }
        m_pMusicController->EventMusic(3, 1);
    }
    void ZHM3LevelControlM05::HitmanDied()
    {
        // VERIFIED WITH PC AT 0x6BE6C0
        ZHM3LevelControl::HitmanDied();
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->SendCommand(2257, nullptr, nullptr);
    }
    void ZHM3LevelControlM05::DisguiseUsed(Glacier::ZREF clothes)
    {
        // PC 0x6BEAE0: these are exact case-sensitive full names.
        ZHM3LevelControl::DisguiseUsed(clothes);
        const char* name = Name(Glacier::ZGEOM::RefToPtr(clothes));
        if (!strcmp(name, "HitmanAs!Clown_01")) m_pMusicController->EventMusic(4, 0);
        else if (!strcmp(name, "HitmanAs!PoolCleaner_01")) m_pMusicController->EventMusic(10, 0);
        else if (!strcmp(name, "HitmanAs!GarbageMan_01")) m_pMusicController->EventMusic(12, 0);
    }
    void ZHM3LevelControlM05::OnHitmanBreakUtilBox(Glacier::ZGEOM* object)
    {
        // VERIFIED WITH PC AT 0x6BE130
        auto ref = object->GetRef();
        m_pBaseGeom->SendCommand(2155, &ref, nullptr);
    }
    void ZHM3LevelControlM05::OnUtilBoxRepaired(Glacier::ZGEOM* object)
    {
        // VERIFIED WITH PC AT 0x6BE160
        auto ref = object->GetRef();
        m_pBaseGeom->SendCommand(2156, &ref, nullptr);
    }
    void ZHM3LevelControlM05::OnHitmanReloadWeapon(Glacier::ZItem* item)
    {
        // PC 0x6BE6F0.
        if (!Glacier::cstrcmp(Name(item), "Airgun")) return;
        auto* weapon = Cast<Glacier::ZItemWeapon>(item);
        if (!weapon) return;
        auto* ammoTemplate = weapon->GetAmmoTemplate();
        if (!ammoTemplate) return;
        auto* ammo = Game()->m_Hitman3->GetInventoryAmmo(ammoTemplate);
        if (ammo && ammo->GetNrProjectiles() <= 1 && m_rDarts)
            Game()->m_Hitman3->SendCommand(Message("MSG_REMOVEITEMFROMINVENTORY"), reinterpret_cast<void*>(m_rDarts), nullptr);
    }
    bool ZHM3LevelControlM05::CanHitmanOperateGenericAction(Glacier::ZAction* action, bool& handled)
    {
        // PC 0x6BE7B0.
        handled = false;
        auto* item = action->m_pBaseGeom;
        if (!item || !Cast<Glacier::ZItem>(item) || !Glacier::cstrcmp(Name(item), "Panties_Item")) return false;
        handled = true;
        Glacier::ZVector3 hitmanSize(90, Game()->m_Hitman3->GetCenterHeight(), 90);
        Glacier::ZMat3x3 itemMatrix, hitmanMatrix;
        Glacier::ZVector3 itemPosition, center, size;
        item->GetRootTM(itemMatrix, itemPosition);
        item->GetCen(center);
        item->GetSize(size);
        size.y += 20;
        Glacier::TransformRootVector(center, itemMatrix);
        itemPosition += center;
        Game()->m_Hitman3->GetCenterMatPos(hitmanMatrix, center);
        return Glacier::rectBoxColi(hitmanMatrix, center, hitmanSize, itemMatrix, itemPosition, size);
    }
}
