#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Hitman
{
    // PC flow-data header. Plane payloads follow this prefix in the loaded resource.
    struct ZFlowData
    {
        RE_ADD_PADDING(0x10);
        int32_t m_iSizeX;
        int32_t m_iSizeY;
    };
    RE_VERIFY_OFFSET(ZFlowData, m_iSizeX, 0x10);
    RE_VERIFY_OFFSET(ZFlowData, m_iSizeY, 0x14);

    // Scene-owned crowd API; factory/render initialization is not introduced here.
    // PC registration 0x742510: ZSTDOBJ, class ID 0x200457, allocation 0x1B60.
    class ZHFlow : public Glacier::ZSTDOBJ
    {
    public:
        enum class State : int32_t
        {
            None = 0,
            Stand = 1,
            Walk = 2,
            Panic = 4,
            Dead = 6,
        };

        struct ZFlowInstance
        {
            RE_ADD_PADDING(0x08);
            uint8_t m_iScheduleInterval;
            RE_ADD_PADDING(3);
            Glacier::ZVector3 m_vMapPosition;
            int16_t m_iHeading;
            uint8_t m_iState;
            uint8_t m_iGeomType;
            ZFlowInstance* m_pNext;
            ZFlowInstance* m_pSchedulerNext;
        };

        // PC state vtables have six slots and no virtual destructor.
        class ZStateBase
        {
        public:
            virtual void VisibleUpdate(const ZHFlow* pFlow, const ZFlowInstance* pInstance,
                void* pBoneArrayInstance) const;
            virtual uint8_t ScheduledUpdate(ZHFlow* pFlow, ZFlowInstance* pInstance,
                uint8_t interval, float time);
            virtual bool AcceptStateLeave(ZFlowInstance* pInstance, State state) const;
            virtual void StateEnter(const ZHFlow* pFlow, ZFlowInstance* pInstance);
            virtual void StateLeave(const ZHFlow* pFlow, ZFlowInstance* pInstance);
            virtual const void* Bones(const ZHFlow* pFlow, const ZFlowInstance* pInstance) const;
        };

        // PC appended slots 118..133, after ZSTDOBJ. Declarations retain the real
        // contract without adding placeholder bodies for the renderer/simulation.
        virtual void ResetBones();
        virtual void UpdateBones();
        virtual bool ChkLineColi(Glacier::COLI* pColi);
        virtual void VisibleUpdateBegin();
        virtual void VisibleUpdateEnd();
        virtual void ExplodeBomb(const float* pRootPosition, float range);
        virtual void AddPanicSource(const float* pRootPosition, float range);
        virtual void SetLightList(const Glacier::REFTAB32& lights);
        virtual void CreateInitialFlowInstances();
        virtual uint32_t CreateListOfAvaibleStartPositions(uint16_t* pPositions, uint32_t capacity);
        virtual void FlowInstanceActorCollision();
        virtual void FlowInstanceCollision();
        virtual void CreateLookupMap();
        virtual void UpdateLookupMap();
        virtual void CalculateNewState(ZFlowInstance* pInstance) const;
        virtual void CreateStates();

        bool ChkLineColi(Glacier::COLI* pColi, bool bWantInvisible) override;

        void RootToMap(Glacier::ZVector3& result, const float* pRootPosition,
            int32_t sizeX, int32_t sizeY) const;
        uint32_t GetInstancesFromMap(const ZFlowInstance** pInstances, uint32_t capacity,
            const Glacier::ZVector3& position, int32_t range, const ZFlowInstance* pExclude);
        void ChangeState(ZFlowInstance* pInstance, State state) const;
        ZFlowInstance* FindLineCollision(float& fraction, const Glacier::ZVector3& start,
            const Glacier::ZVector3& end) const;
        float IntersectInstance(const Glacier::ZVector3& start, const Glacier::ZVector3& end,
            const ZFlowInstance* instance, const float* boneMatrices) const;

        // Unknown regions retain their PC extents; no PS2 field offsets are used.
        RE_ADD_PADDING(0xB0);
        uint32_t m_iNumberOfGeomTypes;             // 0xC0
        Glacier::ZLNKOBJ* m_pGeomTypes[16];        // 0xC4
        ZFlowData* m_pFlowData;                  // 0x104
        RE_ADD_PADDING(4);
        Glacier::ZMat3x3 m_mMapTransform;         // 0x10C
        Glacier::ZVector3 m_vMapOrigin;           // 0x130
        float m_fMapScaleX;                       // 0x13C
        float m_fMapScaleY;                       // 0x140
        RE_ADD_PADDING(8);
        uint32_t m_iNumberOfInstances;            // 0x14C
        RE_ADD_PADDING(4);
        ZStateBase* m_pStates[8];                 // 0x154
        RE_ADD_PADDING(0xD4);
        ZFlowInstance* m_pInstances;              // 0x248
        RE_ADD_PADDING(0xE44);
        int16_t* m_pLookupMap;                    // 0x1090
        RE_ADD_PADDING(0xACC);
    };

    RE_VERIFY_SIZE(ZHFlow, 0x1B60);
    RE_VERIFY_OFFSET(ZHFlow, m_iNumberOfGeomTypes, 0xC0);
    RE_VERIFY_OFFSET(ZHFlow, m_pGeomTypes, 0xC4);
    RE_VERIFY_OFFSET(ZHFlow, m_pFlowData, 0x104);
    RE_VERIFY_OFFSET(ZHFlow, m_mMapTransform, 0x10C);
    RE_VERIFY_OFFSET(ZHFlow, m_vMapOrigin, 0x130);
    RE_VERIFY_OFFSET(ZHFlow, m_fMapScaleX, 0x13C);
    RE_VERIFY_OFFSET(ZHFlow, m_fMapScaleY, 0x140);
    RE_VERIFY_OFFSET(ZHFlow, m_iNumberOfInstances, 0x14C);
    RE_VERIFY_OFFSET(ZHFlow, m_pStates, 0x154);
    RE_VERIFY_OFFSET(ZHFlow, m_pInstances, 0x248);
    RE_VERIFY_OFFSET(ZHFlow, m_pLookupMap, 0x1090);

    RE_VERIFY_SIZE(ZHFlow::ZFlowInstance, 0x24);
    RE_VERIFY_OFFSET(ZHFlow::ZFlowInstance, m_iScheduleInterval, 0x08);
    RE_VERIFY_OFFSET(ZHFlow::ZFlowInstance, m_vMapPosition, 0x0C);
    RE_VERIFY_OFFSET(ZHFlow::ZFlowInstance, m_iState, 0x1A);
    RE_VERIFY_OFFSET(ZHFlow::ZFlowInstance, m_pNext, 0x1C);
    RE_VERIFY_OFFSET(ZHFlow::ZFlowInstance, m_pSchedulerNext, 0x20);
    RE_VERIFY_SIZE(ZHFlow::ZStateBase, 0x04);
}
