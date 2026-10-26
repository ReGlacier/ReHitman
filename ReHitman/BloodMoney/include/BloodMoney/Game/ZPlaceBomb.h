#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>


namespace Hitman
{
    enum EPlaceItemType 
    {
        PLACEITEMTYPE_BOMB = 0,
        PLACEITEMTYPE_SUITCASE = 1,
    };

    class ZPlaceBomb : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZPlaceBomb);
        STATIC_CLASS_VAR(ZPlaceBomb, Glacier::ZMessageResolver, m_msgActivate);
        STATIC_CLASS_VAR(ZPlaceBomb, Glacier::ZMessageResolver, m_msgPlaceBomb);
        STATIC_CLASS_VAR(ZPlaceBomb, Glacier::ZMessageResolver, m_msgExplodeBomb);

        ZPlaceBomb();
        ~ZPlaceBomb() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void PostInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        bool CanPlace();

        // data
        Glacier::REFTAB m_AffectedGeoms;
        Glacier::ZREF m_rRigGeom;
        EPlaceItemType m_iItemType;
        bool m_bPickupable;
        Glacier::ZAction* m_pAction;
        Glacier::ZItem* m_pItem;
        Glacier::Animation::Header* m_pAnim;
        Glacier::Animation::Header* m_pAnim2;
        int m_iCallBackFrame;
        Glacier::ZRTString m_szActionName;
    }; // Size 0x70
    RE_VERIFY_SIZE(ZPlaceBomb, 0x70);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_AffectedGeoms, 0x30);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_rRigGeom, 0x4C);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_iItemType, 0x50);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_bPickupable, 0x54);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_pAction, 0x58);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_pItem, 0x5C);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_pAnim, 0x60);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_pAnim2, 0x64);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_iCallBackFrame, 0x68);
    RE_VERIFY_OFFSET(ZPlaceBomb, m_szActionName, 0x6C);
}