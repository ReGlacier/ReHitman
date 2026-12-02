#include <Glacier/EventBase/CCheckInside.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZCubeGrid.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    namespace
    {
        ZMSGID ActivateMessage = 0; // PC 0x9A1834, assigned by Init.
        ZMSGID DeactivateMessage = 0; // PC 0x9A1830.
    }

    // PC 0x542F10: configuration is supplied by RTP, not zeroed here.
    CCheckInside::CCheckInside()
        : m_bInside(false), m_bFirstCheck(true)
    {
        m_msgGetFollowGeom = g_pEngineData->RegisterZMsg(
            "MainCameraControl_GetFollowGeom", 0, __FILE__, __LINE__);
    }

    CCheckInside::~CCheckInside() = default;

    const RTP::ZPropertyInfo& CCheckInside::GetProperties() const { return Info; }

    // PC 0x542EA0 discards the base result and always returns true.
    bool CCheckInside::PostLoad(ISerializerStream& stream)
    {
        ZEventBase::PostLoad(stream);
        int camera = 0;
        g_pEngineData->GetSceneCom()->GetVal("MainCamera", &camera);
        m_rMainCamera = static_cast<ZREF>(camera);
        if (!m_rMainCamera && g_pSysInterface->WindowFirst)
            m_rMainCamera = g_pSysInterface->WindowFirst->GetCamera(0);
        return true;
    }

    // PC 0x542FA0.
    void CCheckInside::Init()
    {
        if (!m_rObject)
            m_rObject = g_pGameData->GetPlayer(0)->GetRef();
        if (!m_rReceiver && m_bReceiverIsList)
            m_rReceiver = ZLIST::m_TrackLinkObjectsInstance->GetRef();
        if (m_bHideOwner)
            GetGeom()->Hide(true);

        const bool objectExists = ZGEOM::RefToPtr(m_rObject) != nullptr;
        if ((!objectExists && !m_bUseCameraTarget)
            || (m_bUseCameraTarget && !ZGEOM::RefToPtr(m_rMainCamera)))
        {
            Remove();
            return;
        }
        GetGeom()->DispBound(true);
        ActivateMessage = g_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        DeactivateMessage = g_pEngineData->RegisterZMsg("DeActivate", 0, __FILE__, __LINE__);
    }

    // PC 0x542DF0: the camera query owns writing its reference payload.
    ZGEOM* CCheckInside::GetCheckObject()
    {
        if (!m_bUseCameraTarget)
            return ZGEOM::RefToPtr(m_rObject);
        if (m_rMainCamera)
        {
            if (auto* camera = ZGEOM::RefToPtr(m_rMainCamera))
            {
                ZREF reference;
                camera->SendCommand(m_msgGetFollowGeom, &reference, nullptr);
                if (reference)
                {
                    if (auto* object = ZGEOM::RefToPtr(reference))
                        return object;
                }
            }
        }
        return g_pGameData->GetPlayer(0);
    }

    // PC 0x5430A0 is shared with ZActorHeroCheckInside's identical owner test.
    bool CCheckInside::IsInside(ZGEOM* object)
    {
        ZVector3 point;
        object->GetCen(point);
        object->GetRootPoint(point);
        GetGeom()->GetLocalPoint(point);
        if (GetGeom()->IsDerivedFrom<ZCubeGrid>())
            return static_cast<ZCubeGrid*>(GetGeom())->IsLocalPointInside(point.Get());
        return GetGeom()->CheckPointInside(point, -10.0f);
    }

    // PC 0x543140.
    void CCheckInside::CheckObjectInside(ZGEOM* object)
    {
        if (IsInside(object))
        {
            if (m_bFirstCheck || !m_bInside)
            {
                m_bInside = true;
                SendInsideMessage(m_msgEnter);
            }
        }
        else if (m_bInside || (m_bFirstCheck && m_bNotifyInitialOutside))
        {
            m_bInside = false;
            SendInsideMessage(m_msgLeave);
        }
    }

    // PC 0x5431B0: list mode uses the generic local-point test, not the grid
    // shortcut, and never emits a forced initial-outside notification.
    void CCheckInside::CheckListInside(ZLIST* list)
    {
        bool inside = false;
        if (auto* objects = list->m_pZList)
        {
            RefRun run;
            objects->RunInitNxtRef(&run);
            for (auto reference = list->m_pZList->RunNxtRef(&run); run;
                 reference = list->m_pZList->RunNxtRef(&run))
            {
                auto* object = ZGEOM::RefToPtr(reference);
                ZVector3 point;
                object->GetCen(point);
                object->GetRootPoint(point);
                GetGeom()->GetLocalPoint(point);
                if (GetGeom()->CheckPointInside(point, -10.0f))
                {
                    inside = true;
                    break;
                }
            }
        }
        if (inside)
        {
            if (m_bFirstCheck || !m_bInside)
            {
                m_bInside = true;
                SendInsideMessage(m_msgEnter);
            }
        }
        else if (m_bInside)
        {
            m_bInside = false;
            SendInsideMessage(m_msgLeave);
        }
    }

    // PC 0x543440.
    void CCheckInside::TimeUpdate()
    {
        if (auto* object = GetCheckObject())
        {
            if (object->IsDerivedFrom<ZLIST>())
                CheckListInside(static_cast<ZLIST*>(object));
            else
                CheckObjectInside(object);
            m_bFirstCheck = false;
        }
    }

    // PC 0x542E60: no base Command or eager containment check.
    int CCheckInside::Command(ZMSGID command, ZDATA)
    {
        if (command == ActivateMessage)
        {
            ActivateTimeUpdate(0.0f);
            m_bFirstCheck = true;
        }
        else if (command == DeactivateMessage)
        {
            DeactivateTimeUpdate();
        }
        return 0;
    }

    // PC 0x5432C0; payload is a pointer to the owner's reference, not the ref value.
    void CCheckInside::SendInsideMessage(ZMSGID message)
    {
        auto* receiver = ZGEOM::RefToPtr(m_rReceiver);
        if (!receiver)
            return;
        ZREF owner = GetGeom()->GetRef();
        if (m_bReceiverIsList && receiver->IsDerivedFrom<ZLIST>())
        {
            auto* list = static_cast<ZLIST*>(receiver);
            if (auto* objects = list->m_pZList)
            {
                RefRun run;
                objects->RunInitNxtRef(&run);
                for (auto reference = list->m_pZList->RunNxtRef(&run); run;
                     reference = list->m_pZList->RunNxtRef(&run))
                {
                    GetGeom()->SendCommand(reference, message, &owner);
                }
            }
        }
        else
        {
            GetGeom()->SendCommand(m_rReceiver, message, &owner);
        }
        if (m_bOnce && !m_bFirstCheck)
            DeactivateTimeUpdate();
    }

    namespace CheckInsideProperties
    {
        using namespace RTP;
        static ZDataProperty<bool> FirstCheck{{nullptr, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(CCheckInside, m_bFirstCheck)};
        static ZDataProperty<bool> Inside{{FirstCheck, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(CCheckInside, m_bInside)};
        static ZDataProperty<bool> InitialOutside{{Inside, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(CCheckInside, m_bNotifyInitialOutside)};
        static ZDataProperty<bool> Once{{InitialOutside, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(CCheckInside, m_bOnce)};
        static ZDataProperty<bool> ReceiverIsList{{Once, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(CCheckInside, m_bReceiverIsList)};
        static ZDataProperty<bool> UseCameraTarget{{ReceiverIsList, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(CCheckInside, m_bUseCameraTarget)};
        static ZDataProperty<bool> HideOwner{{UseCameraTarget, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(CCheckInside, m_bHideOwner)};
        static ZDataProperty<ZMsg> Leave{{HideOwner, nullptr, 1}, &VirtualTables::Data_ZMsg,
            reinterpret_cast<ZMsg*>(CLASS_PROPERTY(CCheckInside, m_msgLeave))};
        static ZDataProperty<ZMsg> Enter{{Leave, nullptr, 1}, &VirtualTables::Data_ZMsg,
            reinterpret_cast<ZMsg*>(CLASS_PROPERTY(CCheckInside, m_msgEnter))};
        static ZDataProperty<ZGEOMREF> Receiver{{Enter, nullptr, 5}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CCheckInside, m_rReceiver))};
        static ZDataProperty<ZGEOMREF> Object{{Receiver, nullptr, 5}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CCheckInside, m_rObject))};
    }

    DEFINE_ROUT_CLASS_NAMED(CCheckInside, ZGEOM, CheckInside, 8, 0,
        0x80736C, CheckInsideProperties::Object, ZEventBase, nullptr);
}
