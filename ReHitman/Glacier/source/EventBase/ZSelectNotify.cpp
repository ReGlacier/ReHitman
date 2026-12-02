#include <Glacier/EventBase/ZSelectNotify.h>

#include <Glacier/Camera/ZBaseCamera.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    namespace SelectNotifyProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> LastSelected{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZSelectNotify, m_rLastSelected))};

        static RTP::ZDataProperty<int> SelectedIndex{
            .m_Node = {.m_Next = LastSelected, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZSelectNotify, m_iSelectedIndex)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZSelectNotify, ZLIST, SelectNotify, 48, 10,
        0x815258, SelectNotifyProperties::SelectedIndex, ZEventBase, nullptr);

    ZSelectNotify::ZSelectNotify()
        : m_rCameraControlList(0)
        , m_rCameraControl(0)
        , m_msgCamFollowGeom(0)
        , m_iSelectedIndex(0)
        , m_msgChoiceMade(0)
        , m_rLastSelected{}
    {
    }

    ZSelectNotify::~ZSelectNotify() = default;

    const RTP::ZPropertyInfo& ZSelectNotify::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZSelectNotify::GetEventPriority()
    {
        return PRIORITY_High;
    }

    void ZSelectNotify::Init()
    {
        int value = 0;
        g_pEngineData->GetSceneCom()->GetVal("CameraControlList", &value);
        m_rCameraControlList = static_cast<ZREF>(value);

        value = 0;
        g_pEngineData->GetSceneCom()->GetVal("CameraControl", &value);
        m_rCameraControl = static_cast<ZREF>(value);

        m_msgCamFollowGeom = g_pEngineData->RegisterZMsg("CamFollowGeom", 0, __FILE__, __LINE__);
        m_iSelectedIndex = 100000;
        m_msgChoiceMade = g_pEngineData->RegisterZMsg("MSG_CHOICEMADE", 0, __FILE__, __LINE__);
        m_rLastSelected.m_Value = 0;
    }

    void ZSelectNotify::FrameUpdate()
    {
        if (!m_rLastSelected.m_Value)
        {
            int index = 0;
            ZASSERT(m_pBaseGeom);
            auto* pList = static_cast<ZLIST*>(m_pBaseGeom);
            if (pList->m_pZList)
            {
                RefRun run;
                pList->m_pZList->RunInitNxtRef(&run);
                for (ZREF ref = pList->m_pZList->RunNxtRef(&run); run; ref = pList->m_pZList->RunNxtRef(&run))
                {
                    ZGEOM* pGeom = ZGEOM::RefToPtr(ref);
                    if (pGeom)
                    {
                        if (pGeom->IsDerivedFrom<ZPlayer>())
                        {
                            m_rLastSelected.m_Value = ref;
                            m_iSelectedIndex = index;
                            break;
                        }
                        ++index;
                    }
                }
            }
        }

        ZASSERT(m_pBaseGeom);
        auto* pList = static_cast<ZLIST*>(m_pBaseGeom);
        const ZREF selectedRef = pList->m_pZList->GetRefNr(m_iSelectedIndex);
        if (selectedRef != m_rLastSelected.m_Value)
        {
            if (m_rCameraControlList)
            {
                ZGEOM* pCameraListGeom = ZGEOM::RefToPtr(m_rCameraControlList);
                if (pCameraListGeom)
                {
                    auto* pCameraList = static_cast<ZLIST*>(pCameraListGeom);
                    if (pCameraList->m_pZList)
                    {
                        RefRun run;
                        pCameraList->m_pZList->RunInitNxtRef(&run);
                        for (ZREF ref = pCameraList->m_pZList->RunNxtRef(&run); run; ref = pCameraList->m_pZList->RunNxtRef(&run))
                        {
                            ZGEOM* pGeom = ZGEOM::RefToPtr(ref);
                            pGeom->CallEvents(32, reinterpret_cast<void*>(selectedRef), m_msgCamFollowGeom, nullptr);
                        }
                    }
                }
            }
            else
            {
                auto* pCameraControl = static_cast<ZBaseCamera*>(ZEventBase::RefToPtr(m_rCameraControl));
                if (pCameraControl)
                {
                    pCameraControl->SetFollowGeom(selectedRef);
                    m_rLastSelected.m_Value = selectedRef;
                }
            }
        }
    }

    int ZSelectNotify::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgChoiceMade)
        {
            m_iSelectedIndex = static_cast<int>(reinterpret_cast<uintptr_t>(data));
        }

        return 0;
    }
}
