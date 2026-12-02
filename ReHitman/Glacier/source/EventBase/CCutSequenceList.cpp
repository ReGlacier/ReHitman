#include <Glacier/EventBase/CCutSequenceList.h>
#include <Glacier/EventBase/CCutSequence.h>
#include <Glacier/EventBase/CCutSequenceEvent.h>
#include <Glacier/EventBase/CCutSequenceInfo.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/ZMatPosAnim.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZENVIRONMENT.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <cstring>

namespace Glacier
{
    RE_VERIFY_OFFSET(Hitman::ZHitman3, m_bDeathSequenceActive, 0x13F4);
    RE_VERIFY_OFFSET(ZLNKOBJ, m_lVariantId, 0x4C);
    RE_VERIFY_OFFSET(ZLNKOBJ, m_Model, 0x6C);

    namespace
    {
        constexpr char CutSequenceBindings[] =
            "CutSequence={DropCutSequence=|tap(gc,cross) tap(gc,start);"
            "DropCutSequence2=tap(kb,esc);OverrideMap=hold(kb,m);};";
        Action::ZStaticBinds CutSequenceStaticBindings(CutSequenceBindings);
        Action::ZHandle DropCutSequence("DropCutSequence");
        Action::ZHandle DropCutSequence2("DropCutSequence2");

        bool EndsWith(const char* name, const char* suffix)
        {
            const size_t length = std::strlen(name);
            const size_t suffixLength = std::strlen(suffix);
            return length >= suffixLength && !_stricmp(name + length - suffixLength, suffix);
        }

        const char* ShortName(const char* name)
        {
            const char* separator = std::strrchr(name, '!');
            return separator ? separator + 1 : name;
        }

        template <typename T> bool Is(const ZBaseGeom* object)
        {
            return object->GetGeom() ? object->GetGeom()->IsDerivedFrom<T>() : object->IsDerivedFromStdObj(T::m_Id);
        }

        ZLNKOBJ* LinkedObject(ZGEOM* object)
        {
            if (!object || !object->IsDerivedFrom<ZGROUP>())
                return nullptr;
            for (auto* child = static_cast<ZGROUP*>(object)->LastChild();
                 ForNotGroupsCheck(child); child = child->GetPrev())
            {
                if (Is<ZIKLNKOBJ>(child))
                    return static_cast<ZLNKOBJ*>(child->GetGeom());
            }
            return nullptr;
        }

        void MoveTo(ZREF reference, const ZMat3x3& matrix, const ZVector3& position)
        {
            if (auto* object = ZBaseGeom::RefToPtr(reference))
            {
                if (auto* linked = LinkedObject(object->GetGeom()))
                    linked->MoveToMatPos(matrix.data, position);
                else
                    object->SetRootTM(matrix, position);
            }
        }

        Hitman::ZHM3GameData* GameData()
        {
            return static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        }

        Animation::Header* AnimationHeader(ZLNKOBJ* object, const char* name)
        {
            const auto handle = object->GetAnimVariationHandle(name);
            return object->GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(object->m_iAnimVariationFlags),
                g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        }
    }

