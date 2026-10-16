#pragma once

#include <BloodMoney/Game/UI/ZActionMenuBase.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZAction.h>

namespace Glacier { class ZItemContainer; }
namespace Hitman
{
    class ZActionMenu : public ZActionMenuBase
    {
    public:
        DECLARE_ROUT_CLASS(ZActionMenu);
        ZActionMenu() = default;
        ~ZActionMenu() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void UpdateEntryList() override;
        void CheckSetRemainingActions() override;
        bool IgnoreAction(Glacier::ZAction* action) override;
        virtual void ForceUpdateEntryList();
        sActionEntry GetFastFocused();
        bool IsSelectedActionAvailable() const;
        bool IsPlaceActionAvailable();
        bool IsRetrieveActionAvailable();
        bool IsItemContainerHasPlaceItemAction(Glacier::ZItemContainer* container);
        bool IsItemContainerHasRetrieveItemAction(Glacier::ZItemContainer* container);
        void SetCurrentPlaceAction();
        void SetCurrentRetrieveAction();
        static int CountPlaceItems(Glacier::ZGEOM* container);
        static int CountRetrieveItems(Glacier::ZGEOM* container);
        static Glacier::ZItem* GetFirstPlaceItem(Glacier::ZItemContainer* container);
        static Glacier::ZItem* GetFirstRetrieveItem(Glacier::ZItemContainer* container);
        static bool IsRetrievableItem(Glacier::ZREF item);
        bool SetSingleItemEntryText(sActionEntry& entry);

        Glacier::ZAction* m_pSelectedAction;
        bool m_bSelectionCancelled;

    private:
        bool HasContainerAction(Glacier::ZItemContainer* container, Glacier::EActionType type);
        bool IsContainerActionAvailable(Glacier::EActionType type);
        void SetCurrentContainerAction(Glacier::EActionType type, EHM3Action action);
    };
    RE_VERIFY_SIZE(ZActionMenu, 0x810);
    RE_VERIFY_OFFSET(ZActionMenu, m_pSelectedAction, 0x808);
    RE_VERIFY_OFFSET(ZActionMenu, m_bSelectionCancelled, 0x80C);
}
