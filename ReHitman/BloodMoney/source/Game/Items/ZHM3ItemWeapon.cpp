#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>

#include <Glacier/ZSTL/REFTAB.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <cstring>
#include <cstdlib>

namespace Hitman
{
    namespace
    {
        ZHM3ItemTemplateWeapon* CheckedWeaponTemplate(ZHM3ItemWeapon* weapon)
        {
            auto* itemTemplate = weapon->GetItemTemplate();
            ZASSERT(itemTemplate != nullptr);
            ZASSERT((itemTemplate->GetObjectId() & ZHM3ItemTemplateWeapon::m_Mask) == ZHM3ItemTemplateWeapon::m_Id);
            return static_cast<ZHM3ItemTemplateWeapon*>(weapon->GetItemTemplate());
        }

        // PC cstrcmp (0x438F70) is a case-insensitive substring search, not strcmp equality.
        bool ContainsItemName(const char* text, const char* name)
        {
            const size_t length = std::strlen(name);
            const size_t textLength = std::strlen(text);
            if (textLength < length)
                return false;
            for (size_t i = 0; i <= textLength - length; ++i)
            {
                if (::_memicmp(text + i, name, length) == 0)
                    return true;
            }
            return false;
        }
    }
    // PC 0x650260. Unwritten animation/use/clip/reload fields are deliberately left untouched.
    ZHM3ItemWeapon::ZHM3ItemWeapon(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : Glacier::ZItemWeapon(psName, pBaseGeom)
        , m_fRecoilValues{}
        , m_fRecoilDamping(0.8f)
        , m_fRecoilShotImpact(0.1f)
        , m_fRecoilMasterValue(0.0f)
        , m_pAnimReload(nullptr)
        , m_pAnimFire(nullptr)
        , m_pAnimChamber(nullptr)
        , m_vClipPosOld{}
        , m_bDualWeapon(false)
        , m_bSixShooter(false)
        , m_pGround(nullptr)
        , m_rCurrentSound(0)
    {
        m_bWantSoundEvent = true; // PC byte write at 0xD9, not the magazine flag at 0xD8.
    }

    // PC 0x650420 -> 0x650440: only base weapon cleanup.
    ZHM3ItemWeapon::~ZHM3ItemWeapon() = default;

    // PC 0x64E8C0 / 0x64E940 call ZGEOM directly.
    void ZHM3ItemWeapon::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        Glacier::ZGEOM::LoadObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
        {
            int32_t id;
            stream.Exchange("m_pBoneAnimId", id);
            if (m_pGround != nullptr)
                m_pBoneAnim = m_pGround->IsAnimationRunning(id);
        }
    }

