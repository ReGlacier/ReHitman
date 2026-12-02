#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/ZRTTI.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/Base.h>
#include <Glacier/Runtime/ZGEOMCLASSINFO.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/Items/ITEMSTATE.h>
#include <cstdint>


namespace Glacier
{
    class ZItem : public ZGROUP
    {
    public:
        // RTTI
        // Type id 0x1007D1: the geom class ZItemTemplate::GetItemClassId() returns and
        // ZItemTemplate::CreateItem instantiates as a ZItem.
        DECLARE_GEOM_CLASS(ZItem, 0x1007D1u);

        // methods
        ZItem(const char* psName, ZBaseGeom* pBaseGeom);

        // vtbl (overrides from ZGEOM)
        ~ZItem() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void PostClassInit() override;
        void CopyData(const ZGEOM* Source) override;
        void PostSave(ISerializerStream& stream) override;
        bool PostLoad(ISerializerStream& stream) override;
        void CalcCenSize() override;
        void ClassInit2() override;
        void PostClassInit2() override;
        void ClassFrameUpdate() override;
        int32_t ClassCommand(ZMSGID message, void* data) override;
        void CorrectOwnerDrawMatrix(ZMat3x3& mMat, ZVector3& vPos, ZBaseGeom* pOwnerBaseGeom, uint32_t lBoneId) override;

        // vtbl (ZItem-own virtuals, slots [147, 173))
        virtual void CreateFromTemplate();
        virtual void GetItemRootTM(float *,float *);
        virtual void GetMainItemRootTM(float *,float *);
        virtual ITEMSTATE GetState() const;
        virtual bool SetState(ITEMSTATE, CCom*);
        virtual void Place(const ZMat3x3& mMat, const ZVector3& vPos);
        virtual uint32_t SetMain(uint32_t);
        virtual ZGEOM* GetMain();
        virtual void GetMainMatPos(float *,float *,uint32_t);
        virtual void SetItemTemplate(Glacier::ZREF itemTemplateRef);
        virtual ZItemTemplate* GetItemTemplate();
        virtual bool VerifyItemTemplate(const ZItemTemplate* itemTemplate);
        virtual void SetItemOwner(uint32_t,ZGROUP *,bool,bool);
        virtual ZGEOM* GetItemOwner() const;
        virtual ZAction* GetAction(uint32_t);
        virtual void InitPickup();
        virtual void EnablePickup(bool);
        virtual void OnMoved();
        virtual void OnMoving();
        virtual void Delete();
        virtual void Clear(uint32_t);
        virtual ZGEOM* GetMarkedGeom(char const*);
        virtual void AddActivate(ZItemState *,float);
        virtual void AddDeactivate(uint32_t, float);
        virtual void UpdateActivate();
        virtual void UpdateDeactivate();

        // methods
        // Debug admission for the four constructor table objects only, not initialization/callbacks.
        // Nonmutating and nonreserving; use immediately before creation on the engine thread.
        static bool CanAllocateItemTables();
        bool SetVisibleToNPCs(bool isVisible);

        bool IsNew() const { return m_NewItem; }

        uint8_t GetVisionID() const { return static_cast<uint8_t>(m_iVisionID); }
        void SetVisionID(uint8_t lID) { m_iVisionID = lID; }

        // members
        ITEMSTATE m_lCurrentState;
        uint32_t m_rItemTemplate;
        bool m_bVisibleToNPCs;
        RE_ADD_PADDING(3);
        uint32_t m_rItemOwner;
        uint32_t m_rMain;
        ZPoolAllocRefTab* m_pStateRemove;
        ZPoolAllocRefTab* m_pStateReuse;
        ZPoolAllocLinkSortRefTab* m_pDeactivateStates;
        ZPoolAllocLinkSortRefTab* m_pActivateStates;
        uint16_t m_msgSetItemState;
        uint16_t m_msgGetAvailableStates;
        uint16_t m_msgSetItem;
        RE_ADD_PADDING(2);
        uint32_t m_iVisionID;
        float m_fLastUpdatedPosition;
        bool m_bInMotion;
        bool m_NewItem;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(ZItem, 0x84); // Verified
}
