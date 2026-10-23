#include <BloodMoney/Game/OnLevel/ZM13PosController.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    // PC factory 0x5D7100 initializes all ten actor pointers and the count.
    ZM13PosController::ZM13PosController()
        : m_aActors{}, m_iNrOfActors(0)
    {
    }

    ZM13PosController::~ZM13PosController() = default;

    const Glacier::RTP::ZPropertyInfo& ZM13PosController::GetProperties() const
    {
        return Info;
    }

    // PC 0x5D6E60.
    void ZM13PosController::AddActor(Glacier::ZGEOM* actor)
    {
        for (int i = 0; i < m_iNrOfActors; ++i)
        {
            if (m_aActors[i] == actor)
                return;
        }
        if (m_iNrOfActors < 10)
            m_aActors[m_iNrOfActors++] = actor;
    }

    // PC 0x5D6EA0: unordered removal moves the last actor into the vacant slot.
    void ZM13PosController::RemoveActor(Glacier::ZGEOM* actor)
    {
        for (int i = 0; i < m_iNrOfActors; ++i)
        {
            if (m_aActors[i] != actor)
                continue;
            m_aActors[i] = nullptr;
            --m_iNrOfActors;
            if (m_iNrOfActors > 0 && i != m_iNrOfActors)
            {
                m_aActors[i] = m_aActors[m_iNrOfActors];
                m_aActors[m_iNrOfActors] = nullptr;
            }
            return;
        }
    }

    // PC 0x5D6F10. The endpoint is absolute X/Z, not a normalized direction.
    void ZM13PosController::AdjustPosToPathfinder(Glacier::ZVector3& position)
    {
        Glacier::ZVector3 origin;
        m_pBaseGeom->GetRootPoint(origin);
        const float maximumDistance = Glacier::vdist(position, origin);
        auto* pathfinder = Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        Glacier::PF4::ZLocation source;
        pathfinder->MapLocation(origin, source);
        const float endpoint[2] = {position.x, position.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        const float distance = pathfinder->FindWallIntersection(source, endpoint,
            maximumDistance, wall, selectedPoint, hitWall, nullptr, false, false);
        if (distance > 100.0f && hitWall)
        {
            auto offset = position - origin;
            Glacier::vsetlen(offset.Get(), distance * 0.9f);
            position = origin + offset;
        }
    }

    // PC 0x5D7020: unregistered actors still get the adjusted owner position.
    void ZM13PosController::GetPosition(Glacier::ZGEOM* actor, Glacier::ZVector3& position)
    {
        position.Reset();
        for (int i = 0; i < m_iNrOfActors; ++i)
        {
            if (m_aActors[i] != actor)
                continue;
            position = Glacier::ZVector3(0.0f, 0.0f, -300.0f);
            const Glacier::ZVector3 rotation(0.0f,
                static_cast<float>(static_cast<double>(i) / m_iNrOfActors * 6.2831855f), 0.0f);
            Glacier::vrot(position.Get(), rotation.Get());
            break;
        }
        Glacier::ZVector3 origin;
        m_pBaseGeom->GetRootPoint(origin);
        position += origin;
        AdjustPosToPathfinder(position);
    }

    namespace M13PosControllerProperties
    {
        static Glacier::RTP::ZDataProperty<int> ActorCount{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZM13PosController, m_iNrOfActors)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOM*[10]> Actors{
            .m_Node = {.m_Next = ActorCount, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOM_ptr_10,
            .m_Offset = CLASS_PROPERTY(ZM13PosController, m_aActors)};
    }

    // PC registrar 0x744C80, class info 0x9B00F0: size 0x5C, priority/cases 0.
    DEFINE_ROUT_CLASS_NAMED(ZM13PosController, ZGEOM, M13PosController, 0, 0,
        0x813450, M13PosControllerProperties::Actors, Glacier::ZEventBase, nullptr);
}
