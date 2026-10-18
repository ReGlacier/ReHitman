#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Glacier
{
    struct SSpriteArray;
    struct SSpriteArrayElementRaw;
}

namespace Hitman
{
    class ZLaserAim : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZLaserAim, 0x100462u);
        ZLaserAim(const char* name, Glacier::ZBaseGeom* base);
        ~ZLaserAim() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        bool WantDrawBufferControl() const override;
        bool DrawBufferViewUpdate(Glacier::ZDrawBuffer* buffer, Glacier::ZCameraSpace* camera) override;

        bool GetHitPosition(Glacier::ZVector3& position, uint32_t index) const; // PC 0x651D60
        void AddLine(const Glacier::ZVector3& from, const Glacier::ZVector3& to); // PC 0x652220

        struct SLine { Glacier::ZVector3 From; Glacier::ZVector3 To; };
        bool m_bBlocked;
        RE_ADD_PADDING(3);
        uint32_t m_lSpritePrimitive;
        Glacier::SSpriteArray* m_pSprites;
        Glacier::SSpriteArrayElementRaw* m_pElements;
        Glacier::ZVector3 m_HitPositions[4];
        Glacier::ZREF m_rCrowd;
        Glacier::ZStackArray<4, SLine> m_Lines;
    };
    RE_VERIFY_SIZE(ZLaserAim, 0xB8);
    RE_VERIFY_OFFSET(ZLaserAim, m_bBlocked, 0x10);
    RE_VERIFY_OFFSET(ZLaserAim, m_HitPositions, 0x20);
    RE_VERIFY_OFFSET(ZLaserAim, m_Lines, 0x54);
}
