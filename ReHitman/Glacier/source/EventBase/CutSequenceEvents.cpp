#include <Glacier/EventBase/CutSequenceEvents.h>
#include <Glacier/EventBase/CCutSequenceList.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZOSD.h>

namespace Glacier
{
    namespace
    {
        Action::ZHandle g_KeyStart{"KeyStart"};
        constexpr const char* kPushSceneBindings = "PushScene={KeyStart=tap(gc,start);};";

        template <class T, class Member>
        RTP::ZDataProperty<T> Property(RTP::cNode* next, Member* offset,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table)
        {
            return {{next, nullptr, 1}, table, reinterpret_cast<T*>(offset)};
        }

        auto CommandData = Property<int32_t>(nullptr, CLASS_PROPERTY(CCutSequenceCommand, m_iData), &RTP::VirtualTables::Data_int);
        auto CommandVariable = Property<ZRTString>(CommandData, CLASS_PROPERTY(CCutSequenceCommand, m_sSceneVariable), &RTP::VirtualTables::Data_ZRTString);
        auto CommandName = Property<ZRTString>(CommandVariable, CLASS_PROPERTY(CCutSequenceCommand, m_sObject), &RTP::VirtualTables::Data_ZRTString);
        auto CommandObject = Property<ZGEOMREF>(CommandName, CLASS_PROPERTY(CCutSequenceCommand, m_rObject), &RTP::VirtualTables::Data_ZGEOMREF);
        auto CommandMessage = Property<ZMsg>(CommandObject, CLASS_PROPERTY(CCutSequenceCommand, m_Command), &RTP::VirtualTables::Data_ZMsg);
        auto ExternalList = Property<ZGEOMREF>(CommandMessage, CLASS_PROPERTY(CExternCutSequenceCommand, m_rCutSequenceList), &RTP::VirtualTables::Data_ZGEOMREF);
        auto HideName = Property<ZRTString>(nullptr, CLASS_PROPERTY(CCutSequenceShowHide, m_sObject), &RTP::VirtualTables::Data_ZRTString);
        auto HideValue = Property<bool>(HideName, CLASS_PROPERTY(CCutSequenceShowHide, m_bHide), &RTP::VirtualTables::Data_bool);
        auto HideObject = Property<ZGEOMREF>(HideValue, CLASS_PROPERTY(CCutSequenceShowHide, m_rObject), &RTP::VirtualTables::Data_ZGEOMREF);
        auto SubtitleDuration = Property<int32_t>(nullptr, CLASS_PROPERTY(CCutsequenceShowSubtitle, m_iDuration), &RTP::VirtualTables::Data_int);
        auto SubtitleText = Property<ZRTString>(SubtitleDuration, CLASS_PROPERTY(CCutsequenceShowSubtitle, m_sSubtitle), &RTP::VirtualTables::Data_ZRTString);
        auto DeleteValue = Property<bool>(nullptr, CLASS_PROPERTY(ZCutSeqDeleteObj, m_bDeleteObject), &RTP::VirtualTables::Data_bool);
        auto SceneName = Property<ZRTString>(nullptr, CLASS_PROPERTY(ZCutPushSceneOnKeyStart, m_sScene), &RTP::VirtualTables::Data_ZRTString);
    }

    const RTP::ZPropertyInfo& CCutSequenceCommand::GetProperties() const { return Info; }
    const RTP::ZPropertyInfo& CExternCutSequenceCommand::GetProperties() const { return Info; }
    const RTP::ZPropertyInfo& CCutSequenceShowHide::GetProperties() const { return Info; }
    const RTP::ZPropertyInfo& CCutsequenceShowSubtitle::GetProperties() const { return Info; }
    const RTP::ZPropertyInfo& ZCutSeqDeleteObj::GetProperties() const { return Info; }
    const RTP::ZPropertyInfo& ZCutSeqBlood::GetProperties() const { return Info; }
    const RTP::ZPropertyInfo& ZCutPushSceneOnKeyStart::GetProperties() const { return Info; }

