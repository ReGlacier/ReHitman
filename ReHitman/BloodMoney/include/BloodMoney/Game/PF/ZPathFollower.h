#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    enum class EScriptPathType : int
    {
        LOOPING = 0,
        PINGPONG = 1,
        RANDOM = 2,
        ONEWAY = 3,
    };

    class ZPathFollower : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        static constexpr const char* Name = "PathFollower";
        using ePathType = EScriptPathType;
        DECLARE_ROUT_CLASS(ZPathFollower);

        ZPathFollower();
        ~ZPathFollower() override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void CopyData(const Glacier::ZEventBase* source) override;

        int GetClosestWaypoint();
        int GetRndUsePoint();
        Glacier::ZREF GetNextWaypoint();
        void SetExternalWaypointList(Glacier::ZREF reference);
        void SetWaypointIndex(int index);
        void SetWaypointList(int listIndex);

        Glacier::REFTAB m_WaypointLists;
        Glacier::ZGEOM* m_pCurrentWaypointList;
        int m_iWaypointListCount;
        int m_iWaypointCount;
        ePathType m_ePathType;
        bool m_bUseWalk;
        bool m_bUseClosestOnStart;
        bool m_bPlayAnimsWhileWalking;
        RE_ADD_PADDING(1);
        int m_iWaypointDirection;
        int m_iWaypointIndex;
        bool m_bValid;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZPathFollower, 0x6C);
    RE_VERIFY_OFFSET(ZPathFollower, m_WaypointLists, 0x30);
    RE_VERIFY_OFFSET(ZPathFollower, m_pCurrentWaypointList, 0x4C);
    RE_VERIFY_OFFSET(ZPathFollower, m_iWaypointListCount, 0x50);
    RE_VERIFY_OFFSET(ZPathFollower, m_iWaypointCount, 0x54);
    RE_VERIFY_OFFSET(ZPathFollower, m_ePathType, 0x58);
    RE_VERIFY_OFFSET(ZPathFollower, m_bUseWalk, 0x5C);
    RE_VERIFY_OFFSET(ZPathFollower, m_bUseClosestOnStart, 0x5D);
    RE_VERIFY_OFFSET(ZPathFollower, m_bPlayAnimsWhileWalking, 0x5E);
    RE_VERIFY_OFFSET(ZPathFollower, m_iWaypointDirection, 0x60);
    RE_VERIFY_OFFSET(ZPathFollower, m_iWaypointIndex, 0x64);
    RE_VERIFY_OFFSET(ZPathFollower, m_bValid, 0x68);
}
