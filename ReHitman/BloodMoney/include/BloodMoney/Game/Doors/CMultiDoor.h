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

        // Bind RTP PMFs to the complete event, not its secondary CDoorBase.
        void GetInitialState(EInitialDoorState& value) { CDoorBase::GetInitialState(value); }
        void SetInitialState(const EInitialDoorState& value) { CDoorBase::SetInitialState(value); }
        void GetAutoClose(bool& value) { CDoorBase::GetAutoClose(value); }
        void SetAutoClose(const bool& value) { CDoorBase::SetAutoClose(value); }
        void GetHideAction(bool& value) { CDoorBase::GetHideAction(value); }
        void SetHideAction(const bool& value) { CDoorBase::SetHideAction(value); }
        void GetIgnoreBlockObj(bool& value) { CDoorBase::GetIgnoreBlockObj(value); }
        void SetIgnoreBlockObj(const bool& value) { CDoorBase::SetIgnoreBlockObj(value); }
        void GetSyncSound(bool& value) { CDoorBase::GetSyncSound(value); }
        void SetSyncSound(const bool& value) { CDoorBase::SetSyncSound(value); }
        void GetKeyHole(bool& value) { CDoorBase::GetKeyHole(value); }
        void SetKeyHole(const bool& value) { CDoorBase::SetKeyHole(value); }
    };

    RE_VERIFY_SIZE(CMultiDoor, 0x15C);
}
