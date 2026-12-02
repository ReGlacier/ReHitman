#include <Glacier/EventBase/ZRelayMessageList.h>

#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    namespace RelayMessageListProperties
    {
        static RTP::ZDataProperty<float> StartTime{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZRelayMessageList, m_fStartTime)};

        static RTP::ZDataProperty<float> Delay{
            .m_Node = {.m_Next = StartTime, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZRelayMessageList, m_fDelay)};

        static RTP::ZDataProperty<REFTAB> Objects{
            .m_Node = {.m_Next = Delay, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZRelayMessageList, m_Objects)};

        static RTP::ZDataProperty<ZMsg> Message{
            .m_Node = {.m_Next = Objects, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZRelayMessageList, m_Message))};

        static RTP::ZDataProperty<ZMsg> MessageID{
            .m_Node = {.m_Next = Message, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZRelayMessageList, m_MessageID))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZRelayMessageList, ZGEOM, RelayMessageList, 32, 0,
        0x811688, RelayMessageListProperties::MessageID, ZEventBase, nullptr);

    ZRelayMessageList::ZRelayMessageList()
        : m_MessageID(0)
        , m_Message(0)
        , m_Objects(8, 0)
        , m_fDelay(0.0f)
        , m_fStartTime(0.0f)
    {
    }

    ZRelayMessageList::~ZRelayMessageList() = default;

    const RTP::ZPropertyInfo& ZRelayMessageList::GetProperties() const
    {
        return Info;
    }

    void ZRelayMessageList::CopyData(const ZEventBase* source)
    {
        const auto* pSource = static_cast<const ZRelayMessageList*>(source);

        m_MessageID = pSource->m_MessageID;
        m_Message = pSource->m_Message;

        RefRun run;
        pSource->m_Objects.RunInitNxtRef(&run);
        for (uint32_t ref = pSource->m_Objects.RunNxtRef(&run); run; ref = pSource->m_Objects.RunNxtRef(&run))
        {
            m_Objects.Add(ref);
        }

        m_fDelay = pSource->m_fDelay;
        m_fStartTime = pSource->m_fStartTime;
    }

    void ZRelayMessageList::FrameUpdate()
    {
        if (g_pSysInterface->FrameTime.secs >= static_cast<int>((m_fStartTime + m_fDelay) * 1024.0))
        {
            RelayMessage(nullptr);
            DeactivateFrameUpdate();
        }
    }

    int ZRelayMessageList::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_MessageID)
        {
            if (m_fDelay != 0.0f)
            {
                m_fStartTime = static_cast<float>(g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
                ActivateFrameUpdate(false);
                return 0;
            }

            RelayMessage(data);
        }

        return 0;
    }

    void ZRelayMessageList::RelayMessage(ZDATA data)
    {
        RefRun run;
        m_Objects.RunInitNxtRef(&run);
        for (uint32_t ref = m_Objects.RunNxtRef(&run); run; ref = m_Objects.RunNxtRef(&run))
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(static_cast<ZREF>(ref), m_Message, data);
        }
    }
}
