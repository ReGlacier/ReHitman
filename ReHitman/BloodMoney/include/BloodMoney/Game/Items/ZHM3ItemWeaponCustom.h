#pragma once

#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ESilencerType.h>
#include <BloodMoney/Game/Items/EScopeType.h>
#include <BloodMoney/Game/Items/EUpgradeType.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Hitman
{
    class ZHM3ItemWeaponCustomTemplate;

    using ZStackArrayVisibleBones = Glacier::ZStackArray<20, uint32_t>;

    class ZHM3ItemWeaponCustom : public ZHM3ItemWeapon
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3ItemWeaponCustom, 0x10042Du);

        ZHM3ItemWeaponCustom(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        ~ZHM3ItemWeaponCustom() override;

        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit2() override;
        void CopyData(const Glacier::ZGEOM* source) override;
        void ReloadStartActivateAnimation() override;
        bool WantDrawBufferControl() const override;
        Glacier::WEAPONOPERATION GetWeaponOperation() override;
        void SetWeaponOperation(Glacier::WEAPONOPERATION weaponOperation) override;
        int GetNumOfBulletsPerReloadCycle() override;

        // PC slots 218 and 219.
        virtual void GetAnims();
        virtual void SetMuzzleVelocity(float fVelocity);

        void AddUpgrade(EUpgradeType upgrade);
        void ApplyUpgrades(bool bApply);
        void UpdateWeaponPartDrawStatus();
        void ClearUpgrades();
        void SetSilencerType(ESilencerType type);
        void SetScopeType(EScopeType type);
        void SetBiPod(bool bEnabled);
        void SetLightWeightFrame(bool bEnabled);
        void SetCanPenetrate(bool bCanPenetrate);
        void SetProjectilesPerMagazine(int32_t lCount);
        void SetNearDamage(float fDamage);
        void SetFarDamage(float fDamage);
        void SetRecoilStrengthX(float fStrength);
        void SetRecoilStrengthY(float fStrength);
        void SetPrecisionDegrees(float fDegrees);
        float GetRecoilStrengthY();
        float GetPrecisionDegrees();
        float GetNearDamage();
        float GetFarDamage();
        bool HasUpgrade(int upgrade) const;

        int32_t GetBoneIdFromBoneName(const char* psBoneName) const;
        void AddVisibleBone(const char* psBoneName);
        void HideBone(uint32_t lBoneId, bool bHide);
        void RemoveVisibleBone(uint32_t lBoneId);
        void RemoveVisibleBone(const char* psBoneName);
        ZHM3ItemWeaponCustomTemplate* GetHM3WeaponTemplate();

        ZStackArrayVisibleBones m_VisibleBones;
        Glacier::Animation::Header* m_pAnimReloadBoltAction;
        Glacier::Animation::Header* m_pAnimReloadDoubleCapMag;
        Glacier::Animation::Header* m_pAnimReloadBeltFeeding;
        int32_t m_nNumOfReloads;
    };
    RE_VERIFY_SIZE(ZHM3ItemWeaponCustom, 0x1C0);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustom, m_VisibleBones, 0x15C);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustom, m_pAnimReloadBoltAction, 0x1B0);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustom, m_pAnimReloadDoubleCapMag, 0x1B4);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustom, m_pAnimReloadBeltFeeding, 0x1B8);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustom, m_nNumOfReloads, 0x1BC);
}
