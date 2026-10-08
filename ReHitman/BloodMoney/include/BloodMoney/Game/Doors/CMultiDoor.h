#pragma once

#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <Glacier/CBaseEvent.h>

namespace Hitman
{
    class CMultiDoor : public Glacier::CBaseEvent<Glacier::ZGROUP>, public CDoorBase
    {
    public:
        DECLARE_ROUT_CLASS(CMultiDoor, ZGROUP, MultiDoor, 1184, 0);

        CMultiDoor();
        ~CMultiDoor() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void FrameUpdate() override;
        void End() override;
        int32_t Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void ExpandBounds(Glacier::ZMat3x3& mat, Glacier::ZVector3& center, Glacier::ZVector3& size, Glacier::ZBaseGeom* geom) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;

        Glacier::ZGEOM& GetBaseGeom() override;
        Glacier::ZEventBase* GetBaseEvent() override;
        void FindRootNormal() override;
        void CreateAnimations(EDoorType type) override;
    };

    RE_VERIFY_SIZE(CMultiDoor, 0x15C);
}
