#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZSTL/LINKSORTREFTAB.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Glacier
{
    class CCutSequenceEvent;
        struct SCutSequenceData;
        struct SCutSequenceObjectData;

    struct SCutSequenceState
    {
        bool m_Started;
        bool m_Ended;
    };
    RE_VERIFY_SIZE(SCutSequenceState, 2);

    class CCutSequenceList : public CBaseEvent<ZLIST>
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceList);
        CCutSequenceList();
        ~CCutSequenceList() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void RegisterInstance(uint32_t instanceCount = 0) override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        virtual void AddEvent(CCutSequenceEvent* event);
        virtual void InitScenes();
        virtual void FindObjects();

        struct ObjectData
        {
            uint32_t m_KeepEndPosition;
            uint32_t m_Users;
            ZREF m_Original;
            uint32_t m_WasInactive;
        };
        struct ObjectRecord
        {
            ZREF m_Ref;
            ObjectData m_Data;
        };
        struct QueuedCommand
        {
            ZREF m_Requester;
            uint32_t m_Message;
        };
        STATIC_CLASS_VAR(CCutSequenceList, LINKREFTAB*, s_Queue);

        void SetSceneCount(uint32_t count);
        ZGEOM* GetScene(uint32_t index);
        SCutSequenceData* RequestSceneData(ZGEOM* scene);
        ObjectRecord* FindCreatedObject(ZREF original);
        ZREF FindHiddenObject(ZREF original);
        ZREF FindRootObject(ZREF original);
        ZREF AcquireObject(const char* name, REFTAB* objects, SCutSequenceObjectData* info);
        void MoveObject(ZREF object, ZREF position);
        void RestoreObject(const ObjectRecord& record);
        void DeleteObject(ZBaseGeom* object, bool restore);
        void StartScene(ZLIST* scene);
        void UpdateScene(ZLIST* scene, float frame);
        void EndScene(ZLIST* scene, bool restore);
        void Stop();

        uint32_t m_InstanceCount;
        bool m_Autostarted;
        ZMSGID m_msgStart;
        ZMSGID m_msgEnd;
        ZMSGID m_msgBegin;
        ZMSGID m_msgLastFrame;
        ZMSGID m_msgRequestData;
        ZMSGID m_msgRequestInfo;
        ZMSGID m_msgActivate;
        ZMSGID m_msgPause;
        ZMSGID m_msgUnPause;
        ZMSGID m_msgSetDestPos;
        ZMSGID m_msgEnableInfoDisplay;
        ZMSGID m_msgDeleteObject;
        ZMSGID m_msgCameraAdd;
        ZMSGID m_msgCameraAddWithPrio;
        ZMSGID m_msgCameraRemove;
        ZMSGID m_msgAddForceCamera;
        ZMSGID m_msgRemoveForceCamera;
        ZMSGID m_msgStartScene;
        ZREF m_DestinationGroup;
        uint32_t m_field60;
        uint32_t m_field64;
        ZGEOMREF m_DestinationPosition;
        uint32_t m_field6C;
        ZREF m_Requester;
        ZREF m_ActiveCameraList;
        SCutSequenceState* m_SceneStates;
        uint32_t m_SceneCount;
        bool m_ReuseObjects;
        bool m_LetterBox;
        bool m_NoSkip;
        bool m_UseDestinationGroup;
        bool m_field84;
        RE_ADD_PADDING(3);
        float m_field88;
        bool m_Starting;
        bool m_PlayerCollisionDisabled;
        bool m_Playing;
        bool m_EndPending;
        bool m_CreatedDestinationGroup;
        RE_ADD_PADDING(3);
        uint32_t m_CancelInput;
        LINKSORTREFTAB m_Events;
        uint32_t* m_CurrentEvent;
        TIMETYPE m_StartTime;
        float m_EndFrame;
        uint32_t m_fieldD0;
        int32_t m_NextEventFrame;
        int32_t m_fieldD8;
        REFTAB m_CreatedObjects;
        REFTAB m_ReusedObjects;
        ZLIST* m_Objects;
        ZLIST* m_HiddenObjects;
        REFTAB32 m_HiddenObjectRefs;
        bool m_MoveMode;
    };
    RE_VERIFY_SIZE(CCutSequenceList::ObjectData, 0x10);
    RE_VERIFY_OFFSET(CCutSequenceList::ObjectData, m_KeepEndPosition, 0);
    RE_VERIFY_OFFSET(CCutSequenceList::ObjectData, m_Users, 4);
    RE_VERIFY_OFFSET(CCutSequenceList::ObjectData, m_Original, 8);
    RE_VERIFY_OFFSET(CCutSequenceList::ObjectData, m_WasInactive, 0xC);
    RE_VERIFY_SIZE(CCutSequenceList::ObjectRecord, 0x14);
    RE_VERIFY_SIZE(CCutSequenceList::QueuedCommand, 8);
    RE_VERIFY_OFFSET(CCutSequenceList::ObjectRecord, m_Data, 4);
    RE_VERIFY_SIZE(CCutSequenceList, 0x1CC);
    RE_VERIFY_OFFSET(CCutSequenceList, m_InstanceCount, 0x30);
    RE_VERIFY_OFFSET(CCutSequenceList, m_Autostarted, 0x34);
    RE_VERIFY_OFFSET(CCutSequenceList, m_msgStart, 0x36);
    RE_VERIFY_OFFSET(CCutSequenceList, m_msgStartScene, 0x58);
    RE_VERIFY_OFFSET(CCutSequenceList, m_DestinationGroup, 0x5C);
    RE_VERIFY_OFFSET(CCutSequenceList, m_DestinationPosition, 0x68);
    RE_VERIFY_OFFSET(CCutSequenceList, m_Requester, 0x70);
    RE_VERIFY_OFFSET(CCutSequenceList, m_SceneStates, 0x78);
    RE_VERIFY_OFFSET(CCutSequenceList, m_SceneCount, 0x7C);
    RE_VERIFY_OFFSET(CCutSequenceList, m_ReuseObjects, 0x80);
    RE_VERIFY_OFFSET(CCutSequenceList, m_LetterBox, 0x81);
    RE_VERIFY_OFFSET(CCutSequenceList, m_NoSkip, 0x82);
    RE_VERIFY_OFFSET(CCutSequenceList, m_UseDestinationGroup, 0x83);
    RE_VERIFY_OFFSET(CCutSequenceList, m_field88, 0x88);
    RE_VERIFY_OFFSET(CCutSequenceList, m_Starting, 0x8C);
    RE_VERIFY_OFFSET(CCutSequenceList, m_Playing, 0x8E);
    RE_VERIFY_OFFSET(CCutSequenceList, m_CancelInput, 0x94);
    RE_VERIFY_OFFSET(CCutSequenceList, m_Events, 0x98);
    RE_VERIFY_OFFSET(CCutSequenceList, m_CurrentEvent, 0xC4);
    RE_VERIFY_OFFSET(CCutSequenceList, m_StartTime, 0xC8);
    RE_VERIFY_OFFSET(CCutSequenceList, m_EndFrame, 0xCC);
    RE_VERIFY_OFFSET(CCutSequenceList, m_NextEventFrame, 0xD4);
    RE_VERIFY_OFFSET(CCutSequenceList, m_CreatedObjects, 0xDC);
    RE_VERIFY_OFFSET(CCutSequenceList, m_ReusedObjects, 0xF8);
    RE_VERIFY_OFFSET(CCutSequenceList, m_Objects, 0x114);
    RE_VERIFY_OFFSET(CCutSequenceList, m_HiddenObjects, 0x118);
    RE_VERIFY_OFFSET(CCutSequenceList, m_HiddenObjectRefs, 0x11C);
    RE_VERIFY_OFFSET(CCutSequenceList, m_MoveMode, 0x1C8);
}
