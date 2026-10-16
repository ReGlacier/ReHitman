#pragma once
#include <Glacier/CBaseEvent.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier { class ZAction; class ZItem; class ZItemTemplate; }

namespace Hitman
{
    class ZPlaceItemToPos : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZPlaceItemToPos);
        ZPlaceItemToPos();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void PostInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void EditorCommand(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        bool CanPlace();

        // Typed input seam for the native inventory/hand predicates; no stored test state.
        bool CanPlace(Glacier::ZItem* right, Glacier::ZItem* left, Glacier::REFTAB* inventory) const;
        void SelectItemFromHands(Glacier::ZItem* right, Glacier::ZItem* left);
        static Glacier::ZMessageResolver m_msgPlaceItemToPos;

        Glacier::REFTAB m_AffectedGeoms;
        Glacier::ZREF m_rItem;
        Glacier::ZREF m_rItemTemplate;
        Glacier::ZAction* m_pAction;
        Glacier::ZItem* m_pItem;
        Glacier::ZItemTemplate* m_pItemTemplate;
        bool m_bEnablePickup;
    };
    RE_VERIFY_SIZE(ZPlaceItemToPos, 0x64);
    RE_VERIFY_OFFSET(ZPlaceItemToPos, m_AffectedGeoms, 0x30);
    RE_VERIFY_OFFSET(ZPlaceItemToPos, m_rItem, 0x4C);
    RE_VERIFY_OFFSET(ZPlaceItemToPos, m_rItemTemplate, 0x50);
    RE_VERIFY_OFFSET(ZPlaceItemToPos, m_pAction, 0x54);
    RE_VERIFY_OFFSET(ZPlaceItemToPos, m_pItem, 0x58);
    RE_VERIFY_OFFSET(ZPlaceItemToPos, m_pItemTemplate, 0x5C);
    RE_VERIFY_OFFSET(ZPlaceItemToPos, m_bEnablePickup, 0x60);
}
