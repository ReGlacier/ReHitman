#pragma once

#include <BloodMoney/Game/CMapIconDraw.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/ZMessageResolver.h>

namespace Hitman
{
    class CMapObject : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        enum EIconType : uint32_t
        {
            SewerHole = 0,
            Ladder = 1,
            InterestPoint = 2,
            PowerSwitch = 3,
            Elevator = 4,
            Vehicle = 5,
            StairsDown = 6,
            StairsUp = 7,
            ExitPoint = 8,
            Pickup = 9,
            Hitman = 10,
            Enemy = 11,
            Neutral = 12,
            Target = 13,
            None = 14,
            Animal = 15,
            EnemyDead = 16,
            NeutralDead = 17,
            TargetDead = 18,
            AnimalDead = 19,
            Police = 20,
            PoliceDead = 21,
            Helicopter = 22,
            VIP = 23,
            VIPDead = 24,
            Stairs = 25,
            ICA = 26,
            Guardquarters = 27,
            OptionalTarget = 28,
            DeadOptionalTarget = 29,
        };

        DECLARE_ROUT_CLASS(CMapObject, ZGEOM, MapObject, 0, 0);

        STATIC_CLASS_VAR(CMapObject, Glacier::ZMessageResolver, s_msgShowIcon);
        STATIC_CLASS_VAR(CMapObject, Glacier::ZMessageResolver, s_msgDeactivateIcon);

        CMapObject() = default;
        ~CMapObject() override = default;

        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void Show(bool visible);
        void GetIcon(EIconType& icon);
        void SetIcon(const EIconType& icon);
        void GetVisible(bool& visible);
        void SetVisible(const bool& visible);

        SIconInstance m_IconInstance;
    };

    RE_VERIFY_SIZE(CMapObject, 0x3C);
    RE_VERIFY_OFFSET(CMapObject, m_IconInstance, 0x30);
}
