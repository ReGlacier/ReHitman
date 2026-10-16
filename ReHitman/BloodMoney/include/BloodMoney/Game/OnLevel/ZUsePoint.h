#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/Geom/ZSTDOBJ.h>


namespace Hitman
{
    class ZUsePoint : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZUsePoint, 0x200445u);

        ZUsePoint(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        ~ZUsePoint() override;

        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CopyData(const Glacier::ZGEOM* pSource) override;

        static uint32_t GetClassId();
        void Relocate();

        // data
        float m_fProbability;
        bool m_bLocked;
        RE_ADD_PADDING(3);
        Glacier::ZREF m_rRelocBox;
        Glacier::ZGEOM* m_pRelocBox;
    };
    RE_VERIFY_SIZE(ZUsePoint, 0x20);
    RE_VERIFY_OFFSET(ZUsePoint, m_fProbability, 0x10);
    RE_VERIFY_OFFSET(ZUsePoint, m_bLocked, 0x14);
    RE_VERIFY_OFFSET(ZUsePoint, m_rRelocBox, 0x18);
    RE_VERIFY_OFFSET(ZUsePoint, m_pRelocBox, 0x1C);
}