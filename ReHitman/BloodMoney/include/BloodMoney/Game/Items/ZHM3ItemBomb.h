#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZMessageResolver.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>

namespace Glacier
{
    struct COLI;
}

namespace Hitman
{
    class ZHM3ItemTemplateBomb;

    class ZHM3ItemBomb : public ZHM3ItemWeapon
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZHM3ItemBomb, 0x100450u);

        // vtbl (RTTI)
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;

        // methods
        // PC 0x6506E0. Initializes the explosion state and the room-shatter list.
        ZHM3ItemBomb(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        ~ZHM3ItemBomb() override;

        // PC slots 82 / 87, 0x64AAA0 / 0x651260.
        void ClassInit() override;
        void ClassFrameUpdate() override;
        // PC slots 89 / 151, 0x650760 / 0x64AAD0.
        int32_t ClassCommand(Glacier::ZMSGID msg, void* pData) override;
        bool SetState(Glacier::ITEMSTATE state, Glacier::CCom* pCom) override;

        // static
        // PC 0x009B1A08 ("GetRoomShatterList") and 0x009B1A14 ("GetRoomShotActivateList").
        STATIC_CLASS_VAR(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgGetRoomShatterList);
        STATIC_CLASS_VAR(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgGetRoomShotActivateList);
        STATIC_CLASS_VAR(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgProjectileHit);
        STATIC_CLASS_VAR(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgHM3ExplodeBomb);
        STATIC_CLASS_VAR(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgHM3ExplodeBombNoDelay);
        STATIC_CLASS_VAR(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgExplodeBomb);
        STATIC_CLASS_VAR(ZHM3ItemBomb, Glacier::ZMessageResolver, m_msgExplosionSplash);

        // api
        void Explode();
        // PC 0x64CE00. Spawns the template's effect group at the bomb's root transform.
        void ActivateEffect();
        ZHM3ItemTemplateBomb* GetHM3ItemTemplateBomb() const;
        void SetPlaceBombActionGeom(Glacier::ZGEOM* pGeom) { m_pPlaceBombActionGeom = pGeom; }
        void UpdateExplosion();
        void ApplyDamage(Glacier::COLI* pColi);
        void ProjectileHitEvent(float fDamage, Glacier::COLI* pColi);
        void SendDamageShatter(Glacier::ZGEOM* pGeom, const Glacier::ZVector3& vPosition);

        // data (total size is 0x2A0, base size is 0x15C)
        bool m_bExploded;
        bool m_bExploding;
        bool m_bTimerActivated;
        RE_ADD_PADDING(1);
        uint32_t m_iNumberOfTargets;
        Glacier::ZBaseGeom* m_pTargets[30];
        uint32_t m_iTargetCheck;
        Glacier::TIMETYPE m_ttTimeToExplode;
        uint32_t m_iNumberOfLines;
        Glacier::REFTAB32 m_Lines;
        Glacier::ZGEOM* m_pPlaceBombActionGeom;
        uint32_t m_nTopEvCamId;
        Glacier::TIMETYPE m_ttTopViewCamStartTime;

    };
    RE_VERIFY_SIZE(ZHM3ItemBomb, 0x2A0);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_bExploded, 0x15C);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_bExploding, 0x15D);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_bTimerActivated, 0x15E);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_iNumberOfTargets, 0x160);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_pTargets, 0x164);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_iTargetCheck, 0x1DC);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_ttTimeToExplode, 0x1E0);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_iNumberOfLines, 0x1E4);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_Lines, 0x1E8);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_pPlaceBombActionGeom, 0x294);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_nTopEvCamId, 0x298);
    RE_VERIFY_OFFSET(ZHM3ItemBomb, m_ttTopViewCamStartTime, 0x29C);
}