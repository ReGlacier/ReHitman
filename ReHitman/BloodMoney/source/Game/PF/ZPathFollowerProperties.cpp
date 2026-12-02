#include <BloodMoney/Game/PF/ZPathFollower.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    // PC 0x654290 leaves the remaining path state for property loading.
    ZPathFollower::ZPathFollower()
        : m_WaypointLists(4, 0), m_pCurrentWaypointList(nullptr), m_bValid(true)
    {
    }

    // PC 0x654330.
    ZPathFollower::~ZPathFollower() = default;

    // PC 0x6542F0.
    const Glacier::RTP::ZPropertyInfo& ZPathFollower::GetProperties() const
    {
        return Info;
    }

    // PC 0x6541A0.
    bool ZPathFollower::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZEventBase::PostLoad(stream);
        m_iWaypointListCount = m_WaypointLists.Count();
        return result;
    }

    // PC 0x6541D0 deliberately omits base/boolean state and clears on self-copy.
    void ZPathFollower::CopyData(const Glacier::ZEventBase* source)
    {
        const auto* follower = static_cast<const ZPathFollower*>(source);
        m_ePathType = follower->m_ePathType;
        m_iWaypointIndex = follower->m_iWaypointIndex;
        m_iWaypointDirection = follower->m_iWaypointDirection;
        m_pCurrentWaypointList = follower->m_pCurrentWaypointList;
        m_iWaypointListCount = follower->m_iWaypointListCount;
        m_iWaypointCount = follower->m_iWaypointCount;
        m_WaypointLists.Clear();
        Glacier::RefRun run;
        follower->m_WaypointLists.RunInitNxtRef(&run);
        for (auto ref = follower->m_WaypointLists.RunNxtRef(&run); run;
             ref = follower->m_WaypointLists.RunNxtRef(&run))
        {
            m_WaypointLists.Add(ref);
        }
    }

    // PC 0x654780.
    void ZPathFollower::Init()
    {
        if (m_WaypointLists.Count())
            SetWaypointList(0);
        else
            m_bValid = false;
    }

    namespace PathFollowerProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;

        // PC 0x8095A0..0x8095D0: reverse-linked entries, four-byte enum.
        static ZEnumEntry PathTypes[] = {
            {nullptr, static_cast<int>(ZPathFollower::ePathType::LOOPING), "LOOPING"},
            {&PathTypes[0], static_cast<int>(ZPathFollower::ePathType::PINGPONG), "PINGPONG"},
            {&PathTypes[1], static_cast<int>(ZPathFollower::ePathType::RANDOM), "RANDOM"},
            {&PathTypes[2], static_cast<int>(ZPathFollower::ePathType::ONEWAY), "ONEWAY"}};
        static ZEnumInfo PathTypeInfo{&PathTypes[3], "ePathType", sizeof(ZPathFollower::ePathType)};

        // PC 0x8095DC..0x809694, tail-first. Native offsets exclude the +4
        // serializable subobject; CLASS_PROPERTY computes the project equivalent.
        static ZDataProperty<bool> Valid{
            {nullptr, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZPathFollower, m_bValid)};
        static ZDataProperty<int> WaypointIndex{
            {Valid, nullptr, 2}, &VirtualTables::Data_int,
            CLASS_PROPERTY(ZPathFollower, m_iWaypointIndex)};
        static ZDataProperty<int> WaypointDirection{
            {WaypointIndex, nullptr, 2}, &VirtualTables::Data_int,
            CLASS_PROPERTY(ZPathFollower, m_iWaypointDirection)};
        static ZDataProperty<bool> PlayAnimsWhileWalking{
            {WaypointDirection, nullptr, 3}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZPathFollower, m_bPlayAnimsWhileWalking)};
        static ZDataProperty<bool> UseClosestOnStart{
            {PlayAnimsWhileWalking, nullptr, 3}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZPathFollower, m_bUseClosestOnStart)};
        static ZDataProperty<bool> UseWalk{
            {UseClosestOnStart, nullptr, 3}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZPathFollower, m_bUseWalk)};
        static ZEnumProperty PathType{
            {UseWalk, nullptr, 3}, &VirtualTables::Enum,
            CLASS_PROPERTY(ZPathFollower, m_ePathType), &PathTypeInfo};
        static ZDataProperty<int> WaypointCount{
            {PathType, nullptr, 2}, &VirtualTables::Data_int,
            CLASS_PROPERTY(ZPathFollower, m_iWaypointCount)};
        // PC 0x809680 -> 0x80652C: geom REF exchange, not a ZLIST type check.
        static ZDataProperty<ZGEOM*> CurrentWaypointList{
            {WaypointCount, nullptr, 2}, &VirtualTables::Data_ZGEOM_ptr,
            CLASS_PROPERTY(ZPathFollower, m_pCurrentWaypointList)};
        static ZDataProperty<REFTAB> WaypointLists{
            {CurrentWaypointList, nullptr, 3}, &VirtualTables::Data_REFTAB,
            CLASS_PROPERTY(ZPathFollower, m_WaypointLists)};
    }

    // PC registrar 0x746FF0 / class-info 0x9B2090: size 0x6C, no cases or priority.
    DEFINE_ROUT_CLASS_NAMED(ZPathFollower, ZGEOM, PathFollower, 0, 0,
        0x008096A8, PathFollowerProperties::WaypointLists, Glacier::ZEventBase, nullptr);
}