    namespace CutSequenceListProperties
    {
        static RTP::ZDataProperty<bool> Ended{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            reinterpret_cast<bool*>(offsetof(SCutSequenceState, m_Ended))};
        static RTP::ZDataProperty<bool> Started{
            {Ended, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            reinterpret_cast<bool*>(offsetof(SCutSequenceState, m_Started))};
        static RTP::ZPropertyInfo StateInfo{Started, nullptr, nullptr};

        static void LoadStates(RTP::ZDataProperty<SCutSequenceState*>*, ISerializerStream& stream,
            ZSerializableBase& owner)
        {
            auto& list = static_cast<CCutSequenceList&>(owner);
            uint32_t count = 0;
            stream.ExchangeContainer(ZToken::Void, &count);
            list.SetSceneCount(count);
            for (uint32_t i = 0; i < count; ++i)
                RTP::LoadSerializable(reinterpret_cast<ZSerializableBase*>(&list.m_SceneStates[i]), &StateInfo, stream);
        }

        static void SaveStates(RTP::ZDataProperty<SCutSequenceState*>*, ISerializerStream& stream,
            ZSerializableBase& owner)
        {
            auto& list = static_cast<CCutSequenceList&>(owner);
            uint32_t count = list.m_SceneCount;
            stream.ExchangeContainer(ZToken::Void, &count);
            for (uint32_t i = 0; i < count; ++i)
                RTP::SaveSerializable(reinterpret_cast<ZSerializableBase*>(&list.m_SceneStates[i]), &StateInfo, stream);
        }

        static RTP::tVirtualTable<RTP::ZDataProperty<SCutSequenceState*>> StateTable{LoadStates, SaveStates};
        static RTP::ZDataProperty<float> Field88{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(CCutSequenceList, m_field88)};
        static RTP::ZDataProperty<bool> Field84{
            {Field88, nullptr, 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(CCutSequenceList, m_field84)};
        static RTP::ZDataProperty<bool> DestinationGroup{
            {Field84, nullptr, 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(CCutSequenceList, m_UseDestinationGroup)};
        static RTP::ZDataProperty<bool> NoSkip{
            {DestinationGroup, nullptr, 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(CCutSequenceList, m_NoSkip)};
        static RTP::ZDataProperty<bool> LetterBox{
            {NoSkip, nullptr, 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(CCutSequenceList, m_LetterBox)};
        static RTP::ZDataProperty<bool> ReuseObjects{
            {LetterBox, nullptr, 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(CCutSequenceList, m_ReuseObjects)};
        static RTP::ZDataProperty<SCutSequenceState*> States{
            {ReuseObjects, nullptr, 2}, &StateTable, CLASS_PROPERTY(CCutSequenceList, m_SceneStates)};
        static RTP::ZDataProperty<ZGEOMREF> Position{
            {States, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF, CLASS_PROPERTY(CCutSequenceList, m_DestinationPosition)};
    }

    DEFINE_ROUT_CLASS_NAMED(CCutSequenceList, ZLIST, CutSequenceList, 48, 0,
        0x814728, CutSequenceListProperties::Position, ZEventBase, nullptr);
    STATIC_CLASS_VAR_IMPL(CCutSequenceList, LINKREFTAB*, s_Queue, 0x99CF90, nullptr);

    CCutSequenceList::CCutSequenceList()
        : m_Autostarted(false), m_DestinationGroup(0), m_field6C(0), m_Requester(0),
          m_SceneStates(nullptr), m_SceneCount(0), m_UseDestinationGroup(false), m_field84(false),
          m_PlayerCollisionDisabled(false), m_Playing(false), m_EndPending(false), m_CreatedDestinationGroup(false),
          m_Events(16, 0), m_StartTime(), m_EndFrame(0), m_NextEventFrame(0), m_fieldD8(-1),
          m_CreatedObjects(16, 4), m_ReusedObjects(16, 4), m_MoveMode(false)
    {
    }

    CCutSequenceList::~CCutSequenceList()
    {
        if (s_Queue)
        {
            ZASSERT(m_pBaseGeom);
            s_Queue->RemoveIfExists(GetGeom()->GetRef());
            if (!s_Queue->Count())
                ZUniMemory::Delete(s_Queue);
            // PC clears the global even when other queued records remain.
            s_Queue = nullptr;
        }
        if (m_Playing && m_LetterBox)
        {
            auto* render = g_pSysInterface->WindowFirst;
            if (render->m_lInCutSequence)
            {
                --render->m_lInCutSequence;
                ZASSERT(render->m_lInCutSequence != static_cast<uint32_t>(-1));
                render->m_bUseSWLight = false;
            }
        }
        ZUniMemory::Free(m_SceneStates);
    }

    const RTP::ZPropertyInfo& CCutSequenceList::GetProperties() const { return Info; }

    void CCutSequenceList::RegisterInstance(uint32_t instanceCount)
    {
        if (!instanceCount || !s_Queue)
            s_Queue = ZUniMemory::New<LINKREFTAB>(4, 2);
        m_InstanceCount = instanceCount;
    }

    void CCutSequenceList::SetSceneCount(uint32_t count)
    {
        if (m_SceneCount == count)
            return;
        ZUniMemory::Free(m_SceneStates);
        m_SceneStates = count ? static_cast<SCutSequenceState*>(ZUniMemory::Allocate(count * sizeof(SCutSequenceState))) : nullptr;
        m_SceneCount = count;
    }

    void CCutSequenceList::Init()
    {
        auto* engine = g_pSysInterface->m_pEngineData;
        m_msgStart = engine->RegisterZMsg("CutSequence_Start", 0, __FILE__, __LINE__);
        m_msgEnd = engine->RegisterZMsg("CutSequence_End", 0, __FILE__, __LINE__);
        m_msgBegin = engine->RegisterZMsg("CutSequence_Begin", 0, __FILE__, __LINE__);
        m_msgLastFrame = engine->RegisterZMsg("CutSequence_LastFrame", 0, __FILE__, __LINE__);
        m_msgRequestData = engine->RegisterZMsg("CutSequenceRequestData", 0, __FILE__, __LINE__);
        m_msgRequestInfo = engine->RegisterZMsg("CutSequenceRequestInfo", 0, __FILE__, __LINE__);
        m_msgActivate = engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        m_msgPause = engine->RegisterZMsg("Pause", 0, __FILE__, __LINE__);
        m_msgUnPause = engine->RegisterZMsg("UnPause", 0, __FILE__, __LINE__);
        m_msgSetDestPos = engine->RegisterZMsg("CutSequence_SetDestPos", 0, __FILE__, __LINE__);
        m_msgEnableInfoDisplay = engine->RegisterZMsg("MSG_ENABLEINFODISPLAY", 0, __FILE__, __LINE__);
        m_msgDeleteObject = engine->RegisterZMsg("MSG_DELETEOBJECT", 0, __FILE__, __LINE__);
        m_msgCameraAdd = engine->RegisterZMsg("Camera_Add", 0, __FILE__, __LINE__);
        m_msgCameraAddWithPrio = engine->RegisterZMsg("Camera_AddWithPrio", 0, __FILE__, __LINE__);
        m_msgCameraRemove = engine->RegisterZMsg("Camera_Remove", 0, __FILE__, __LINE__);
        m_msgAddForceCamera = engine->RegisterZMsg("MainCameraControl_AddForceCamera", 0, __FILE__, __LINE__);
        m_msgRemoveForceCamera = engine->RegisterZMsg("MainCameraControl_RemoveForceCamera", 0, __FILE__, __LINE__);
        m_msgStartScene = engine->RegisterZMsg("CutSequence_StartScene", 0, __FILE__, __LINE__);
        auto* owner = static_cast<ZLIST*>(GetGeom());
        SetSceneCount(owner->m_pZList->Count());
        InitScenes();
    }

    void CCutSequenceList::InitScenes()
    {
        m_Starting = false;
        for (uint32_t i = 0; i < m_SceneCount; ++i)
            m_SceneStates[i] = {false, false};
        g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal("16_9_Queue",
            reinterpret_cast<int>(s_Queue), CCOM_TYPE_INT32);
        Action::instance->AddBindings(CutSequenceBindings);
    }

    void CCutSequenceList::Init2()
    {
        int reference = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rActiveCameraList", &reference);
        m_ActiveCameraList = reference;
        for (uint32_t i = 0; i < m_SceneCount; ++i)
        {
            if (auto* scene = GetScene(i))
                if (auto* data = RequestSceneData(scene); data && data->m_EndFrame > m_EndFrame)
                    m_EndFrame = data->m_EndFrame;
        }
        FindObjects();
    }

    void CCutSequenceList::FindObjects()
    {
        auto* scene = g_pSysInterface->m_pEngineData->GetSceneCom();
        int reference = 0;
        scene->GetVal("rCutSequenceObjects", &reference);
        m_Objects = static_cast<ZLIST*>(ZGEOM::RefToPtr(reference));
        reference = 0;
        scene->GetVal("HiddenCutsequenceObjects", &reference);
        m_HiddenObjects = static_cast<ZLIST*>(ZGEOM::RefToPtr(reference));
    }

    void CCutSequenceList::AddEvent(CCutSequenceEvent* event)
    {
        m_Events.AddSort(reinterpret_cast<ZREF>(event), static_cast<float>(event->GetTime()), 0);
    }

    ZGEOM* CCutSequenceList::GetScene(uint32_t index)
    {
        auto* objects = static_cast<ZLIST*>(GetGeom())->m_pZList;
        if (!objects)
            return nullptr;
        uint32_t current = 0;
        for (const ZREF reference : *objects)
            if (current++ == index)
                return ZGEOM::RefToPtr(reference);
        return nullptr;
    }

    SCutSequenceData* CCutSequenceList::RequestSceneData(ZGEOM* scene)
    {
        SCutSequenceData* data = nullptr;
        GetGeom()->SendCommand(scene, m_msgRequestData, &data);
        return data;
    }

    CCutSequenceList::ObjectRecord* CCutSequenceList::FindCreatedObject(ZREF original)
    {
        RefRun run;
        m_CreatedObjects.RunInitNxtRef(&run);
        while (auto* record = reinterpret_cast<ObjectRecord*>(m_CreatedObjects.RunNxtRefPtr(&run)))
            if (record->m_Data.m_Original == original)
                return record;
        return nullptr;
    }

    ZREF CCutSequenceList::FindHiddenObject(ZREF original)
    {
        const char* name = ShortName(ZBaseGeom::RefToPtr(original)->Name());
        if (m_HiddenObjects && m_HiddenObjects->m_pZList)
        {
            for (const ZREF reference : *m_HiddenObjects->m_pZList)
                if (auto* object = ZBaseGeom::RefToPtr(reference))
                    if (!_stricmp(ShortName(object->Name()), name))
                        return reference;
        }
        return 0;
    }

    ZREF CCutSequenceList::FindRootObject(ZREF original)
    {
        auto* source = ZBaseGeom::RefToPtr(original);
        if (!m_Objects)
            return 0;
        if (m_Objects->m_pZList)
        {
            for (const ZREF reference : *m_Objects->m_pZList)
                if (auto* object = ZBaseGeom::RefToPtr(reference))
                    if (EndsWith(object->Name(), source->Name()))
                        return reference;
        }
        ZREF root = original;
        const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg("CutSequence_RootGeom", 0, __FILE__, __LINE__);
        GetGeom()->SendCommand(m_Objects, message, &root);
        return root != original ? root : 0;
    }

    void CCutSequenceList::MoveObject(ZREF object, ZREF position)
    {
        auto* source = ZBaseGeom::RefToPtr(position);
        ZMat3x3 matrix;
        ZVector3 translation;
        if (m_DestinationPosition.GetRef())
        {
            matrix = source->m_mMat;
            source->GetPos(translation);
            ZBaseGeom::RefToPtr(m_DestinationPosition.GetRef())->GetRootMatPos(matrix, translation);
        }
        else
            source->GetRootTM(matrix, translation);
        MoveTo(object, matrix, translation);
    }

    ZREF CCutSequenceList::AcquireObject(const char* name, REFTAB* objects, SCutSequenceObjectData* info)
    {
        REFTAB* existing[] = {&m_CreatedObjects, &m_ReusedObjects};
        for (auto* table : existing)
        {
            RefRun run;
            table->RunInitNxtRef(&run);
            while (auto* record = reinterpret_cast<ObjectRecord*>(table->RunNxtRefPtr(&run)))
            {
                auto* object = ZBaseGeom::RefToPtr(record->m_Ref);
                if (object && EndsWith(object->Name(), name))
                {
                    ++record->m_Data.m_Users;
                    return record->m_Ref;
                }
            }
        }
        if (!objects)
            return 0;
        for (const ZREF reference : *objects)
        {
            auto* source = ZBaseGeom::RefToPtr(reference);
            if (!source || !EndsWith(source->Name(), name))
                continue;
            if (!g_pSysInterface->m_bWantBlood && source->GetGeom()->FindEvent("CutSeqBlood"))
                return 0;
            if (auto* hidden = ZBaseGeom::RefToPtr(FindHiddenObject(reference)))
            {
                hidden->Hide(true);
                m_HiddenObjectRefs.Add(hidden->GetRef());
                if (Is<ZGROUP>(source) && Is<ZGROUP>(hidden))
                {
                    auto* sourceChild = static_cast<ZGROUP*>(source->GetGeom())->FirstChild();
                    auto* hiddenChild = static_cast<ZGROUP*>(hidden->GetGeom())->FirstChild();
                    if (sourceChild && hiddenChild && Is<ZLNKOBJ>(sourceChild) && Is<ZLNKOBJ>(hiddenChild))
                        static_cast<ZLNKOBJ*>(sourceChild->GetGeom())->m_lVariantId = static_cast<ZLNKOBJ*>(hiddenChild->GetGeom())->m_lVariantId;
                }
            }
            ZREF result = 0;
            if (m_ReuseObjects || !(source->Control() & 0x400))
            {
                result = FindRootObject(reference);
                if (result)
                    source = ZBaseGeom::RefToPtr(result);
                else
                    result = source->GetRef();
                auto* data = reinterpret_cast<ObjectData*>(m_ReusedObjects.Add(result));
                const bool wasInactive = (source->Control() & 0x400) != 0;
                if (wasInactive)
                    source->MakeActive();
                *data = {info ? static_cast<uint32_t>(info->m_KeepEndPosition) : 0u, 1, reference,
                    static_cast<uint32_t>(wasInactive)};
                if (auto* linked = LinkedObject(source->GetGeom()))
                    linked->Invisible();
                else
                    source->GetGeom()->Invisible();
            }
            else
            {
                ZGROUP* destination = g_pSysInterface->m_pEngineData->m_pRoot;
                const ZREF root = FindRootObject(reference);
                auto* counterpart = ZBaseGeom::RefToPtr(root);
                if (counterpart)
                {
                    auto* originalLinked = LinkedObject(source->GetGeom());
                    auto* linked = LinkedObject(counterpart->GetGeom());
                    if (originalLinked && linked)
                    {
                        if (info && info->m_InstantDeath)
                        {
                            const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg("Msg_InstantDeath", 0, __FILE__, __LINE__);
                            linked->SendCommand(linked, message, nullptr);
                        }
                        linked->Invisible();
                        if (linked->IsDerivedFrom<ZPlayer>())
                        {
                            auto* player = static_cast<ZPlayer*>(linked);
                            if (m_NoSkip || (info && !info->m_KeepEndPosition))
                            {
                                m_PlayerCollisionDisabled = true;
                                player->DisableCollision();
                            }
                            if (player->IsAiming())
                            {
                                ZIKCALLBACK callback{};
                                callback.lCallBackId = -1;
                                player->RemoveAimTarget(0.0f, callback);
                            }
                        }
                        auto* data = reinterpret_cast<ObjectData*>(m_ReusedObjects.Add(root));
                        *data = {0, 1, reference, 0};
                        if (info)
                        {
                            if (info->m_HideItems && linked->IsDerivedFrom<ZLNKWHANDS>())
                            {
                                auto* hands = static_cast<ZLNKWHANDS*>(linked);
                                if (auto* item = hands->GetRHandItem()) item->Hide(true);
                                if (auto* item = hands->GetLHandItem()) item->Hide(true);
                            }
                            data->m_KeepEndPosition = info->m_KeepEndPosition;
                        }
                        counterpart->Hide(false);
                        return root;
                    }
                    counterpart->Hide(true);
                    destination = counterpart->ParentGroup();
                }
                if (m_UseDestinationGroup)
                {
                    destination = static_cast<ZGROUP*>(ZGEOM::RefToPtr(m_DestinationGroup));
                    ZASSERT(destination && destination != g_pSysInterface->m_pEngineData->m_pRoot);
                    ZASSERT(destination->IsDerivedFrom<ZGROUP>());
                    destination->CreateParentsRecur(source->ParentGroup(), &destination, true);
                    destination->MakeActive();
                }
                auto* clone = source->GetGeom()->Duplicate(destination, nullptr, true);
                clone->MakeDynamic(true);
                clone->SetAutoRoomAssign(true);
                MoveObject(clone->GetRef(), source->GetRef());
                if (!clone)
                    return 0;
                if (auto* animation = static_cast<ZMatPosAnim*>(clone->FindEvent("MatPosAnim")))
                {
                    if (auto* parent = source->Parent()->GetGeom())
                    {
                        ZMat3x3 matrix;
                        ZVector3 position;
                        parent->GetRootTM(matrix, position);
                        if (auto* offset = ZBaseGeom::RefToPtr(m_DestinationPosition.GetRef()))
                        {
                            ZMat3x3 offsetMatrix;
                            offset->GetRootTM(offsetMatrix, position);
                            mmmul(matrix.data, offsetMatrix.data);
                        }
                        animation->SetRotMat(matrix.data);
                        if (m_MoveMode)
                            animation->SetOffset(position);
                        animation->RunOffscreen(true);
                    }
                }
                clone->DoInit();
                if (clone->IsDerivedFrom<ZGROUP>())
                {
                    auto* object = clone->BaseGeom();
                    while (object)
                    {
                        if (!object->Parent() || !(object->Parent()->Control() & 0x40040000))
                            object->MakeDynamic(true);
                        if (Is<ZLIGHT>(object))
                            object->LightNotifyPotentialDetachment(true);
                        object->SetControl(0x2000000, 0);
                        clone->RecurGetNext(&object);
                    }
                }
                else
                {
                    if (!clone->BaseGeom()->ParentGroup() || !(clone->BaseGeom()->ParentGroup()->Control() & 0x40040000))
                        clone->MakeDynamic(true);
                    if (clone->IsDerivedFrom<ZLIGHT>())
                        clone->BaseGeom()->LightNotifyPotentialDetachment(true);
                    clone->BaseGeom()->SetControl(0x2000000, 0);
                }
                result = clone->GetRef();
                clone->MakeActive();
                if (!ZGEOM::RefToPtr(result))
                    continue;
                auto* data = reinterpret_cast<ObjectData*>(m_CreatedObjects.Add(result));
                *data = {0, 1, source->GetRef(), 0};
                if (Is<ZENVIRONMENT>(source))
                {
                    data->m_WasInactive = (source->Control() & 0x400) == 0;
                    source->MakeActive();
                }
                if (auto* linked = LinkedObject(clone))
                    linked->SetCutSequence(true);
                clone->Hide(false);
            }
            auto* object = ZBaseGeom::RefToPtr(result);
            const auto runOffscreen = g_pSysInterface->m_pEngineData->RegisterZMsg("RunOffScreen", 0, __FILE__, __LINE__);
            object->SendCommandRecursive(runOffscreen, reinterpret_cast<ZDATA>(1), nullptr);
            return result;
        }
        return 0;
    }

    void CCutSequenceList::RestoreObject(const ObjectRecord& record)
    {
        auto* object = ZBaseGeom::RefToPtr(record.m_Ref);
        if (!object)
            return;
        if (auto* linked = LinkedObject(object->GetGeom()))
        {
            if (linked->IsDerivedFrom<ZPlayer>() && m_PlayerCollisionDisabled)
            {
                m_PlayerCollisionDisabled = false;
                static_cast<ZPlayer*>(linked)->EnableCollision();
            }
            if (record.m_Data.m_KeepEndPosition)
            {
                ZMat3x3 matrix;
                ZVector3 position;
                linked->GetRootTM(matrix, position);
                linked->PushState();
                linked->SetCutSequence(false);
                linked->MoveToMatPos(matrix.data, position);
            }
            else
                linked->PushState();
            if (linked->IsDerivedFrom<ZLNKWHANDS>())
            {
                auto* hands = static_cast<ZLNKWHANDS*>(linked);
                if (auto* item = hands->GetRHandItem()) item->Hide(false);
                if (auto* item = hands->GetLHandItem()) item->Hide(false);
            }
            linked->SendCommand(m_msgEnd, reinterpret_cast<ZDATA>(GetGeom()->GetRef()), nullptr);
        }
        else
        {
            object->GetGeom()->PushState();
            object->SendCommand(m_msgEnd, reinterpret_cast<ZDATA>(GetGeom()->GetRef()), nullptr);
        }
        if (record.m_Data.m_WasInactive)
            object->MakeInactive();
    }

    void CCutSequenceList::DeleteObject(ZBaseGeom* object, bool restore)
    {
        if (Is<ZENVIRONMENT>(object))
        {
            auto* record = reinterpret_cast<ObjectRecord*>(m_CreatedObjects.Find(object->GetRef()));
            if (record && !record->m_Data.m_WasInactive)
                if (auto* original = ZBaseGeom::RefToPtr(record->m_Data.m_Original))
                    original->MakeInactive();
        }
        if (!restore)
            return;
        if (m_Objects && m_Objects->m_pZList)
        {
            for (const ZREF reference : *m_Objects->m_pZList)
            {
                auto* original = ZBaseGeom::RefToPtr(reference);
                if (!original || _stricmp(object->Name(), original->Name()))
                    continue;
                original->Hide(false);
                auto* originalLinked = LinkedObject(original->GetGeom());
                auto* linked = LinkedObject(object->GetGeom());
                if (originalLinked && linked)
                {
                    ZMat3x3 matrix;
                    ZVector3 position;
                    linked->BaseGeom()->ParentGroup()->GetRootTM(matrix, position);
                    originalLinked->MoveToMatPos(matrix.data, position);
                    originalLinked->CopyPoseFrom(linked);
                    originalLinked->Hide(false);
                }
            }
        }
        bool deleteObject = true;
        object->SendCommand(m_msgDeleteObject, &deleteObject, nullptr);
        if (deleteObject)
            object->~ZBaseGeom();
    }

    void CCutSequenceList::UpdateScene(ZLIST* scene, float frame)
    {
        if (!scene->m_pZList)
            return;
        for (const ZREF reference : *scene->m_pZList)
        {
            auto* source = ZBaseGeom::RefToPtr(reference);
            if (!source || std::strstr(source->Name(), "Position"))
                continue;
            SCutSequenceInfoRequest request{source->Name(), nullptr};
            GetGeom()->SendCommand(scene, m_msgRequestInfo, &request);
            const ZREF object = AcquireObject(source->Name(), scene->m_pZList, request.m_Data);
            if (!object || !request.m_Data)
                continue;
            auto* info = request.m_Data;
            auto* linked = LinkedObject(ZBaseGeom::RefToPtr(object)->GetGeom());
            if (!linked || !info->m_HasAnimation || !(info->m_AnimationEndFrame < frame))
                continue;
            const unsigned int next = info->m_AnimationIndex + 1;
            if (next >= static_cast<unsigned int>(info->m_Positions.Count()))
                continue;
            info->m_AnimationIndex = static_cast<uint8_t>(next);
            const char* animation = info->GetAnimationName(info->m_AnimationIndex);
            if (!animation)
                continue;
            if (info->m_HasPosition)
                MoveObject(object, info->GetPosition(info->m_AnimationIndex));
            info->m_AnimationEndFrame += static_cast<float>(linked->GetAnim(animation)->m_Frames - 1);
            linked->ActivateAnim(AnimationHeader(linked, animation), 17);
            linked->UpdateGeometry(true);
        }
    }

    void CCutSequenceList::StartScene(ZLIST* scene)
    {
        if (!scene->m_pZList)
            return;
        for (const ZREF reference : *scene->m_pZList)
        {
            auto* source = ZBaseGeom::RefToPtr(reference);
            if (!source || std::strstr(source->Name(), "Position"))
                continue;
            const char* name = ShortName(source->Name());
            SCutSequenceInfoRequest request{name, nullptr};
            GetGeom()->SendCommand(scene, m_msgRequestInfo, &request);
            const ZREF referenceToObject = AcquireObject(name, scene->m_pZList, request.m_Data);
            if (!referenceToObject)
                continue;
            auto* object = ZBaseGeom::RefToPtr(referenceToObject);
            if (auto* info = request.m_Data)
            {
                auto* linked = LinkedObject(object->GetGeom());
                if (info->m_HasPosition)
                    MoveObject(referenceToObject, info->m_Position);
                if (info->m_HandObject && linked && linked->IsDerivedFrom<ZLNKWHANDS>())
                {
                    auto* itemTemplate = static_cast<ZItemTemplate*>(ZGEOM::RefToPtr(info->m_HandObject));
                    auto* item = itemTemplate->CreateItem(object->ParentGroup(), ZItemTemplate::kItemGroupId, false, false);
                    static_cast<ZLNKWHANDS*>(linked)->ForceRHandItem(item, false);
                }
                if (info->m_HasAnimation && linked)
                {
                    auto* header = AnimationHeader(linked, info->GetAnimationName(0));
                    if (info->m_HasFrameRange)
                    {
                        linked->ActivateAnimSegment(header, 17, info->m_StartFrame, info->m_EndFrame, 1.0f);
                        info->m_AnimationEndFrame = info->m_EndFrame;
                    }
                    else
                    {
                        linked->ActivateAnim(header, 1);
                        if (auto* animation = linked->GetAnim(info->GetAnimationName(0)))
                            info->m_AnimationEndFrame = static_cast<float>(animation->m_Frames - 1);
                    }
                    linked->UpdateGeometry(true);
                }
                if (info->m_HasFrameRange)
                {
                    int start = static_cast<int>(info->m_StartFrame);
                    int end = static_cast<int>(info->m_EndFrame);
                    object->SendCommand(2058, &start, nullptr);
                    object->SendCommand(2059, &end, nullptr);
                    object->SendCommand(m_msgActivate, nullptr, nullptr);
                }
            }
            if (Is<ZGROUP>(object) && cstrcmp(object->Name(), "CameraContainer"))
            {
                for (auto* child = static_cast<ZGROUP*>(object->GetGeom())->FirstChild(); child; child = child->Next())
                {
                    if (Is<ZCAMERA>(child))
                    {
                        child->GetRef();
                        break;
                    }
                }
            }
        }
    }

    void CCutSequenceList::EndScene(ZLIST* scene, bool restore)
    {
        if (!scene->m_pZList)
            return;
        for (const ZREF reference : *scene->m_pZList)
        {
            auto* record = reinterpret_cast<ObjectRecord*>(m_ReusedObjects.Find(reference));
            if (record && --record->m_Data.m_Users == 0)
            {
                const ZREF object = record->m_Ref;
                if (restore)
                    RestoreObject(*record);
                m_ReusedObjects.Remove(object);
            }
            else if (auto* created = FindCreatedObject(reference))
            {
                if (--created->m_Data.m_Users == 0)
                {
                    const ZREF object = created->m_Ref;
                    if (auto* base = ZBaseGeom::RefToPtr(object))
                        DeleteObject(base, restore);
                    m_CreatedObjects.Remove(object);
                }
            }
        }
    }

    void CCutSequenceList::Stop()
    {
        if (auto* game = GameData(); game && game->m_pEventCamera)
            game->m_pEventCamera->ShowEventCamera();
        m_Autostarted = false;
        RefRun run;
        m_ReusedObjects.RunInitNxtRef(&run);
        while (auto* record = reinterpret_cast<ObjectRecord*>(m_ReusedObjects.RunNxtRefPtr(&run)))
            RestoreObject(*record);
        m_ReusedObjects.Clear();
        for (const ZREF reference : m_HiddenObjectRefs)
            if (auto* object = ZBaseGeom::RefToPtr(reference))
                object->Hide(false);
        for (const ZREF reference : m_CreatedObjects)
            if (auto* object = ZBaseGeom::RefToPtr(reference))
                DeleteObject(object, true);
        m_CreatedObjects.Clear();
        m_ReusedObjects.Clear();
        for (uint32_t i = 0; i < m_SceneCount; ++i)
            m_SceneStates[i] = {false, false};
        m_Playing = false;
        if (m_Requester)
        {
            GetGeom()->SendCommand(m_Requester, m_msgEnd, reinterpret_cast<ZDATA>(GetGeom()->GetRef()));
            m_Requester = 0;
        }
        if (m_UseDestinationGroup && m_CreatedDestinationGroup)
        {
            auto* group = static_cast<ZGROUP*>(ZGEOM::RefToPtr(m_DestinationGroup));
            ZASSERT(group && group->IsDerivedFrom<ZGROUP>());
            if (!group->ChildCount())
            {
                group->Delete();
                m_DestinationGroup = 0;
                m_CreatedDestinationGroup = false;
            }
        }
        GetGeom()->SendCommand(GetGeom(), m_msgEnd, nullptr);
    }

    void CCutSequenceList::FrameUpdate()
    {
        if (!m_Playing)
            return;
        const int64_t elapsed = static_cast<int32_t>(g_pSysInterface->FrameTime.secs - m_StartTime.secs);
        const int32_t fixedFrame = static_cast<int32_t>((25600 * elapsed) >> 10);
        const float frame = static_cast<float>(fixedFrame) * (1.0f / 1024.0f);
        for (uint32_t i = 0; i < m_SceneCount; ++i)
        {
            auto* scene = GetScene(i);
            auto* data = scene ? RequestSceneData(scene) : nullptr;
            if (!data)
                continue;
            if (m_SceneStates[i].m_Started && !m_SceneStates[i].m_Ended)
                UpdateScene(static_cast<ZLIST*>(scene), frame);
            if (!m_SceneStates[i].m_Started && data->m_StartFrame <= frame)
            {
                StartScene(static_cast<ZLIST*>(scene));
                m_SceneStates[i].m_Started = true;
            }
        }
        for (uint32_t i = 0; i < m_SceneCount; ++i)
        {
            auto* scene = GetScene(i);
            auto* data = scene ? RequestSceneData(scene) : nullptr;
            if (data && !m_SceneStates[i].m_Ended && data->m_EndFrame < frame)
            {
                EndScene(static_cast<ZLIST*>(scene), data->m_RestoreObjects);
                m_SceneStates[i].m_Ended = true;
            }
        }
        ZASSERT(m_NextEventFrame < 2000000);
        while (m_NextEventFrame < frame)
        {
            if (m_CurrentEvent)
            {
                auto* event = reinterpret_cast<CCutSequenceEvent*>(*m_CurrentEvent);
                event->Run(&m_CreatedObjects, &m_ReusedObjects);
                m_NextEventFrame = static_cast<int>(m_EndFrame + 1000000.0f);
                m_CurrentEvent = m_Events.GetNextRefPtr(m_CurrentEvent);
                if (m_CurrentEvent && *m_CurrentEvent)
                    m_NextEventFrame = reinterpret_cast<CCutSequenceEvent*>(*m_CurrentEvent)->GetTime();
            }
            else
            {
                RefRun run;
                m_Events.RunInitNxtRef(&run);
                m_CurrentEvent = m_Events.RunNxtRefPtr(&run);
                m_NextEventFrame = static_cast<int>(m_EndFrame + 100000.0f);
                if (m_CurrentEvent)
                    m_NextEventFrame = *m_CurrentEvent ? reinterpret_cast<CCutSequenceEvent*>(*m_CurrentEvent)->GetTime()
                        : static_cast<int>(m_EndFrame + 1000.0f);
            }
        }
        if (m_EndPending)
            Stop();
        bool finished = frame + 1.0f >= m_EndFrame;
        if (!m_NoSkip)
        {
            const bool pressed = DropCutSequence.Digital() || DropCutSequence2.Digital();
            if (!m_CancelInput)
            {
                if (pressed)
                    m_CancelInput = 1;
            }
            else if (m_CancelInput == 1 && !pressed)
            {
                const auto cancel = g_pSysInterface->m_pEngineData->RegisterZMsg("CutSequence_Cancel", 0, __FILE__, __LINE__);
                GetGeom()->SendCommand(m_Requester, cancel, reinterpret_cast<ZDATA>(GetGeom()->GetRef()));
                m_CancelInput = 0;
                finished = true;
            }
        }
        if (finished)
        {
            GetGeom()->SendCommand(m_Requester, m_msgLastFrame, reinterpret_cast<ZDATA>(GetGeom()->GetRef()));
            GetGeom()->SendCommand(m_msgLastFrame, reinterpret_cast<ZDATA>(GetGeom()->GetRef()), nullptr);
            m_EndPending = true;
        }
    }

    int CCutSequenceList::Command(ZMSGID command, ZDATA data)
    {
        if (command != m_msgStart && command != m_msgStartScene)
        {
            if (command == m_msgSetDestPos)
                m_DestinationPosition.m_Value = reinterpret_cast<ZREF>(data);
            else if (command != m_msgPause && command != m_msgUnPause && command == m_msgEnd && m_Playing)
                Stop();
            return 0;
        }
        auto* game = GameData();
        if (game && game->m_pEventCamera)
            game->m_pEventCamera->HideEventCamera();
        m_Starting = true;
        auto* engine = g_pSysInterface->m_pEngineData;
        auto* sceneCom = engine->GetSceneCom();
        int levelControl = 0;
        sceneCom->GetVal("LevelControl", &levelControl);
        const auto toggleMap = engine->RegisterZMsg("ToggleMap", 0, __FILE__, __LINE__);
        GetGeom()->SendCommand(static_cast<ZREF>(levelControl), toggleMap, nullptr);
        if (g_pGameData)
            if (auto* player = g_pGameData->GetPlayer(0); player && player->IsDerivedFrom<ZPlayer>())
                player->DragBody(nullptr);
        m_Requester = data ? static_cast<ZGEOM*>(data)->GetRef() : 0;
        if (m_Playing)
            return 0;
        m_Autostarted = true;
        m_HiddenObjectRefs.Clear();
        if (g_pGlobalCOM)
            g_pGlobalCOM->SetVal("strCutsequenceAutostarted", "1");
        int hitmanDisabled = 0;
        sceneCom->GetVal("HitmanDisabled", &hitmanDisabled);
        if (hitmanDisabled || (game && game->m_Hitman3 && game->m_Hitman3->m_bDeathSequenceActive) ||
            (m_LetterBox && g_pSysInterface->WindowFirst->m_lInCutSequence))
        {
            const ZREF reference = GetGeom()->GetRef();
            ZASSERT(s_Queue);
            if (!s_Queue->Find(reference))
            {
                auto* queued = reinterpret_cast<QueuedCommand*>(s_Queue->Add(reference));
                *queued = {m_Requester, m_msgStart};
            }
            return 0;
        }
        m_StartTime = g_pSysInterface->FrameTime;
        if (auto* firstScene = GetScene(0))
            if (auto* sceneData = RequestSceneData(firstScene))
                m_StartTime.secs += static_cast<int>(sceneData->m_StartFrame * 0.039999999f * -1024.0f);
        m_CurrentEvent = nullptr;
        m_NextEventFrame = 0;
        m_Playing = true;
        m_EndPending = false;
        m_CancelInput = 0;
        ZASSERT(!m_LetterBox || !g_pSysInterface->WindowFirst->m_lInCutSequence);
        if (m_UseDestinationGroup || m_DestinationPosition.GetRef())
        {
            auto* destination = ZGEOM::RefToPtr(m_DestinationGroup);
            if (destination)
            {
                ZASSERT(destination->IsDerivedFrom<ZGROUP>());
            }
            else
            {
                destination = engine->m_pRoot->FindGeom("CutSeqDestGroup", nullptr);
                if (!destination)
                {
                    destination = engine->m_pRoot->CreateGeom("CutSeqDestGroup", ZGROUP::m_TypeId, true);
                    destination->DoInit();
                    if (m_DestinationPosition.GetRef())
                    {
                        m_UseDestinationGroup = true;
                        ZMat3x3 matrix;
                        ZVector3 position;
                        ZBaseGeom::RefToPtr(m_DestinationPosition.GetRef())->GetRootTM(matrix, position);
                        destination->SetRootTM(matrix, position);
                    }
                    m_CreatedDestinationGroup = true;
                }
            }
            m_DestinationGroup = destination->GetRef();
        }
        const uint32_t count = static_cast<uint32_t>(sceneCom->GetDataLen("rRunningCutScenes")) / sizeof(ZREF);
        auto* running = static_cast<int*>(ZUniMemory::Allocate((count + 1) * sizeof(int)));
        if (count)
            sceneCom->GetVal("rRunningCutScenes", running);
        running[count] = GetGeom()->GetRef();
        sceneCom->SetVal("rRunningCutScenes", running, static_cast<int>(count + 1));
        ZUniMemory::Free(running);
        return 0;
    }
}
