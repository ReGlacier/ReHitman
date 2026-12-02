#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/PF4/ZMetaNode.h>

namespace Hitman
{
    class ZBodyBagBox : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZBodyBagBox, 0x200452u);

        ZBodyBagBox(const char* name, Glacier::ZBaseGeom* baseGeom);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit2() override;

        Glacier::PF4::ZMetaNode m_MetaNode;
        int m_iCapacity{1};
    };
    RE_VERIFY_SIZE(ZBodyBagBox, 0x3C);
    RE_VERIFY_OFFSET(ZBodyBagBox, m_MetaNode, 0x10);
    RE_VERIFY_OFFSET(ZBodyBagBox, m_iCapacity, 0x38);
}
