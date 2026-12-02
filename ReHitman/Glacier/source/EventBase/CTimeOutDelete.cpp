#include <Glacier/EventBase/CTimeOutDelete.h>

#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZAllocMany.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    namespace TimeOutDeleteProperties
    {
        static ZEnumEntry OperationEntries[] = {
            {nullptr, CTimeOutDelete::TO_DEACTIVATE, "TO_DEACTIVATE"},
            {&OperationEntries[0], CTimeOutDelete::TO_DELETE, "TO_DELETE"}};
        static ZEnumInfo OperationInfo{&OperationEntries[1], "EOperation", sizeof(CTimeOutDelete::EOperation)};

        // PC 0x8118EC: saved-game-only node backed by the timeout end time (+0x3C).
        static RTP::ZDataProperty<int> TimeOutEnd{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int*>(CLASS_PROPERTY(CTimeOutDelete, m_fTimeOutEnd))};

        static RTP::ZEnumProperty Operation{
            .m_Node = {.m_Next = TimeOutEnd, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(CTimeOutDelete, m_eOperation),
            .m_Info = &OperationInfo};

        static RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = Operation, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(CTimeOutDelete, m_bActive)};

        static RTP::ZDataProperty<ZMsg> TimeOutMessage{
            .m_Node = {.m_Next = Active, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(CTimeOutDelete, m_msgTimeOut))};

        static RTP::ZDataProperty<float> TimeOut{
            .m_Node = {.m_Next = TimeOutMessage, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CTimeOutDelete, m_fTimeOut)};
    }

    DEFINE_ROUT_CLASS_NAMED(CTimeOutDelete, ZGEOM, TimeOutDelete, 32, 100,
        0x811978, TimeOutDeleteProperties::TimeOut, ZEventBase, nullptr);

    // PC 0x4FFEE0: the allocator zeroes the block; only the timeout end time is explicitly cleared.
    CTimeOutDelete::CTimeOutDelete()
        : m_fTimeOut(0.0f)
        , m_msgTimeOut{}
        , m_bActive(false)
        , m_eOperation(TO_DEACTIVATE)
        , m_fTimeOutEnd{}
    {
    }

    // vtbl slot 12  PC 0x4FFE70
    const RTP::ZPropertyInfo& CTimeOutDelete::GetProperties() const
    {
        return Info;
    }

    // vtbl slot 4  PC 0x4FFE40
    bool CTimeOutDelete::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZSerializable::PostLoad(stream);
        if (stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
            Reset();
        return result;
    }

    // vtbl slot 13  PC 0x542740
    ZEventBase::EEventPriority CTimeOutDelete::GetEventPriority()
    {
        return PRIORITY_VeryHigh;
    }

    // vtbl slot 14  PC 0x4FFE80
    void CTimeOutDelete::Init()
    {
        if (!m_bActive)
            return;

        ZASSERT(m_pBaseGeom);
        if ((m_pBaseGeom->BaseGeom()->m_lControl & ZCINACTIVE) == 0)
        {
            m_fTimeOutEnd.secs = g_pSysInterface->FrameTime.secs -
                static_cast<int>(m_fTimeOut * -TIMETYPE::kTicksPerSecond);
            ActivateFrameUpdate(false);
        }
    }

    // vtbl slot 27  PC 0x4FFD60
    void CTimeOutDelete::FrameUpdate()
    {
        if (m_fTimeOutEnd.secs > g_pSysInterface->FrameTime.secs)
            return;

        if (m_eOperation == TO_DELETE)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->Delete();
            return;
        }

        DeactivateFrameUpdate();

        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->MakeInactive();

        ZASSERT(m_pBaseGeom);
        if ((ZAllocMany::m_Mask & m_pBaseGeom->GetObjectId()) == ZAllocMany::m_Id)
        {
            ZASSERT(m_pBaseGeom);
            auto* pAllocMany = static_cast<ZAllocMany*>(m_pBaseGeom);
            ZASSERT(pAllocMany->m_bClone);
            pAllocMany->m_pOriginal->FreeObject(pAllocMany, false);
        }
    }

    // vtbl slot 28  PC 0x4FFDF0
    int CTimeOutDelete::Command(ZMSGID command, ZDATA)
    {
        if (command == m_msgTimeOut.m_Value)
        {
            m_fTimeOutEnd.secs = g_pSysInterface->FrameTime.secs -
                static_cast<int>(m_fTimeOut * -TIMETYPE::kTicksPerSecond);
            ActivateFrameUpdate(false);
        }
        return 0;
    }
}
