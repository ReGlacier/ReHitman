#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/Animation/ZAnimVariationHandle.h>
#include <Glacier/Items/EWeaponOperation.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ESilencerType.h>
#include <BloodMoney/Game/Items/EScopeType.h>
#include <BloodMoney/Game/Items/EAmmoType.h>


#include <BloodMoney/Game/ZHM3ClipParticleControl.h>

namespace Hitman
{
    class ZHM3ItemWeaponCustom;

    class ZHM3ItemWeaponCustomTemplate : public ZHM3ItemTemplateWeapon
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZHM3ItemWeaponCustomTemplate, 0x10042Cu);

        // methods
        ZHM3ItemWeaponCustomTemplate(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        ~ZHM3ItemWeaponCustomTemplate() override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        void ClassInit() override;
        void CopyData(const Glacier::ZGEOM* source) override;
        uint32_t GetItemClassId() const override;
        bool HasSniperMode() override;
        float GetTimeBetweenShots() override;
        float GetMuzzleVelocity() override;
        float GetNearRange() override;
        float GetFarRange() override;
        float GetPrecisionDegrees() override;
        int GetDefaultProjectilesPerMagazine() override;
        bool GetLaserIndicator() override;
        bool GetRedDot() override;
        ESilencerType GetSilencerType() override;
        Glacier::ZAnimVariationHandle Get1stPersonRecoilId() override;
        const char* GetAnimNameActorReload(int nNumOfReloads) override;
        void* GetClipParticleControl(bool bHasMagazine) override;

        // vtbl (RTTI)
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;

        // types
        struct SCustomWeaponData {
            ESilencerType m_eSilencerType;
            EScopeType m_eScopeType;
            Glacier::EWeaponOperation m_eWeaponOperation;
            EAmmoType m_eAmmoType;
            bool m_bNightVision : 1;
            bool m_bLaserIndicator : 1;
            bool m_bRedDot : 1;
            bool m_bFlashLight : 1;
            bool m_bDoubleCapacityAmmo : 1;
            bool m_bHasMagazine : 1;
            bool m_bBiPod : 1;
            bool m_bLightWeightFrame : 1;
            bool m_bBarrelExtension : 1;
            bool m_bReloadBoost : 1;
            bool m_bTrippleAmmo : 1;
        };
        RE_VERIFY_SIZE(SCustomWeaponData, 0x14);

        struct SDefaultValues
        {
            uint32_t m_WeaponOperations;
            float    m_fMuzzleVelocity;
            float    m_fPrecisionDeg;
            float    m_fNearRange;
            float    m_fFarRange;
            float    m_fDamageMultiplier;
            float    m_fImpact;
            float    m_fTimeBetweenShot;
            bool     m_bCanFireProjectiles;
            bool     m_bCanHaveMagazines;
            bool     m_bSniperMode;
            RE_ADD_PADDING(1); 
            int32_t  m_eHM3RecoilRandom;
            float    m_fRecoilStrengthX;
            float    m_fRecoilStrengthY;
            int32_t  m_eScope;
            int32_t  m_eSilencerType;   
        };
        RE_VERIFY_SIZE(SDefaultValues, 0x38);

        /// vftable
        virtual void* GetCustomData();
        virtual void SetMuzzleVelocity(float);


        void SetupDefaultValues();
        void ApplyDefaultValues();
        void ClearUpgrades();
        float GetImpact() const;
        bool HasUpgrade(int upgrade) const;
        void SetWeaponOperation(Glacier::WEAPONOPERATION operation);
        void SetNearRange(float fRange);
        void SetFarRange(float fRange);
        void SetImpact(float fImpact);
        void SetTimeBetweenShots(float fTime);
        void ExchangeSavedGameData(Glacier::ISerializerStream& stream);
        void GetLargeClipParticle(Glacier::ZGEOMREF& value);
        void SetLargeClipParticle(const Glacier::ZGEOMREF& value);
        void GetShellParticle(Glacier::ZGEOMREF& value);
        void SetShellParticle(const Glacier::ZGEOMREF& value);

        /// data (total size is 0x1FC, base size is 0x1A0)
        Glacier::REFTAB* m_pUpgrades;
        ZHM3ClipParticleControl* m_pLargeClipParticleControl;
        ZHM3ClipParticleControl* m_pShellParticleControl;
        SCustomWeaponData m_CustomData;
        SDefaultValues m_DefaultValues;
        Glacier::ZAnimVariationHandle m_CustomHBAnimHandle;
    };
    RE_VERIFY_SIZE(ZHM3ItemWeaponCustomTemplate, 0x1FC);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustomTemplate, m_pUpgrades, 0x1A0);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustomTemplate, m_pLargeClipParticleControl, 0x1A4);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustomTemplate, m_pShellParticleControl, 0x1A8);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustomTemplate, m_CustomData, 0x1AC);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustomTemplate, m_DefaultValues, 0x1C0);
    RE_VERIFY_OFFSET(ZHM3ItemWeaponCustomTemplate, m_CustomHBAnimHandle, 0x1F8);
}