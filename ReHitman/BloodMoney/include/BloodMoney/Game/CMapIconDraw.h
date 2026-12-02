#pragma once

#include <BloodMoney/Game/SIconBase.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementRaw.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/ZStackArray.h>

#include <cstdint>

// Windows RPC defines small as char; keep the public enum usable in includers too.
#ifdef small
#   undef small
#endif

namespace Glacier
{
    class ZCHAROBJ;
    class ZCameraSpace;
    class ZDrawBuffer;
}

namespace Hitman
{
    enum EAnimMode
    {
        none = 0,
        scale = 1,
        jump = 2,
        alpha = 4,
        saturation = 8,
        big = 16,
        small = 32
    };

    struct SIconDef
    {
        int16_t u;
        int16_t v;
        int16_t w;
        int16_t h;
        uint32_t iColor;
        EAnimMode eAnimMode;
        bool bRotate;
        uint8_t iMaxDifficulty;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(SIconDef, 0x14);

    struct SMapText : public SIconBase
    {
        char szText[128];
        uint32_t iColor;
        EAnimMode eAnimMode;
        float fSize;
        int8_t iAlignment;
        bool bRotate;
        RE_ADD_PADDING(2);

        bool operator==(const SMapText& other) const;
    };
    RE_VERIFY_SIZE(SMapText, 0x98);

    struct SIconInstance : public ::Hitman::SIconBase
    {
        uint32_t iIconIndex;
    };
    RE_VERIFY_SIZE(SIconInstance, 0xC);
    RE_VERIFY_OFFSET(SIconBase, bVisible, 0x4);
    RE_VERIFY_OFFSET(SIconInstance, iIconIndex, 0x8);

    class CMapIconDraw : public Glacier::ZSTDOBJ
    {
    public:
        struct SMatPos
        {
            Glacier::ZVector3 vPos;
            Glacier::ZMat3x3 mPos;
        };
        RE_VERIFY_SIZE(SMatPos, 0x30);

        struct SIconInfo
        {
            uint32_t m_iIcon;
            Glacier::ZREF m_rBaseGeom;
            SMatPos m_sLastPos;

            bool operator==(const SIconInfo& other) const;
        };
        RE_VERIFY_SIZE(SIconInfo, 0x38);

        DECLARE_GEOM_CLASS(CMapIconDraw, 0x200441u);

        CMapIconDraw(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        ~CMapIconDraw() override = default;

        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CalcCenSize() override;
        bool WantDrawBufferControl() const override;
        bool DrawBufferViewUpdate(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace) override;
        void ClassInit() override;

        virtual void Draw(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace);

        static const Glacier::RTP::ZPropertyInfo& Properties();
        static uint32_t GetClassId();
        static void GetClassIdAndMask(uint32_t& id, uint32_t& mask);

        void SetScale(float scale);
        SIconInfo* AddIcon(uint32_t iconIndex, uint32_t baseGeomRef);
        void AddText(const SMapText* text);
        void Clear();
        void GetTextObjects(Glacier::REFTAB32& textObjects);
        void SetTextObjects(const Glacier::REFTAB32& textObjects);
        void SetTextObjects(const Glacier::REFTAB32* textObjects);

    private:
        void CreateUV(Glacier::SSpriteArrayElementRaw* sprite, const float* direction, uint32_t iconIndex);
        void AllocIconSprites();
        double GetAnimTime(double period, float multiplier, double offset) const;
        void CalcAnimValues(EAnimMode animMode, float* scale, float* jumpOffset, uint32_t* color) const;
        void DrawIcons(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace);
        void DrawText(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace);

    public:
        Glacier::ZStackArray<256, SIconInfo> m_Icons;
        Glacier::ZStackArray<32, SMapText> m_Texts;
        Glacier::ZStackArray<32, Glacier::ZCHAROBJ*> m_TextObjects;
        uint32_t* m_pPrims;
        Glacier::SSpriteArray* m_pSpriteArrays;
        Glacier::SSpriteArrayElementRaw* m_pSprites;
        float m_fScale;
    };

    RE_VERIFY_OFFSET(CMapIconDraw, m_Icons, 0x10);
    RE_VERIFY_OFFSET(CMapIconDraw, m_Texts, 0x3814);
    RE_VERIFY_OFFSET(CMapIconDraw, m_TextObjects, 0x4B18);
    RE_VERIFY_OFFSET(CMapIconDraw, m_pPrims, 0x4B9C);
    RE_VERIFY_OFFSET(CMapIconDraw, m_pSpriteArrays, 0x4BA0);
    RE_VERIFY_OFFSET(CMapIconDraw, m_pSprites, 0x4BA4);
    RE_VERIFY_OFFSET(CMapIconDraw, m_fScale, 0x4BA8);
    RE_VERIFY_SIZE(CMapIconDraw, 0x4BAC);
}
