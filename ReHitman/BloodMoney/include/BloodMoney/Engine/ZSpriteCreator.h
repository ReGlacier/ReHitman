#pragma once

#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Geom/ZSTDOBJ.h>

namespace Hitman
{
    class ZSpriteCreator : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZSpriteCreator, 0x200453u);

        ZSpriteCreator(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZSpriteCreator() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        bool RequestCustomDraw() override;
        void ClassInit() override;
        void CopyData(const Glacier::ZGEOM* source) override;

        const ZOSD::SSpriteResource* GetSpriteResources() const;

        uint32_t m_aSpriteTextures[128];
        ZOSD::SSpriteResource m_aSpriteResources[17];
    };

    RE_VERIFY_OFFSET(ZSpriteCreator, m_aSpriteTextures, 0x10);
    RE_VERIFY_OFFSET(ZSpriteCreator, m_aSpriteResources, 0x210);
    RE_VERIFY_SIZE(ZSpriteCreator, 0x2DC);
}
