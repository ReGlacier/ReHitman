#include <Glacier/ZMoveTo.h>

#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    namespace MoveToProperties
    {
        // PC 0x8082E0: anonymous level/saved-game target reference.
        static RTP::ZDataProperty<ZGEOMREF> Target{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZMoveTo, m_rTarget))};
    }

    // PC 0x73FC70: ZGEOM_MoveTo, size 0x34, rout MoveTo, geom ZGEOM, priority 0, cases 0.
    DEFINE_ROUT_CLASS_NAMED(ZMoveTo, ZGEOM, MoveTo, 0, 0, 0x008082F4,
        MoveToProperties::Target, ZEventBase, nullptr);

    ZMoveTo::ZMoveTo()
        : m_rTarget(0)
    {
    }

    // vtbl slot 12  PC 0x5451D0
    const RTP::ZPropertyInfo& ZMoveTo::GetProperties() const
    {
        return Info;
    }

    // vtbl slot 14  PC 0x545140
    void ZMoveTo::Init()
    {
        if (m_rTarget)
        {
            ZGEOM* pTarget = ZGEOM::RefToPtr(m_rTarget);
            if (pTarget && (pTarget->GetObjectId() & ZGROUP::m_Mask) == ZGROUP::m_Id)
            {
                ZASSERT(m_pBaseGeom);
                static_cast<ZGROUP*>(pTarget)->AttachGeom(m_pBaseGeom->BaseGeom(), true);

                ZASSERT(m_pBaseGeom);
                if (m_pBaseGeom->IsDerivedFrom<ZSNDOBJ>())
                {
                    ZASSERT(m_pBaseGeom);
                    static_cast<ZSNDOBJ*>(m_pBaseGeom)->SetNewParent(m_rTarget);
                }
            }
        }

        // PC 0x545140 tail-calls vtable slot 32 (Remove): the event is one-shot.
        Remove();
    }
}
