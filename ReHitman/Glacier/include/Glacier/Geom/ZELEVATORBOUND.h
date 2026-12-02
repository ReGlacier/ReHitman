#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZELEVATORBOUND : public ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZELEVATORBOUND, 0x200112u);

        ZELEVATORBOUND(const char* pName, ZBaseGeom* pBaseGeom);
        ~ZELEVATORBOUND() override = default;

        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CalcCenSize() override;
        eGlobalTreeType GetBoundTreeType() const override;

        RE_ADD_PADDING(4);           // +0x10, PC ZSTDOBJ tail gap
        bool m_bHasTopBox;          // +0x14
        RE_ADD_PADDING(3);
        ZVector3 m_vTopBoxSize;     // +0x18
        ZVector3 m_vTopBoxCenter;   // +0x24
    };

    RE_VERIFY_SIZE(ZELEVATORBOUND, 0x30);
    RE_VERIFY_OFFSET(ZELEVATORBOUND, m_bHasTopBox, 0x14);
    RE_VERIFY_OFFSET(ZELEVATORBOUND, m_vTopBoxSize, 0x18);
    RE_VERIFY_OFFSET(ZELEVATORBOUND, m_vTopBoxCenter, 0x24);
}