    void ZHM3ItemWeapon::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        Glacier::ZGEOM::SaveObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
        {
            int32_t id = m_pBoneAnim != nullptr ? m_pBoneAnim->sequenceId : -1;
            stream.Exchange("m_pBoneAnimId", id);
        }
    }

    // PC 0x650360 / 0x6503A0: PMF mapping, not rendering hooks.
    int ZHM3ItemWeapon::AnimCallBackToId(ActiveAnimCB callback)
    {
        if (callback == static_cast<ActiveAnimCB>(&ZHM3ItemWeapon::ReloadSoundCallback))
            return 2;
        if (callback == static_cast<ActiveAnimCB>(&ZHM3ItemWeapon::FireShellCallback))
            return 5;
        return Glacier::ZGEOM::AnimCallBackToId(callback);
    }

    Glacier::ZGEOM::ActiveAnimCB ZHM3ItemWeapon::AnimCallBackFromId(int id)
    {
        if (id == 2)
            return static_cast<ActiveAnimCB>(&ZHM3ItemWeapon::ReloadSoundCallback);
        if (id == 5)
            return static_cast<ActiveAnimCB>(&ZHM3ItemWeapon::FireShellCallback);
        return Glacier::ZGEOM::AnimCallBackFromId(id);
    }

    // PC 0x64A380, slot 58.
    bool ZHM3ItemWeapon::WantViewPrimHide(uint8_t, bool) const
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        return hitman != nullptr && hitman->IsInScopeMode() && !hitman->m_bFakeScopeMode
            && hitman->GetRHandWeapon() == this;
    }

    // PC 0x64BA60, slot 83.
    void ZHM3ItemWeapon::ClassInit2()
    {
        Glacier::ZItemWeapon::ClassInit2();
        auto* itemTemplate = CheckedWeaponTemplate(this);
        if (itemTemplate != nullptr && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>())
        {
            const auto silencer = itemTemplate->GetSilencerType();
            m_bBeingReloaded = false;
            if (static_cast<int>(silencer) == 4)
                m_bWantSoundEvent = false;
        }
        else
            m_bBeingReloaded = false;
    }

    // PC 0x64DB70, slot 85 is PostClassInit2, not ClassExit.
    void ZHM3ItemWeapon::PostClassInit2()
    {
        Glacier::ZGEOM::PostClassInit2();
        if (!Glacier::g_pSysInterface->m_pEngineData->m_LoadingGame)
            m_bVisibleToNPCs = true;
        if (ZHM3ItemTool::GetHM3Type(this) == EHM3ItemType::eHM3CustomHardballerPickup)
            m_bVisibleToNPCs = false;
    }

    // PC 0x64A130 / 0x64A0C0.
    void ZHM3ItemWeapon::ClassFrameUpdate()
    {
        Glacier::ZItemWeapon::ClassFrameUpdate();
        if (m_bBeingReloaded)
        {
            if (m_iClipBoneNr != 0)
                UpdateMetaKeyEvents();
            else
                UpdateReloadShellAnim();
        }
    }

    int32_t ZHM3ItemWeapon::ClassCommand(Glacier::ZMSGID message, void* data)
    {
        ZASSERT(s_msgActivatePianoWire);
        if (s_msgActivatePianoWire == message)
        {
            if (m_pGround != nullptr)
                m_pGround->Hide(true);
            return 0;
        }
        ZASSERT(s_msgDeactivatePianoWire);
        if (s_msgDeactivatePianoWire == message)
        {
            if (m_pGround != nullptr)
                m_pGround->Hide(false);
            return 0;
        }
        return Glacier::ZItemWeapon::ClassCommand(message, data);
    }

    // PC 0x64BA10 / 0x64A0B0 / 0x64A2C0.
    void ZHM3ItemWeapon::CopyData(const Glacier::ZGEOM* source)
    {
        Glacier::ZItemWeapon::CopyData(source);
        if ((source->GetObjectId() & m_Mask) == m_Id)
        {
            const auto* weapon = static_cast<const ZHM3ItemWeapon*>(source);
            m_fRecoilDamping = weapon->m_fRecoilDamping;
            m_fRecoilShotImpact = weapon->m_fRecoilShotImpact;
            m_fRecoilMasterValue = weapon->m_fRecoilMasterValue;
        }
    }

    void ZHM3ItemWeapon::CreateFromTemplate()
    {
        Glacier::ZItemWeapon::CreateFromTemplate();
    }

    // PC 0x64A810 is the shared engine GetTarget thunk, slot 177.
    bool ZHM3ItemWeapon::GetTarget(Glacier::ZVector3* targetPos)
    {
        return Glacier::ZItemWeapon::GetTarget(targetPos);
    }

    void* ZHM3ItemWeapon::Target()
    {
        return &m_vTarget;
    }

    // PC 0x650300 / 0x64BC10.
    void ZHM3ItemWeapon::ReloadStart()
    {
        Glacier::ZItemWeapon::ReloadStart();
        if (m_iClipBoneNr != 0 && !static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_bOneHandReloading)
            InitializeMetaKeyEvents(m_pAnimReload);
        EnableClassCall(16);
        StartReloadSound(0.0f);
        m_bBeingReloaded = true;
    }

    void ZHM3ItemWeapon::ReloadEnd()
    {
        Glacier::ZItemWeapon::ReloadEnd();
        m_MetaKeyEvents.Clear();
        DisableClassCall(16);
        m_bBeingReloaded = false;
    }

    // PC 0x64E550; 500 is a metakey ID, not an animation frame.
    void ZHM3ItemWeapon::ReloadStartActivateAnimation()
    {
        if (m_pAnimReload != nullptr && !static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_bOneHandReloading)
        {
            if (m_iClipBoneNr != 0)
            {
                m_pBoneAnim = m_pGround->ActivateAnim(m_pAnimReload, 1);
                m_pBoneAnim->AddMetaKeyCallBack(500,
                    static_cast<ActiveAnimCB>(&ZHM3ItemWeapon::ReloadSoundCallback), 0, 0, GetRef());
            }
            else
            {
                m_pGround->HideBone(static_cast<uint8_t>(m_pGround->GetBoneNrFromName("w_bone_shell")), true);
                ActivateReloadAnimSegment(0.0f);
                m_nCurFrame = -1;
            }
        }
    }

    // PC 0x64A170.
    void ZHM3ItemWeapon::ActivateReloadAnimSegment(float fromFrame)
    {
        if (m_pAnimReload != nullptr)
        {
            m_pBoneAnim = nullptr;
            m_pBoneAnim = m_pGround->ActivateAnimSegment(m_pAnimReload, 259, fromFrame, -1.0f, 1.0f);
            UpdateReloadShellAnimMetaKeys();
        }
    }

    // PC 0x64BFA0, ret 8: enum index and sound-event ID are the only stack arguments.
    Glacier::SREF ZHM3ItemWeapon::PlayWeaponSound(uint8_t enumIndex, int soundEvent)
    {
        if (Glacier::g_pSysInterface->m_pSoundDll == nullptr)
            return 0;
        if (!m_bWantSoundEvent)
            soundEvent = 0;
        auto* itemTemplate = static_cast<Glacier::ZItemTemplateWeapon*>(GetItemTemplate());
        const int soundIndex = itemTemplate->m_SoundDef.GetSoundFromEnumIndex(enumIndex);
        auto* owner = GetItemOwner();
        Glacier::ZGEOM* location = owner != nullptr ? GetItemOwner()->BaseGeom()->ParentGroup() : this;
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetMainItemRootTM(mat.data, pos.Get());
        location->GetLocalMatPos(mat, pos);
        if (owner != nullptr && owner->IsDerivedFrom<Glacier::ZPlayer>())
        {
            Glacier::ZVector3 direction{0.0f, 0.0f, 1.0f};
            auto* soundOwner = GetItemOwner();
            const auto ref = static_cast<Glacier::ZGROUP*>(location)->AddSound3d(
                direction.Get(), pos.Get(), soundIndex, soundEvent, soundOwner != nullptr ? soundOwner->GetRef() : 0, 0);
            if (auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(ref))
            {
                sound->m_lSoundFlags |= 0x200u;
                sound->m_vLocalPos.Reset();
            }
            return ref;
        }
        auto* soundOwner = GetItemOwner();
        return static_cast<Glacier::ZGROUP*>(location)->AddSound3d(
            mat.data, pos.Get(), soundIndex, soundEvent, soundOwner != nullptr ? soundOwner->GetRef() : 0, 0);
    }

    // PC 0x64E840 / 0x64E4F0.
    void ZHM3ItemWeapon::StartReloadSound(float startOffset)
    {
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        if (m_rCurrentSound != 0)
        {
            Glacier::ZSoundObject::DestroyAndRelease(engine->SRefToPtr(m_rCurrentSound));
            m_rCurrentSound = 0;
        }
        const auto ref = PlayWeaponSound(3, 10);
        if (auto* sound = engine->SRefToPtr(ref))
            sound->SetStartOffset(startOffset);
        m_rCurrentSound = ref;
    }

    bool ZHM3ItemWeapon::ReloadSoundCallback(Glacier::Animation::ActiveAnimation*, float, float, uint32_t)
    {
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        auto* sound = engine->SRefToPtr(m_rCurrentSound);
        if (sound == nullptr)
        {
            m_rCurrentSound = PlayWeaponSound(3, 10);
            sound = engine->SRefToPtr(m_rCurrentSound);
        }
        if (sound != nullptr)
            sound->m_lSoundFlags |= 0x20000u;
        return true;
    }

    // PC 0x64B280 tail-jumps to virtual slot 216 with the original callback arguments.
    bool ZHM3ItemWeapon::FireShellCallback(Glacier::Animation::ActiveAnimation* anim, float frame, float deltaFrame, uint32_t bone)
    {
        return FireAnimCallback(anim, frame, deltaFrame, bone);
    }

    // PC 0x64E3C0 / 0x64E3B0.
    void ZHM3ItemWeapon::FireRound()
    {
        Glacier::ZItemWeapon::FireRound();
        if (auto* owner = GetItemOwner(); owner != nullptr && owner->IsDerivedFrom<ZHitman3>())
        {
            float recoil = m_fRecoilShotImpact + m_fRecoilMasterValue;
            if (recoil >= 1.0f)
                recoil = 1.0f;
            m_fRecoilMasterValue = recoil;
            m_fRecoilValues[4] = recoil;
            static_cast<ZHitman3*>(owner)->OnWeaponFired(this);
        }
        switch (static_cast<int>(CheckedWeaponTemplate(this)->GetSilencerType()))
        {
        case 0:
            PlayWeaponSound(1, 1);
            if ((std::rand() & 15) == 0)
                PlayWeaponSound(8, 0);
            break;
        case 1: PlayWeaponSound(9, 21); break;
        case 2: PlayWeaponSound(9, 2); break;
        case 3: PlayWeaponSound(10, 3); break;
        case 4: PlayWeaponSound(9, 0); break;
        }
    }

    void ZHM3ItemWeapon::EmptyFire()
    {
        PlayWeaponSound(0, 2);
    }

    // PC 0x64BCE0: bind the first casing key to two one-shot callbacks.
    void ZHM3ItemWeapon::FireRoundActivateAnimation()
    {
        if (m_pAnimFire == nullptr)
            return;
        m_pBoneAnim = m_pGround->ActivateAnim(m_pAnimFire, 3);
        const auto bone = m_pGround->GetBoneNrFromName("w_bone_shell");
        if (bone == 0)
            return;
        m_pGround->HideBone(static_cast<uint8_t>(bone), false);
        auto* manager = Glacier::Animation::instance;
        const auto* keys = manager->GetMetaKeyData(m_pAnimFire->m_MetaDataOffset);
        const auto count = manager->GetMetaKeyDataLength(m_pAnimFire->m_MetaDataOffset);
        for (uint32_t i = 0; i < count; ++i)
        {
            if (keys[i].lValue != 13)
                continue;
            if (keys[i].lFrame != uint32_t(-1))
            {
                m_vClipPosOld.Reset();
                m_pBoneAnim->AddCallBack(static_cast<float>(static_cast<int32_t>(keys[i].lFrame) - 1),
                    static_cast<ActiveAnimCB>(&ZHM3ItemWeapon::FireShellCallback), bone, 0, GetRef());
                m_pBoneAnim->AddCallBack(static_cast<float>(static_cast<int32_t>(keys[i].lFrame)),
                    static_cast<ActiveAnimCB>(&ZHM3ItemWeapon::FireShellCallback), bone, 0, GetRef());
            }
            break;
        }
    }

    // PC 0x64A290 / 0x64A320.
    bool ZHM3ItemWeapon::IsSyringeOrFiberWire()
    {
        const int type = static_cast<int>(GetHM3ItemType());
        return (type >= 51 && type <= 54) || type == 312 || type == 38;
    }

    void ZHM3ItemWeapon::UpdateRecoil()
    {
        m_fRecoilMasterValue *= m_fRecoilDamping;
        for (uint32_t i = 0; i < 4; ++i)
            m_fRecoilValues[i] = m_fRecoilValues[i + 1];
        m_fRecoilValues[4] *= 0.5f;
    }

    // PC 0x64BE10. Y randomization intentionally includes the additional signed Y factor.
    void ZHM3ItemWeapon::GetRecoil(Glacier::ZVector2& recoil)
    {
        recoil = {};
        if (m_fRecoilValues[4] >= 0.0001220703125f)
        {
            const float strengthX = CheckedWeaponTemplate(this)->GetRecoilStrengthX();
            const float strengthY = CheckedWeaponTemplate(this)->GetRecoilStrengthY();
            recoil.x = strengthX * m_fRecoilValues[4];
            recoil.y = strengthY * m_fRecoilValues[4];
            const auto mode = CheckedWeaponTemplate(this)->GetRecoilRandom();
            if (mode == eXRandom || mode == eXYRandom)
            {
                const float magnitude = std::fabs(recoil.x);
                const double random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                const double value = (random - 0.5) * magnitude;
                recoil.x = static_cast<float>(value + value);
            }
            if (mode == eYRandom || mode == eXYRandom)
            {
                const float magnitude = std::fabs(recoil.y);
                const double random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                const double value = (random - 0.5) * magnitude * recoil.y;
                recoil.y = static_cast<float>(value + value);
            }
        }
    }

    // PC 0x64E130.
    Glacier::ZItem* ZHM3ItemWeapon::GetBloodyVersionOfWeapon()
    {
        EHM3ItemType eBloodyType;
        switch (ZHM3ItemTool::GetHM3Type(this))
        {
        case EHM3ItemType::eHM3CC_BaseballBat_01:
            eBloodyType = EHM3ItemType::eHM3CC_BaseballBat_Used_01;
            break;
        case EHM3ItemType::eHM3CC_FireExtinguisher_01:
            eBloodyType = EHM3ItemType::eHM3CC_FireExtinguisher_Used_01;
            break;
        case EHM3ItemType::eHM3CC_PickAxe_01:
            eBloodyType = EHM3ItemType::eHM3CC_PickAxe_Used_01;
            break;
        case EHM3ItemType::eHM3CC_HedgeCutter_01:
            eBloodyType = EHM3ItemType::eHM3CC_HedgeCutter_Used_01;
            break;
        case EHM3ItemType::eHM3CCHammer:
            eBloodyType = EHM3ItemType::eHM3CC_Hammer_Used_01;
            break;
        case EHM3ItemType::eHM3CCShovel:
            eBloodyType = EHM3ItemType::eHM3CC_Shovel_Used_01;
            break;
        case EHM3ItemType::eHM3CCScrewdriver01:
            eBloodyType = EHM3ItemType::eHM3CC_Screwdriver_Used_01;
            break;
        default:
            return nullptr;
        }

        const char* pszName = ZHM3ItemTool::GetHM3ItemName(eBloodyType);
        if (pszName == nullptr)
            return nullptr;
        Glacier::ZGEOM* pWeaponsGroup = Glacier::ZGEOM::RefToPtr(
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetSceneRef("WeaponsGroup"));
        if (pWeaponsGroup == nullptr)
            return nullptr;

        Glacier::ZBaseGeom* current = pWeaponsGroup->BaseGeom();
        while (current != nullptr)
        {
            auto* geom = current->GetGeom();
            const bool isTemplate = geom != nullptr
                ? geom->IsDerivedFrom<Glacier::ZItemTemplate>()
                : current->IsDerivedFromStdObj(Glacier::ZItemTemplate::m_Id);
            if (isTemplate && ContainsItemName(current->Name(), pszName))
                break;
            pWeaponsGroup->RecurGetNext(&current);
        }
        auto* itemTemplate = current != nullptr ? static_cast<Glacier::ZItemTemplate*>(current->GetGeom()) : nullptr;
        if (itemTemplate == nullptr || itemTemplate->m_pGroupFirst == nullptr || itemTemplate->FindGeom("Ground*", nullptr) == nullptr)
            return nullptr;
        return itemTemplate->CreateItem(
            Glacier::g_pSysInterface->m_pEngineData->m_pRoot, Glacier::ZItemTemplate::kItemGroupId, false, false);
    }

    // vtbl slot 12 (RTTI)  PC 0x64A080
    const Glacier::RTP::ZPropertyInfo& ZHM3ItemWeapon::GetProperties() const
    {
        return ZHM3ItemWeapon::Info;
    }

    // vtbl slot 13 (RTTI)  PC 0x64B310
    uint32_t ZHM3ItemWeapon::GetObjectId() const
    {
        return ZHM3ItemWeapon::m_Id;
    }

    // vtbl slot 14 (RTTI)  PC 0x64B320
    void ZHM3ItemWeapon::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZHM3ItemWeapon::m_Id;
        mask = ZHM3ItemWeapon::m_Mask;
    }

    // vtbl slot 15 (RTTI)  PC 0x64A090 -> &ZHM3ItemWeapon::m_OldClassInfo
    Glacier::ZGEOMCLASSINFO* ZHM3ItemWeapon::GetOldClassInfo() const
    {
        return ZHM3ItemWeapon::m_OldClassInfo;
    }

    // vtbl slot 84  PC 0x64DA90
    void ZHM3ItemWeapon::PostClassInit()
    {
        Glacier::ZItem::PostClassInit();

        m_pGround = static_cast<Glacier::ZLNKOBJ*>(FindGeom("Ground*", nullptr));
        if (m_pGround == nullptr)
            return;

        m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName("/Movement/Reload");
        m_pAnimFire = m_pGround->GetAnimHeaderFromHandleName("/Movement/Fire");
        m_pAnimChamber = m_pGround->GetAnimHeaderFromHandleName("/Movement/swap");
        m_pAnimUse = m_pGround->GetAnimHeaderFromHandleName("/Movement/Use");

        // The PC selects the bullet bone "w_bone_bullet_01" for the revolver family
        // (HM3 type 17/18/19, six-shooter) and the clip bone "w_bone_clip" otherwise.
        const EHM3ItemType eHM3Type = ZHM3ItemTool::GetHM3Type(this);
        if (eHM3Type == EHM3ItemType::eHM3Gun_SixShooter_01 ||
            eHM3Type == EHM3ItemType::eHM3Gun_StubNosed_01 ||
            eHM3Type == EHM3ItemType::eHM3Gun_Taurus_01)
        {
            m_bSixShooter = true;
            m_iClipBoneNr = m_pGround->GetBoneNrFromName("w_bone_bullet_01");
        }
        else
        {
            m_bSixShooter = false;
            m_iClipBoneNr = m_pGround->GetBoneNrFromName("w_bone_clip");
        }
    }

    // vtbl slot 206  PC 0x64BAF0
    EHM3ItemType ZHM3ItemWeapon::GetHM3ItemType()
    {
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        ZASSERT(pTemplate != nullptr);
        ZASSERT((pTemplate->GetObjectId() & ZHM3ItemTemplateWeapon::m_Mask) == ZHM3ItemTemplateWeapon::m_Id);

        pTemplate = GetItemTemplate();
        if ((pTemplate->GetObjectId() & ZHM3ItemTemplateWeapon::m_Mask) == ZHM3ItemTemplateWeapon::m_Id)
            return static_cast<ZHM3ItemTemplateWeapon*>(pTemplate)->GetHM3ItemType();
        return EHM3ItemType::eHM3NoType;
    }

    // vtbl slot 207  PC 0x64A2D0
    void ZHM3ItemWeapon::ChamberActivateAnimation()
    {
        if (m_pAnimChamber == nullptr)
            return;

        m_pGround->ActivateAnim(m_pAnimChamber, 1);
    }

    // vtbl slot 208  PC 0x64A2F0
    void ZHM3ItemWeapon::UseItemActivateAnimation()
    {
        if (m_pGround == nullptr || m_pAnimUse == nullptr)
            return;

        m_pGround->ActivateAnim(m_pAnimUse, 1);
    }

    // vtbl slot 209  PC 0x64BC40
    const char* ZHM3ItemWeapon::GetAnimNameActorReload(int nNumOfReloads)
    {
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        ZASSERT(pTemplate != nullptr);
        ZASSERT((pTemplate->GetObjectId() & ZHM3ItemTemplateWeapon::m_Mask) == ZHM3ItemTemplateWeapon::m_Id);

        // PC tail-jumps to the template's ret-4 getter with the original stack argument.
        return static_cast<ZHM3ItemTemplateWeapon*>(pTemplate)->GetAnimNameActorReload(nNumOfReloads);
    }

    // vtbl slot 210  PC 0x64BC90
    const char* ZHM3ItemWeapon::GetAnimNameActorChamber()
    {
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        ZASSERT(pTemplate != nullptr);
        ZASSERT((pTemplate->GetObjectId() & ZHM3ItemTemplateWeapon::m_Mask) == ZHM3ItemTemplateWeapon::m_Id);

        return static_cast<ZHM3ItemTemplateWeapon*>(pTemplate)->GetAnimNameActorChamber();
    }

    // vtbl slot 211  PC 0x64A0A0
    int ZHM3ItemWeapon::GetClipBoneNr()
    {
        return m_iClipBoneNr;
    }

    // vtbl slot 212  PC 0x64BB60
    void ZHM3ItemWeapon::InitializeMetaKeyEvents(Glacier::Animation::Header* pAnim)
    {
        if (m_pGround == nullptr || pAnim == nullptr)
            return;

        Glacier::Animation::Manager* pManager = Glacier::Animation::instance;
        const Glacier::Animation::ZMetaKey* pMetaKeys = pManager->GetMetaKeyData(pAnim->m_MetaDataOffset);
        const uint32_t lMetaKeyCount = pManager->GetMetaKeyDataLength(pAnim->m_MetaDataOffset);

        for (uint32_t i = 0; i < lMetaKeyCount; ++i)
        {
            const Glacier::Animation::ZMetaKey& rKey = pMetaKeys[i];
            if (rKey.lValue < 0xB || rKey.lValue > 0xD)
                continue;

            if (m_MetaKeyEvents.Count() > 4)
                return;

            const int32_t lValue = static_cast<int32_t>(rKey.lValue);
            m_MetaKeyEvents.Add(&lValue, static_cast<float>(rKey.lFrame));
        }
    }

    // vtbl slot 213  PC 0x64DBB0
    void ZHM3ItemWeapon::UpdateMetaKeyEvents()
    {
        while (m_MetaKeyEvents.Count() > 0)
        {
            // Wait until the playing bone animation has reached the earliest queued event.
            if (m_pBoneAnim->frame < m_MetaKeyEvents.GetSortValue(m_MetaKeyEvents.Count() - 1))
                break;

            const int32_t lEvent = m_MetaKeyEvents.Pop();
            switch (lEvent)
            {
            case 11: // Hide the clip / bullets.
                m_pGround->HideBone(static_cast<uint8_t>(m_iClipBoneNr), true);
                if (m_bSixShooter)
                {
                    for (int i = 2; i < 7; ++i)
                    {
                        char szBoneName[32];
                        Glacier::g_pSysInterface->BeforeFormat()->SPrintF(szBoneName, "w_bone_bullet_0%1d", i);
                        const uint8_t lBoneNr = static_cast<uint8_t>(m_pGround->GetBoneNrFromName(szBoneName));
                        m_pGround->HideBone(lBoneNr, true);
                    }
                }
                break;
            case 12: // Show the clip / bullets.
                m_pGround->HideBone(static_cast<uint8_t>(m_iClipBoneNr), false);
                if (m_bSixShooter)
                {
                    for (int i = 2; i < 7; ++i)
                    {
                        char szBoneName[32];
                        Glacier::g_pSysInterface->BeforeFormat()->SPrintF(szBoneName, "w_bone_bullet_0%1d", i);
                        const uint8_t lBoneNr = static_cast<uint8_t>(m_pGround->GetBoneNrFromName(szBoneName));
                        m_pGround->HideBone(lBoneNr, false);
                    }
                }
                break;
            case 13:
            {
                // Shell/clip spawn. The template asserts a ZHM3ItemTemplateWeapon and reads its
                // clip particle control; each round (six for a six-shooter) launches one casing
                // from its own bullet bone. Every shell after the first reuses the first shell's
                // firing direction.
                Glacier::ZItemTemplate* pBaseTemplate = GetItemTemplate();
                ZASSERT(pBaseTemplate != nullptr);
                ZASSERT((ZHM3ItemTemplateWeapon::m_Mask & pBaseTemplate->GetObjectId()) == ZHM3ItemTemplateWeapon::m_Id);

                auto* pWeaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(pBaseTemplate);
                if (pWeaponTemplate->GetClipParticleControl(true) != nullptr)
                {
                    Glacier::ZBoneModifyBase* pBoneModifier = m_pGround->GetBoneModifier();
                    ZASSERT(pBoneModifier != nullptr);

                    const int lShells = m_bSixShooter ? 6 : 1;
                    Glacier::ZVector3 vSavedDir;
                    for (int k = 0; k < lShells; ++k)
                    {
                        uint8_t lBoneNr;
                        if (m_bSixShooter && k != 0)
                        {
                            char szBoneName[32];
                            Glacier::g_pSysInterface->BeforeFormat()->SPrintF(szBoneName, "w_bone_bullet_0%1d", k + 1);
                            lBoneNr = static_cast<uint8_t>(m_pGround->GetBoneNrFromName(szBoneName));
                        }
                        else
                        {
                            lBoneNr = static_cast<uint8_t>(m_iClipBoneNr);
                        }

                        Glacier::ZMat3x3 matBone;
                        Glacier::ZVector3 vBonePos;
                        pBoneModifier->GetIKBoneMatPos(matBone, vBonePos, lBoneNr, m_pGround, nullptr);

                        Glacier::ZMat3x3 matGround;
                        Glacier::ZVector3 vGroundPos;
                        m_pGround->GetMatPos(matGround, vGroundPos);
                        Glacier::mmmul(matBone.data, matGround.data);
                        Glacier::TransformRootVector(vBonePos, matGround);
                        vBonePos += vGroundPos;

                        Glacier::ZMat3x3 matRoot;
                        Glacier::ZVector3 vRootPos;
                        GetMainItemRootTM(reinterpret_cast<float*>(&matRoot), reinterpret_cast<float*>(&vRootPos));
                        Glacier::mmmul(matBone.data, matRoot.data);
                        Glacier::TransformRootVector(vBonePos, matRoot);
                        vBonePos += vRootPos;

                        // Direction from the stored clip position towards the bullet bone.
                        Glacier::ZVector3 vDir = m_vClipPosOld;
                        Glacier::TransformRootVector(vDir, matRoot);
                        vDir += vRootPos;
                        vDir -= vBonePos;
                        Glacier::vnorm(vDir.Get());

                        if (m_bSixShooter && k == 0)
                            vSavedDir = vDir;

                        auto* pClipControl = static_cast<ZHM3ClipParticleControl*>(pWeaponTemplate->GetClipParticleControl(true));
                        pClipControl->SpawnClipAtMatPosSpeed(matBone, vBonePos,
                            (m_bSixShooter && k != 0) ? vSavedDir : vDir, this, m_bSixShooter);
                    }
                }

                m_pGround->HideBone(static_cast<uint8_t>(m_iClipBoneNr), true);
                break;
            }
            default:
                break;
            }
        }

        // The PC rebuilds m_vClipPosOld through ZBoneModifyBase::GetIKBoneMatPos +
        // ZGEOM::GetMatPos + TransformRootVector.
        if (m_MetaKeyEvents.Count() > 1)
        {
            Glacier::ZBoneModifyBase* pBoneModifier = m_pGround->GetBoneModifier();
            ZASSERT(pBoneModifier != nullptr);

            Glacier::ZMat3x3 matBone;
            Glacier::ZMat3x3 mat;
            Glacier::ZVector3 vPos;
            pBoneModifier->GetIKBoneMatPos(matBone, m_vClipPosOld, static_cast<uint8_t>(m_iClipBoneNr), m_pGround, nullptr);
            m_pGround->GetMatPos(mat, vPos);
            TransformRootVector(m_vClipPosOld, mat);
            m_vClipPosOld += vPos;
        }
    }

    // vtbl slot 214  PC 0x64A1C0
    void ZHM3ItemWeapon::UpdateReloadShellAnim()
    {
        UpdateReloadShellAnimMetaKeys();
    }

    // vtbl slot 215  PC 0x64A1D0
    void ZHM3ItemWeapon::UpdateReloadShellAnimMetaKeys()
    {
        if (m_pBoneAnim == nullptr)
            return;

        const int32_t lFrame = static_cast<int32_t>(m_pBoneAnim->frame);
        if (lFrame == m_nCurFrame)
            return;

        m_nCurFrame = lFrame;

        Glacier::Animation::Manager* pManager = Glacier::Animation::instance;

        const Glacier::Animation::ZMetaKey* pMetaKeys = pManager->GetMetaKeyData(m_pAnimReload->m_MetaDataOffset);
        const uint32_t lMetaKeyCount = pManager->GetMetaKeyDataLength(m_pAnimReload->m_MetaDataOffset);

        for (uint32_t i = 0; i < lMetaKeyCount; ++i)
        {
            const Glacier::Animation::ZMetaKey& rKey = pMetaKeys[i];
            if (static_cast<int32_t>(rKey.lFrame) != lFrame)
                continue;

            const int32_t lBoneNr = m_pGround->GetBoneNrFromName("w_bone_shell");
            if (lBoneNr == 0)
                return;

            if (rKey.lValue == 11)
            {
                m_pGround->HideBone(static_cast<uint8_t>(lBoneNr), true);
            }
            else if (rKey.lValue == 12)
            {
                m_pGround->HideBone(static_cast<uint8_t>(lBoneNr), false);
            }
        }
    }

    // vtbl slot 216  PC 0x64E600
    bool ZHM3ItemWeapon::FireAnimCallback(Glacier::Animation::ActiveAnimation* pAnim, float frame, float deltaFrame, unsigned int lBoneNr)
    {
        if (lBoneNr == 0)
            return true;

        ZASSERT(m_pGround != nullptr);
        Glacier::ZBoneModifyBase* pBoneModifier = m_pGround->GetBoneModifier();
        ZASSERT(pBoneModifier != nullptr);

        // First call after the bullet bone was reset: seed m_vClipPosOld from the bone matrix.
        if (m_vClipPosOld.x == 0.0f && m_vClipPosOld.y == 0.0f && m_vClipPosOld.z == 0.0f)
        {
            Glacier::ZMat3x3 matBone;
            Glacier::ZVector3 vPos;
            pBoneModifier->GetIKBoneMatPos(matBone, vPos, static_cast<uint8_t>(lBoneNr), m_pGround, nullptr);

            Glacier::ZMat3x3 mat;
            Glacier::ZVector3 vGroundPos;
            m_pGround->GetMatPos(mat, vGroundPos);
            Glacier::mmmul(matBone.data, mat.data);
            TransformRootVector(vPos, mat);
            vPos += vGroundPos;
            m_vClipPosOld = vPos;
            return true;
        }

        ZHM3ItemTemplateWeapon* pTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(this);
        ZASSERT(pTemplate != nullptr);
        if (pTemplate->GetClipParticleControl(false) != nullptr)
        {
            // Far end of the bullet bone: derive the casing matrix/position from the bone and
            // launch it from the stored clip position (m_vClipPosOld).
            Glacier::ZMat3x3 matBone;
            Glacier::ZVector3 vBonePos;
            pBoneModifier->GetIKBoneMatPos(matBone, vBonePos, static_cast<uint8_t>(lBoneNr), m_pGround, nullptr);

            Glacier::ZMat3x3 matGround;
            Glacier::ZVector3 vGroundPos;
            m_pGround->GetMatPos(matGround, vGroundPos);
            Glacier::mmmul(matBone.data, matGround.data);
            Glacier::TransformRootVector(vBonePos, matGround);
            vBonePos += vGroundPos;

            Glacier::ZMat3x3 matRoot;
            Glacier::ZVector3 vRootPos;
            GetMainItemRootTM(reinterpret_cast<float*>(&matRoot), reinterpret_cast<float*>(&vRootPos));
            Glacier::mmmul(matBone.data, matRoot.data);
            Glacier::TransformRootVector(vBonePos, matRoot);
            vBonePos += vRootPos;

            Glacier::ZVector3 vDir = m_vClipPosOld;
            Glacier::TransformRootVector(vDir, matRoot);
            vDir += vRootPos;
            vDir -= vBonePos;
            Glacier::vnorm(vDir.Get());

            auto* pClipControl = static_cast<ZHM3ClipParticleControl*>(pTemplate->GetClipParticleControl(false));
            pClipControl->SpawnClipAtMatPosSpeed(matBone, vBonePos, vDir, this, false);
        }

        m_pGround->HideBone(static_cast<uint8_t>(lBoneNr), true);

        (void)pAnim;
        (void)frame;
        (void)deltaFrame;
        return true;
    }

    // vtbl slot 217  PC 0x580400
    bool ZHM3ItemWeapon::IsDetectable()
    {
        return true;
    }

    // PC resolver construction 0x746CA0 / 0x746CC0 (ID words at 0x9B1BB0 / 0x9B1BBC).
    STATIC_CLASS_VAR_IMPL(ZHM3ItemWeapon, Glacier::ZMessageResolver, s_msgActivatePianoWire, 0x009B1BA8, {"MSG_ACTIVATEPIANOWIRE"});
    STATIC_CLASS_VAR_IMPL(ZHM3ItemWeapon, Glacier::ZMessageResolver, s_msgDeactivatePianoWire, 0x009B1BB4, {"MSG_DEACTIVATEPIANOWIRE"});

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // The PC chain is laid out tail-first; the head (m_fRecoilDamping) is the FirstProperty
        // passed to DECLARE_GEOM_CLASS_IMPL. Game offset -> class offset = +4
        // (ZHM3ItemWeapon::Info.First is 0x80FA10). The PC m_Name pointers are all null, so the
        // names below come from the PS2 records (0x94C560..), which share the same field order for
        // this class. The PC-only six-shooter node has an unrecoverable name and remains anonymous.
        static Glacier::RTP::ZDataProperty<uint32_t> CurrentSound{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_rCurrentSound", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = reinterpret_cast<uint32_t*>(CLASS_PROPERTY(ZHM3ItemWeapon, m_rCurrentSound))};

        static Glacier::RTP::ZDataProperty<bool> SixShooter{
            .m_Node = {.m_Next = CurrentSound, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_bSixShooter)};

        static Glacier::RTP::ZDataProperty<bool> BeingReloaded{
            .m_Node = {.m_Next = SixShooter, .m_Name = "m_bBeingReloaded", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_bBeingReloaded)};

        static Glacier::RTP::ZDataProperty<bool> DualWeapon{
            .m_Node = {.m_Next = BeingReloaded, .m_Name = "m_bDualWeapon", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_bDualWeapon)};

        static Glacier::RTP::ZDataProperty<float[3]> ClipPosOld{
            .m_Node = {.m_Next = DualWeapon, .m_Name = "m_vClipPosOld", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZHM3ItemWeapon, m_vClipPosOld))};

        static Glacier::RTP::ZDataProperty<int> CurFrame{
            .m_Node = {.m_Next = ClipPosOld, .m_Name = "m_nCurFrame", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_nCurFrame)};

        static Glacier::RTP::ZDataProperty<int> ClipBoneNr{
            .m_Node = {.m_Next = CurFrame, .m_Name = "m_iClipBoneNr", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_iClipBoneNr)};

        static Glacier::RTP::ZDataProperty<float> RecoilMasterValue{
            .m_Node = {.m_Next = ClipBoneNr, .m_Name = "m_fRecoilMasterValue", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_fRecoilMasterValue)};

        static Glacier::RTP::ZDataProperty<float> RecoilShotImpact{
            .m_Node = {.m_Next = RecoilMasterValue, .m_Name = "m_fRecoilShotImpact", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_fRecoilShotImpact)};

        static Glacier::RTP::ZDataProperty<float> RecoilDamping{
            .m_Node = {.m_Next = RecoilShotImpact, .m_Name = "m_fRecoilDamping", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeapon, m_fRecoilDamping)};
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZHM3ItemWeapon,        // ClassName
        Glacier::ZItemWeapon,  // BaseClass
        0x009B16A8,            // OldClassInfoAddr
        "ZHM3ItemWeapon",      // FactoryName
        0x0,                   // FactoryNameAddr (documentation only; not bound by the macro)
        cProperties::RecoilDamping, // FirstProperty
        0x0080FA24,            // PropertiesAddr (ZHM3ItemWeapon::Info)
        0x009B1508,            // IdAddr (ZHM3ItemWeapon::m_Id)
        0x009B150C             // MaskAddr (ZHM3ItemWeapon::m_Mask)
    );
#   pragma endregion
}
