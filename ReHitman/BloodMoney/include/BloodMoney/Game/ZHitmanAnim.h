#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>

namespace Hitman
{
    class ZHitmanAnim : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZHitmanAnim, 0x200448u);

        ZHitmanAnim(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZHitmanAnim() override;

        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;

        using Glacier::ZSTDOBJ::CopyData;
        // PC slot 118; the inherited ZGEOM overload remains in slot 104.
        virtual void CopyData(const ZHitmanAnim* source);

        Glacier::ZANIM m_AnimCollection;
    };
    RE_VERIFY_SIZE(ZHitmanAnim, 0x14);
    RE_VERIFY_OFFSET(ZHitmanAnim, m_AnimCollection, 0x10);
}
