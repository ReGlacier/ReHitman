#include <Glacier/EventBase/CCutSequenceMove.h>
#include <Glacier/EventBase/CCutSequenceList.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace CutSequenceMoveProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> Sequence{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF,
            CLASS_PROPERTY(CCutSequenceMove, m_CutSequence)};
    }
    DEFINE_ROUT_CLASS_NAMED(CCutSequenceMove, ZGEOM, CutSequenceMove, 32, 1,
        0x814988, CutSequenceMoveProperties::Sequence, ZEventBase, nullptr);

    CCutSequenceMove::CCutSequenceMove() : m_Player(0) {}
    const RTP::ZPropertyInfo& CCutSequenceMove::GetProperties() const { return Info; }
    ZEventBase::EEventPriority CCutSequenceMove::GetEventPriority() { return PRIORITY_AboveNormal; }

    void CCutSequenceMove::PostInit()
    {
        auto* engine = g_pSysInterface->m_pEngineData;
        m_msgStartScene = engine->RegisterZMsg("CutSequence_StartScene", 0, __FILE__, __LINE__);
        m_msgEnd = engine->RegisterZMsg("CutSequence_End", 0, __FILE__, __LINE__);
        auto* sequence = ZGEOM::RefToPtr(m_CutSequence.GetRef());
        ZASSERT(sequence && sequence->IsDerivedFrom<ZGEOM>());
        auto* object = sequence->BaseGeom();
        while (object)
        {
            auto* geom = object->GetGeom();
            if (geom->FindEvent("CutSequencePlayer"))
                m_Player = object->GetRef();
            else if (auto* list = static_cast<CCutSequenceList*>(geom->FindEvent("CutSequenceList")))
                list->m_MoveMode = true;
            sequence->RecurGetNext(&object);
        }
        if (!m_Player)
            Remove();
    }

    int CCutSequenceMove::Command(ZMSGID command, ZDATA data)
    {
        if (command != m_msgStartScene)
            return 0;
        auto* destination = ZGeomBuffer::Instance().GeomRefToBasePtr(m_CutSequence.GetRef());
        if (destination)
        {
            ZMat3x3 matrix;
            ZVector3 position;
            GetGeom()->GetRootTM(matrix, position);
            destination->SetRootTM(matrix, position);
            GetGeom()->SendCommand(m_Player, m_msgStartScene, data);
        }
        return 0;
    }
}
