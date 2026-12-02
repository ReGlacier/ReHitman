#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Animation/ZAnimVariationHandle.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/RTP/PropertyTypes.h>

#include <BloodMoney/Game/ZHM3ClipParticleControl.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/Items/EHM3WeaponScope.h>
#include <BloodMoney/Game/Items/ESilencerType.h>
#include <BloodMoney/Game/Items/EHM3RecoilRandom.h>

namespace Hitman
{
    class ZHM3ItemTemplateWeapon : public Glacier::ZItemTemplateWeapon
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZHM3ItemTemplateWeapon, 0x100429u);

        // methods
        ZHM3ItemTemplateWeapon(const char* psName, Glacier::ZBaseGeom* pBaseGeom);

        // vtbl (RTTI)
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;

        //vftable
        virtual EHM3ItemType GetHM3ItemType();
        virtual EHM3RecoilRandom GetRecoilRandom();
        virtual float GetRecoilStrengthX();
        virtual float GetRecoilStrengthY();
        virtual bool GetLaserIndicator();
        virtual bool GetRedDot();
        virtual bool CanPackIntoSuitcase();
        virtual EHM3WeaponScope GetScope();
        virtual ESilencerType GetSilencerType();
        virtual float GetWeaponStrength();
        virtual Glacier::ZAnimVariationHandle Get1stPersonAimId();
        virtual Glacier::ZAnimVariationHandle Get1stPersonRecoilId();
        virtual const char* GetAnimNameActorReload(int);
        virtual const char* GetAnimNameActorChamber();
        virtual void* GetClipParticleControl(bool);

        void GetClipParticle(Glacier::ZGEOMREF& value);
        void SetClipParticle(const Glacier::ZGEOMREF& value);
        void GetFireShellParticle(Glacier::ZGEOMREF& value);
        void SetFireShellParticle(const Glacier::ZGEOMREF& value);

        // vftable (base overrides implemented by this class; slots inherited from Glacier)
        // PC slots: 4 PostLoad, 82 ClassInit, 83 ClassInit2, 172 HasSniperMode, 149 GetItemClassId
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void ClassInit() override;
        void ClassInit2() override;
        void CopyData(const Glacier::ZGEOM* source) override;
        bool HasSniperMode() override;
        uint32_t GetItemClassId() const override;

        //data (total size is 0x1A0, ZItemTemplateWeapon size is 0x15C)
        Glacier::ZAnimVariationHandle m_1stPersonAimId;
        Glacier::ZAnimVariationHandle m_1stPersonRecoilId;
        EHM3ItemType m_eHM3ItemType;
        ZHM3ClipParticleControl* m_pClipParticleControl;
        ZHM3ClipParticleControl* m_pFireShellParticleControl;
        EHM3RecoilRandom m_eHM3RecoilRandom;
        float m_fRecoilStrengthX;
        float m_fRecoilStrengthY;
        EHM3WeaponScope m_eScope;
        Glacier::ZRTString m_pAnimNameActorReload;
        Glacier::ZRTString m_pAnimNameActorChamber;
        Glacier::ZRTString m_pAnimName1stPersonAim;
        Glacier::ZRTString m_pAnimName1stPersonRecoil;
        float RecognitionDistance;
        float m_PelvisUpDown;
        float m_PelvisFrontBack;
        float m_PelvisLeftRight;
        ESilencerType m_eSilencerType;
    };
    RE_VERIFY_SIZE(ZHM3ItemTemplateWeapon, 0x1A0); // Verified
}