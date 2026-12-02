#pragma once
#include <Glacier/GameBase/Action/ZActionPickupItem.h>
#include <Glacier/GameBase/Action/ZActionGetItem.h>
#include <Glacier/GameBase/Action/ZActionDropItem.h>
#include <Glacier/GameBase/Action/ZActionSwapItems.h>

namespace Hitman
{
    class ZHitmanActionPickupItem : public Glacier::ZActionPickupItem
    {
    public:
        using Glacier::ZActionPickupItem::ZActionPickupItem;
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
    };
    RE_VERIFY_SIZE(ZHitmanActionPickupItem, 0x18);
    class ZHitmanActionGetItem : public Glacier::ZActionGetItem
    {
    public:
        using Glacier::ZActionGetItem::ZActionGetItem;
        bool Execute() override;
        bool CallBack() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
    };
    RE_VERIFY_SIZE(ZHitmanActionGetItem, 0x24);
    class ZHitmanActionDropItem : public Glacier::ZActionDropItem
    {
    public:
        using Glacier::ZActionDropItem::ZActionDropItem;
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
    };
    RE_VERIFY_SIZE(ZHitmanActionDropItem, 0x14);
    class ZHitmanActionSwapItems : public Glacier::ZActionSwapItems
    {
    public:
        using Glacier::ZActionSwapItems::ZActionSwapItems;
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
    };
    RE_VERIFY_SIZE(ZHitmanActionSwapItems, 0x18);
}
