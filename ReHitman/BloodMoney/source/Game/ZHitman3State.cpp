#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    // PC 0x580400, slot 57.
    bool ZHitman3::WantViewPrimHideUnhideRequest() const
    {
        return true;
    }

    // PC 0x580400, slot 141.
    bool ZHitman3::Use2Skeletons()
    {
        return true;
    }

    // PC 0x5EB2C0, slot 58.
    bool ZHitman3::WantViewPrimHide(uint8_t lodControl, bool firstPersonCamera) const
    {
        if (!m_bVisibleToCameraUpdate)
            return true;
        if (!m_bFirstPersonModeBones)
            return (lodControl & 1u) == 0;
        if (firstPersonCamera)
            return (lodControl & 0x80u) == 0;
        return WantViewPrimHideMirrors(lodControl);
    }

    // PC 0x5EB310, slot 59.
    bool ZHitman3::WantViewPrimHideMirrors(uint8_t lodControl) const
    {
        return (m_CurrentStatusExtended & 0x40000u) != 0 || (lodControl & 1u) == 0;
    }

    // PC 0x600EA0, slot 61.
    uint8_t ZHitman3::GetLODMaskOverride() const
    {
        return 0xFF;
    }

    // PC 0x5EB2B0, slot 62; only AL is the native return value.
    uint8_t ZHitman3::GetSortPriority() const
    {
        return m_bFirstPersonModeBones ? 9 : 7;
    }

    // PC 0x5ECFC0, slot 245.
    bool ZHitman3::IsRunning() const
    {
        return GetMovementSpeedPrc() >= static_cast<double>(0.8f)
            && (m_CurrentStatus & 0x19u) != 0;
    }

    // PC 0x5F6E10, slot 246.
    bool ZHitman3::IsSneaking() const
    {
        return (m_CurrentStatusExtended & 0x180800u) != 0
            && (m_CurrentStatus & 0x1E01Fu) != 0;
    }

    // PC 0x5F3970, slot 252.
    void ZHitman3::GetVisionPos(Glacier::ZVector3& position)
    {
        if ((BaseGeom()->m_lControl & 0x1000u) != 0)
        {
            Glacier::ZCTRLIKLNKOBJ::GetVisionPos(position);
            return;
        }

        position.Reset();
        GetRootPoint(position);
        if ((m_CurrentStatusExtended & (0x20u | 0x80000u)) != 0)
            position.y += 100.0f;
        else if ((m_CurrentStatus & 0x400u) != 0 || (m_CurrentStatusExtended & 0x100000u) != 0)
            position.y += 130.0f;
        else
            position.y += 160.0f;
    }

    // PC 0x5FE010, slot 335.
    Glacier::SREF ZHitman3::PlayFootStep(Glacier::ZLNKWHANDS::EFootSide side)
    {
        using namespace Glacier;
        const auto crouchSneaking = [this]()
        {
            return (m_CurrentStatusExtended & 0x80000u) == 0
                && ((m_CurrentStatus & 0x400u) != 0 || (m_CurrentStatusExtended & 0x100000u) != 0);
        };
        if (crouchSneaking() || (m_CurrentStatusExtended & 0x20u) != 0
            || (m_CurrentStatusExtended & 0x80000u) != 0
            || (m_CurrentStatusExtended & 0x180800u) != 0
            || !g_pSysInterface->GetSoundDll())
            return 0;

        ZMat3x3 matrix;
        ZVector3 position;
        if (side == eRIGHT || side == LEFT)
            GetIKBoneMatPos(side == eRIGHT ? RToeBoneIndex() : LToeBoneIndex(), matrix, position);
        else
            GetMatPos(matrix, position);

        // Glacier stores its Z axis in the first matrix vector.
        vaddscalar(position.Get(), position.Get(), matrix.ZAxis().Get(), 10.0f);
        const auto mappingMaterial = m_SoundMappingMaterial;
        COLI collision;
        collision.lp = position;
        GetRootPoint(collision.lp);
        collision.lp.y += 20.0f;
        collision.ln = ZVector3(0.0f, -50.0f, 0.0f);
        collision.m_bBothSides = false;

        int soundMaterial;
        if (g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, GT_StdObjs, 7, -1, true, false))
        {
            if (!mappingMaterial || m_MaterialProperty_SoundMaterial.m_Value <= 0)
                return 0;
            soundMaterial = collision.m_iColiMaterialDescId;
        }
        else
            soundMaterial = m_ContactMaterialDescID.m_Value;

        // PC 0x51F080 is a scalar resource lookup, with a zero-material bypass.
        const int materialResource = soundMaterial
            ? *BS_Runtime::ZMaterialDescriptionDB::Instance().GetProperty<int>(
                BS_Runtime::PT_ResID_Audio, soundMaterial, m_MaterialProperty_SoundMaterial.m_Value)
            : 0;
        auto soundIndex = g_pSysInterface->GetSoundDll()->GetMapping(mappingMaterial, materialResource);
        if (!soundIndex)
            return 0;

        auto soundEvent = m_lFootStepEvent;
        if (!m_bFootStepSoundsEnabled)
            soundIndex = 0;
        if (!m_bFootStepEventsEnabled || crouchSneaking())
            soundEvent = 0;

        const auto sound = BaseGeom()->ParentGroup()->AddSound3d(
            matrix.data, position.Get(), soundIndex, soundEvent, GetRef(), 0);
        // Re-evaluate after audio callbacks, as PC does, even though entry rejects this state.
        if (crouchSneaking())
        {
            if (auto* object = g_pSysInterface->m_pEngineData->SRefToPtr(sound))
                object->SetVolumeAttenuation(object->GetVolumeAttenuation() * 0.125f);
        }
        return sound;
    }

    // PC 0x5F17C0, slot 336.
    bool ZHitman3::IsFirstPersonCamera() const
    {
        if (!m_pCameraControl)
            return false;
        const auto mode = m_pCameraControl->m_eActiveMode;
        return mode == eCameraMode_1stPerson || mode == eCameraMode_Scope || mode == eCameraMode_Binocular;
    }

    // PC 0x5F8EA0, slot 337.
    float ZHitman3::GetCombatStrength()
    {
        auto* weapon = GetRHandWeapon();
        if (!weapon || (weapon->GetObjectId() & ZHM3ItemWeapon::m_Mask) != ZHM3ItemWeapon::m_Id)
            return 0.0f;
        auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(weapon->GetWeaponTemplate());
        return static_cast<float>(static_cast<double>(weaponTemplate->GetWeaponStrength())
                    * (static_cast<double>(m_fHitpoints) / m_fHitpointsMax));
    }

    // PC 0x600EB0, slot 360. The speed threshold belongs to both predicates.
    bool ZHitman3::IsWalking()
    {
        return GetMovementSpeedPrc() <= static_cast<double>(0.8f)
            && (m_CurrentStatus & 0x19u) != 0;
    }

    // PC 0x5F70B0, slot 387. Native compares the entire species DWORD.
    bool ZHitman3::IsValidEnemy(Glacier::ZGEOM* geom)
    {
        return geom && (geom->GetObjectId() & ZHM3Actor::m_Mask) == ZHM3Actor::m_Id
            && static_cast<ZHM3Actor*>(geom)->m_ActorSpeciesValue == 0;
    }
}
