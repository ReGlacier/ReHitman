#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZLIST;

    class CCheckInside : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CCheckInside);

        CCheckInside();
        ~CCheckInside() override;
        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void TimeUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        virtual void SendInsideMessage(ZMSGID message); // PC slot 36

        ZGEOM* GetCheckObject();
        bool IsInside(ZGEOM* object);
        void CheckObjectInside(ZGEOM* object);
        void CheckListInside(ZLIST* list);

        ZREF m_rObject;
        ZREF m_rReceiver;
        ZMSGID m_msgEnter;
        ZMSGID m_msgLeave;
        bool m_bHideOwner;
        bool m_bUseCameraTarget;
        bool m_bReceiverIsList;
        bool m_bOnce;
        bool m_bNotifyInitialOutside;
        RE_ADD_PADDING(3);
        ZREF m_rMainCamera;
        ZMSGID m_msgGetFollowGeom;
        bool m_bInside;
        bool m_bFirstCheck;
    };
    RE_VERIFY_SIZE(CCheckInside, 0x4C);
    RE_VERIFY_OFFSET(CCheckInside, m_rObject, 0x30);
    RE_VERIFY_OFFSET(CCheckInside, m_rReceiver, 0x34);
    RE_VERIFY_OFFSET(CCheckInside, m_msgEnter, 0x38);
    RE_VERIFY_OFFSET(CCheckInside, m_msgLeave, 0x3A);
    RE_VERIFY_OFFSET(CCheckInside, m_bHideOwner, 0x3C);
    RE_VERIFY_OFFSET(CCheckInside, m_bUseCameraTarget, 0x3D);
    RE_VERIFY_OFFSET(CCheckInside, m_bReceiverIsList, 0x3E);
    RE_VERIFY_OFFSET(CCheckInside, m_bOnce, 0x3F);
    RE_VERIFY_OFFSET(CCheckInside, m_bNotifyInitialOutside, 0x40);
    RE_VERIFY_OFFSET(CCheckInside, m_rMainCamera, 0x44);
    RE_VERIFY_OFFSET(CCheckInside, m_msgGetFollowGeom, 0x48);
    RE_VERIFY_OFFSET(CCheckInside, m_bInside, 0x4A);
    RE_VERIFY_OFFSET(CCheckInside, m_bFirstCheck, 0x4B);
}
