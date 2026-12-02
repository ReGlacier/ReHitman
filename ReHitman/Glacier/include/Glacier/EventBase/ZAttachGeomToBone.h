#pragma once
#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZLNKOBJ;

    class ZAttachGeomToBone : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZAttachGeomToBone);
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        void EditorCommand(ZMSGID command, ZDATA data) override;
        virtual void Attach();
        virtual void Detach();

        ZMSGID m_msgAttach;
        ZMSGID m_msgDetach;
        ZREF m_rGeom;
        uint32_t m_iBoneId;
        bool m_bOwnerDraw;
        bool m_bAttached;
        ZLNKOBJ* m_pLinkedGeom;
    };
    RE_VERIFY_SIZE(ZAttachGeomToBone, 0x44);
    RE_VERIFY_OFFSET(ZAttachGeomToBone, m_msgAttach, 0x30);
    RE_VERIFY_OFFSET(ZAttachGeomToBone, m_msgDetach, 0x32);
    RE_VERIFY_OFFSET(ZAttachGeomToBone, m_rGeom, 0x34);
    RE_VERIFY_OFFSET(ZAttachGeomToBone, m_iBoneId, 0x38);
    RE_VERIFY_OFFSET(ZAttachGeomToBone, m_bOwnerDraw, 0x3C);
    RE_VERIFY_OFFSET(ZAttachGeomToBone, m_bAttached, 0x3D);
    RE_VERIFY_OFFSET(ZAttachGeomToBone, m_pLinkedGeom, 0x40);
}
