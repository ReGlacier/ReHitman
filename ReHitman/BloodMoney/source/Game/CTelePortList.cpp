#include <BloodMoney/Game/CTelePortList.h>

#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GameBase/ZPlayer.h>


namespace Hitman 
{
    namespace cTeleportProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Object{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CTelePortList, m_rObject))};
        static Glacier::RTP::ZDataProperty<uint32_t> Key{
            .m_Node = {.m_Next = Object, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(CTelePortList, m_iKey)};
        static Glacier::RTP::ZDataProperty<int32_t> CurrentPosition{
            .m_Node = {.m_Next = Key, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(CTelePortList, m_iCurPos)};
    }

    const Glacier::RTP::ZPropertyInfo& CTelePortList::GetProperties() const
    {
        return Info;
    }

    void CTelePortList::Init()
    {
        m_iCurPos = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal(
            "rTeleportList", static_cast<int32_t>(GetRef()));
    }

    void CTelePortList::CopyData(const Glacier::ZEventBase* source)
    {
        const auto* teleport = static_cast<const CTelePortList*>(source);
        m_iKey = teleport->m_iKey;
        m_rObject = teleport->m_rObject;
    }

    DEFINE_ROUT_CLASS_NAMED(CTelePortList, ZLIST, TeleportList, 0x10, 0,
        0x80A724, cTeleportProperties::CurrentPosition, Glacier::ZEventBase, nullptr);

    void CTelePortList::TeleportToPointAtIndex(int index) 
    {
        auto* points = static_cast<Glacier::ZLIST*>(GetGeom())->m_pZList;
        const int count = points->Count();
        if (!count)
            return;

        m_iCurPos = (index % count + m_iCurPos + count) % count;
        auto* point = Glacier::ZGEOM::RefToPtr(points->GetRefNr(m_iCurPos));
        auto* object = Glacier::ZGEOM::RefToPtr(m_rObject);
        if (!point || !object)
            return;

        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        point->GetRootTM(matrix, position);
        if (auto* player = Glacier::geom_cast<Glacier::ZPlayer>(object))
            player->MoveToMatPos(matrix, position);
        else if (auto* actor = Glacier::geom_cast<Glacier::ZActor>(object))
            actor->SetActorRootTM(matrix, position);
        else
            object->SetRootTM(matrix, position);
    }
}