    void CCutSequenceCommand::Run(REFTAB* objects, REFTAB* secondaryObjects)
    {
        ZBaseGeom* target = nullptr;
        if (m_rObject.GetRef())
            target = FindObjectByRef(objects, m_rObject.GetRef());
        else if (m_sObject.Compare("") != 0)
            target = FindObjectByName(objects, secondaryObjects, m_sObject.c_str());
        else if (m_sSceneVariable.Compare("") != 0)
        {
            int reference = 0;
            g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal(m_sSceneVariable.c_str(), &reference);
            if (auto* geom = ZGEOM::RefToPtr(reference))
                target = geom->m_baseGeom;
        }
        if (target)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(target->GetGeom(), m_Command.m_Value, reinterpret_cast<void*>(m_iData));
        }
    }

    bool CExternCutSequenceCommand::PostLoad(ISerializerStream& stream)
    {
        return ZEventBase::PostLoad(stream);
    }

    void CExternCutSequenceCommand::Init2()
    {
        auto* geom = ZGEOM::RefToPtr(m_rCutSequenceList.GetRef());
        auto* list = geom ? static_cast<CCutSequenceList*>(geom->FindEvent("CutSequenceList")) : nullptr;
        if (!list)
        {
            Remove();
            return;
        }
        if (m_iTime >= 0)
            list->AddEvent(this);
        int reference = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rCutSequenceObjects", &reference);
        m_pCutSequenceObjects = static_cast<ZLIST*>(ZGEOM::RefToPtr(reference));
    }

    void CCutSequenceShowHide::Run(REFTAB* objects, REFTAB* secondaryObjects)
    {
        ZBaseGeom* target = nullptr;
        if (m_rObject.GetRef())
            target = FindObjectByRef(objects, m_rObject.GetRef());
        else if (m_sObject.c_str())
            target = FindObjectByName(objects, secondaryObjects, m_sObject.c_str());
        if (target)
            target->Hide(m_bHide);
    }

    void CCutsequenceShowSubtitle::Run(REFTAB*, REFTAB*)
    {
        auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD;
        const float duration = static_cast<float>(static_cast<double>(m_iDuration) * static_cast<double>(0.04f));
        if (osd)
        {
            osd->m_bSubtitleAutoClear = m_iDuration > 0;
            osd->SetSubtitle(m_sSubtitle.c_str(), duration);
        }
    }

    bool ZCutSeqDeleteObj::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZEventBase::PostLoad(stream);
        m_msgDeleteObject = g_pSysInterface->m_pEngineData->RegisterZMsg("MSG_DELETEOBJECT", 0, __FILE__, __LINE__);
        return result;
    }

    int ZCutSeqDeleteObj::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgDeleteObject)
            *static_cast<bool*>(data) = m_bDeleteObject;
        return 0;
    }

    bool ZCutPushSceneOnKeyStart::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZEventBase::PostLoad(stream);
        Action::instance->AddBindings(kPushSceneBindings);
        return result;
    }

    void ZCutPushSceneOnKeyStart::FrameUpdate()
    {
        if (g_KeyStart.Digital())
            g_pSysInterface->m_pEngineData->LoadScene(m_sScene.c_str());
    }

    DEFINE_ROUT_CLASS_NAMED(CCutSequenceCommand, ZLIST, CutSequenceCommand, 0, 1,
        0x008148CC, CommandMessage, CCutSequenceEvent, nullptr);
    DEFINE_ROUT_CLASS_NAMED(CExternCutSequenceCommand, ZLIST, ExternCutSequenceCommand, 0, 1,
        0x008149C8, ExternalList, ZEventBase, nullptr);
    DEFINE_ROUT_CLASS_NAMED(CCutSequenceShowHide, ZLIST, CutSequenceShowHide, 0, 1,
        0x00814914, HideObject, CCutSequenceEvent, nullptr);
    DEFINE_ROUT_CLASS_NAMED(CCutsequenceShowSubtitle, ZLIST, CutsequenceShowSubtitle, 0, 1,
        0x00814948, SubtitleText, CCutSequenceEvent, nullptr);
    DEFINE_ROUT_CLASS_NAMED(ZCutSeqDeleteObj, ZGEOM, CutSeqDeleteObject, 0x20, 0,
        0x008149A8, DeleteValue, ZEventBase, nullptr);
    DEFINE_ROUT_CLASS_NAMED(ZCutSeqBlood, ZGEOM, CutSeqBlood, 0x220, 0,
        0x008149D4, nullptr, ZEventBase, nullptr);
    DEFINE_ROUT_CLASS_NAMED(ZCutPushSceneOnKeyStart, ZGEOM, PushSceneOnKeyStart, 0x10, 0,
        0x008149F4, SceneName, ZEventBase, nullptr);
}
