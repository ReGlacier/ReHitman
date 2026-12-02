#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Font/ZFONT.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWinFaces.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace
    {
        UTC4CHAR GetNextChar(const char*& text)
        {
            // VERIFIED WITH PC AT 0x4390C0
            const uint8_t first = static_cast<uint8_t>(*text);
            if (!first)
                return 0;

            uint32_t mask = 0x80;
            uint32_t prefixBits = 1;
            if ((first & 0x80) != 0)
            {
                do
                {
                    mask >>= 1;
                    ++prefixBits;
                }
                while ((first & mask) != 0);
            }
            const uint32_t length = prefixBits > 1 ? prefixBits - 1 : prefixBits;
            uint32_t prefixMask = 0xFE;
            for (uint32_t i = prefixBits; i < 7; ++i)
                prefixMask *= 2;
            UTC4CHAR result = first & ~prefixMask;
            for (uint32_t i = 1; i < length; ++i)
                result = (result << 6) | (static_cast<uint8_t>(text[i]) & 0x3F);
            text += length;
            return result;
        }
    }

    ZCHAROBJ::ZCHAROBJ(const char* psName, ZBaseGeom* pBaseGeom)
        : ZWINOBJ(psName, pBaseGeom),
          m_iLineSpacing(0),
          m_pFont(nullptr),
          m_iTabSize(64),
          m_iMonoSpaceSize(-1),
          m_iSpacingAdd(0)
    {
    }

    ZCHAROBJ::~ZCHAROBJ() = default;
    const RTP::ZPropertyInfo& ZCHAROBJ::GetProperties() const
    {
        return ZCHAROBJ::Info;
    }
    uint32_t ZCHAROBJ::GetObjectId() const
    {
        return ZCHAROBJ::m_Id;
    }
    void ZCHAROBJ::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZCHAROBJ::m_Id;
        mask = ZCHAROBJ::m_Mask;
    }
    ZGEOMCLASSINFO* ZCHAROBJ::GetOldClassInfo() const
    {
        return ZCHAROBJ::m_OldClassInfo;
    }

    void ZCHAROBJ::PostClassInit()
    {
        ZGEOM::PostClassInit();
        if (const char* text = m_szTextPtr)
            SetText(text);
        else if (const char* id = m_szStringId)
            *id == '%' ? SetText(id + 1) : SetTextId("", id);
    }

    bool ZCHAROBJ::CreateGeometry()
    {
        // PC 0x5509D0; retain the null-text guard instead of dereferencing null.
        STextureRef textures[5000];
        RemoveGeometry();
        if (!m_pFont || !m_szTextPtr.c_str())
            return false;

        const char* text = m_szTextPtr;
        uint32_t count = 0;
        for (UTC4CHAR ch = GetNextChar(text); ch; ch = GetNextChar(text))
        {
            if (ch != '\n' && ch != '\r' && ch != ' ' && ch != '\t')
                ++count;
        }
        if (!count)
            return false;

        m_pSprites = g_pRenderDll->m_pPrimControl->AllocSpriteArrayUV(count);
        ZASSERT((reinterpret_cast<uintptr_t>(m_pSprites) & 3u) == 0);
        if (!m_pSprites)
            return false;
        ZASSERT(count < 5000);
        // The native assert must not become a stack overflow when assertions are disabled.
        if (count >= 5000)
            return false;

        m_dwDrawMode = m_pFont->GetDrawMode();
        const SGlyph* space = m_pFont->GetCharInfo(' ');
        text = m_szTextPtr;
        SSpriteArrayElementUV* sprite = m_pSprites;
        uint32_t index = 0;
        uint32_t lineCount = 0;
        int32_t x = 0;
        int32_t y = 0;
        UTC4CHAR previous = 0;
        m_iIconPrim = uint32_t(-1);
        for (UTC4CHAR ch = GetNextChar(text); ch; ch = GetNextChar(text))
        {
            switch (ch)
            {
            case '\t':
                x += m_iTabSize - x % m_iTabSize;
                previous = 0;
                break;
            case '\n':
                AlignFaces(x, lineCount, sprite);
                x = 0;
                lineCount = 0;
                y = m_iLineSpacing + static_cast<int32_t>(static_cast<double>(space->vAdvance[1]) * 1.5 + y);
                previous = 0;
                break;
            case '\r':
                previous = 0;
                break;
            case ' ':
                x += m_iMonoSpaceSize != -1 ? m_iMonoSpaceSize : space->vAdvance[0];
                previous = 0;
                break;
            default:
            {
                ++lineCount;
                if (m_iMonoSpaceSize == -1 && previous)
                    x -= m_pFont->GetKerning(previous, ch);
                previous = ch;
                SGlyph* glyph = m_pFont->GetCharInfo(ch);
                textures[index].lTextureId = glyph->rTexture;
                textures[index].iSprite = static_cast<uint32_t>(sprite - m_pSprites);
                sprite->fScale.x = static_cast<float>(glyph->vSize[0]);
                sprite->fScale.y = static_cast<float>(glyph->vSize[1]);
                const float centerX = static_cast<float>(static_cast<double>(x + glyph->vStart[0]) +
                    static_cast<double>(sprite->fScale.x) * 0.5);
                sprite->p.x = centerX;
                if (m_iMonoSpaceSize != -1)
                    sprite->p.x = static_cast<float>(static_cast<double>(m_iMonoSpaceSize - glyph->vAdvance[0]) * 0.5 + centerX);
                sprite->p.z = 0.0f;
                sprite->p.y = static_cast<float>(-(static_cast<double>(y + glyph->vStart[1]) +
                    static_cast<double>(sprite->fScale.y) * 0.5));
                sprite->u.x = static_cast<float>(glyph->vUV1[0]) * (1.0f / 128.0f);
                sprite->v.x = static_cast<float>(glyph->vUV2[1]) * (1.0f / 128.0f);
                sprite->u.y = static_cast<float>(glyph->vUV2[0]) * (1.0f / 128.0f);
                sprite->v.y = static_cast<float>(glyph->vUV1[1]) * (1.0f / 128.0f);
                if (glyph->bIcon)
                {
                    const uint32_t white = 0xFFFFFFFFu;
                    g_pRenderDll->m_pPrimControl->ColorUTOIU(&sprite->lColor, &white);
                    m_iIconPrim = glyph->rTexture;
                }
                else
                {
                    g_pRenderDll->m_pPrimControl->ColorUTOIU(&sprite->lColor, &m_dwFaceColor);
                }
                ++index;
                ++sprite;
                x += m_iMonoSpaceSize != -1 ? m_iMonoSpaceSize : glyph->vAdvance[0] + m_iSpacingAdd;
                break;
            }
            }
        }

        uint32_t* pIconPrim = m_iIconPrim != uint32_t(-1) ? &m_iIconPrim : nullptr;
        AlignFaces(x, lineCount, sprite);
        ZASSERT(sprite == m_pSprites + count);
        m_iNumSprites = static_cast<uint16_t>(count);
        m_iNumSpriteArrays = static_cast<uint16_t>(CreateWinFaces(textures, m_pSprites, m_pPrims,
            m_pSpriteArrays, m_iNumSprites, m_dwDrawMode, this, pIconPrim));
        RecalcMaxMin();
        m_bModified = true;
        return true;
    }

    void ZCHAROBJ::AlignFaces(int32_t iWidth, uint32_t iCount, SSpriteArrayElementUV* pEnd)
    {
        // VERIFIED WITH PC AT 0x54F330
        if ((m_dwAlignment & 0xF) == 0 || (m_dwAlignment & 1) != 0)
            return;

        if (m_dwAlignment & 4)
            iWidth >>= 1;

        SSpriteArrayElementUV* pSprite = pEnd - iCount;
        for (uint32_t i = 0; i < iCount; ++i)
            pSprite[i].p.x -= static_cast<float>(iWidth);
    }

    void ZCHAROBJ::SetFont(ZFONT* pFont)
    {
        // VERIFIED WITH PC AT 0x553E40
        m_pFont = pFont;
    }

    bool ZCHAROBJ::SetText(const char* pszText, uint32_t dwLength)
    {
        char* text = const_cast<char*>(pszText);
        const char saved = text[dwLength];
        text[dwLength] = 0;
        const bool result = SetText(pszText);
        text[dwLength] = saved;
        return result;
    }

    bool ZCHAROBJ::SetText(const char* pszText)
    {
        // VERIFIED WITH PC AT 0x5515B0
        if (!pszText)
            return false;
        m_szTextPtr = nullptr;
        if (*pszText)
        {
            m_szTextPtr = pszText;
            m_szStringId = nullptr;
            return CreateGeometry();
        }
        RemoveGeometry();
        m_szStringId = nullptr;
        return true;
    }

    bool ZCHAROBJ::SetTextId(const char* szStringTable, const char* szTextId)
    {
        // VERIFIED WITH PC AT 0x54F2F0
        const char* text = szTextId;
        if (szTextId && *szTextId)
            text = g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(szStringTable, szTextId);
        return SetText(text);
    }

    void ZCHAROBJ::Clear()
    {
        SetModified(true);
        m_szTextPtr = nullptr;
        RemoveGeometry();
    }

    int32_t ZCHAROBJ::GetCharPosition(int lIdx)
    {
        const char* text = m_szTextPtr;
        int32_t position = 0;
        UTC4CHAR previous = 0;
        m_pFont->GetCharInfo(' ');
        for (int i = 0; i < lIdx; ++i)
        {
            const UTC4CHAR ch = GetNextChar(text);
            if (!ch)
                break;
            position += m_pFont->GetCharInfo(ch)->vAdvance[0];
            if (previous)
                position -= m_pFont->GetKerning(previous, ch);
            previous = ch == ' ' ? 0 : ch;
        }
        return position;
    }

    void ZCHAROBJ::SetColor(uint32_t lColor)
    {
        const uint32_t color = (lColor & 0xFFFFFF) | (uint32_t(m_dwAmount) << 24);
        if ((color & 0xFFFFFF) == (m_dwFaceColor & 0xFFFFFF))
            return;
        m_dwFaceColor = color;
        m_bAnimateAlpha = false;
        for (uint32_t i = 0; m_pSpriteArrays && i < m_iNumSpriteArrays; ++i)
        {
            if (m_pPrims[i] == m_iIconPrim)
                continue;
            for (uint32_t j = 0; j < m_pSpriteArrays[i].lNumSprites; ++j)
                g_pRenderDll->m_pPrimControl->ColorUTOIU(&m_pSpriteArrays[i].pSpritesUV[j].lColor, &m_dwFaceColor);
        }
    }

    void ZCHAROBJ::SetAlpha(uint8_t lAlpha)
    {
        SetDrawMode(lAlpha == 0xFF ? m_dwDrawMode & ~1u : m_dwDrawMode | 1u, -1);
        m_dwFaceColor = (m_dwFaceColor & 0xFFFFFF) | (uint32_t(lAlpha) << 24);
        m_dwAmount = lAlpha;
        for (uint32_t i = 0; m_pSpriteArrays && i < m_iNumSpriteArrays; ++i)
        {
            uint32_t color = m_pPrims[i] == m_iIconPrim ? (uint32_t(lAlpha) << 24) | 0xFFFFFF : m_dwFaceColor;
            for (uint32_t j = 0; j < m_pSpriteArrays[i].lNumSprites; ++j)
                g_pRenderDll->m_pPrimControl->ColorUTOIU(&m_pSpriteArrays[i].pSpritesUV[j].lColor, &color);
        }
    }

    void ZCHAROBJ::SetLineSpacing(int8_t spacing)
    {
        m_iLineSpacing = spacing;
    }
    void ZCHAROBJ::SetTabSize(int8_t size)
    {
        m_iTabSize = size;
    }
    int32_t ZCHAROBJ::GetTabSize(int8_t) const
    {
        return m_iTabSize;
    }
    void ZCHAROBJ::SetMonoSpace(int8_t size)
    {
        m_iMonoSpaceSize = size;
    }
    const char* ZCHAROBJ::GetText() const
    {
        return m_szTextPtr;
    }
    ZFONT* ZCHAROBJ::GetFont() const
    {
        return m_pFont;
    }
    void ZCHAROBJ::SetSpacingAdd(int8_t spacing)
    {
        m_iSpacingAdd = spacing;
    }
    void ZCHAROBJ::GetFontRef(ZGEOMREF&)
    {
        ZASSERT(false);
    }
    void ZCHAROBJ::SetFontRef(const ZGEOMREF& font)
    {
        SetFont(geom_cast<ZFONT>(ZGEOM::RefToPtr(font.m_Value)));
    }
    void ZCHAROBJ::GetColor(float (&)[3])
    {
        ZASSERT(false);
    }
    void ZCHAROBJ::SetColor(const float (&color)[3])
    {
        SetColor((uint32_t(color[0]) << 16) | (uint32_t(color[1]) << 8) | uint32_t(color[2]));
    }

#pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZVirtualProperty<float[3]> CharColor{
            .m_Node = {.m_Next = nullptr, .m_Name = "Color", .m_Filter = 1},
            .m_VirtualTable = VirtualTable_VP__12,
            .m_Get = &ZCHAROBJ::GetColor,
            .m_Set = &ZCHAROBJ::SetColor};
        static RTP::ZVirtualProperty<ZGEOMREF> Font{
            .m_Node = {.m_Next = CharColor, .m_Name = "Font", .m_Filter = 1},
            .m_VirtualTable = VirtualTable_VP__5,
            .m_Get = &ZCHAROBJ::GetFontRef,
            .m_Set = &ZCHAROBJ::SetFontRef};
        static RTP::ZDataProperty<char> SpacingAdd{
            .m_Node = {.m_Next = Font, .m_Name = "m_iSpacingAdd", .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__123,
            .m_Offset = reinterpret_cast<char*>(CLASS_PROPERTY(ZCHAROBJ, m_iSpacingAdd))};
        static RTP::ZDataProperty<char> MonoSpaceSize{
            .m_Node = {.m_Next = SpacingAdd, .m_Name = "m_iMonoSpaceSize", .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__123,
            .m_Offset = reinterpret_cast<char*>(CLASS_PROPERTY(ZCHAROBJ, m_iMonoSpaceSize))};
        static RTP::ZDataProperty<char> TabSize{
            .m_Node = {.m_Next = MonoSpaceSize, .m_Name = "m_iTabSize", .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__123,
            .m_Offset = reinterpret_cast<char*>(CLASS_PROPERTY(ZCHAROBJ, m_iTabSize))};
        static RTP::ZDataProperty<ZRTString> StringId{
            .m_Node = {.m_Next = TabSize, .m_Name = "m_szStringId", .m_Filter = 3},
            .m_VirtualTable = VirtualTable_DP__16,
            .m_Offset = CLASS_PROPERTY(ZCHAROBJ, m_szStringId)};
        static RTP::ZDataProperty<ZRTString> Text{
            .m_Node = {.m_Next = StringId, .m_Name = "m_szTextPtr", .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__16,
            .m_Offset = CLASS_PROPERTY(ZCHAROBJ, m_szTextPtr)};
        static RTP::ZDataProperty<char> LineSpacing{
            .m_Node = {.m_Next = Text, .m_Name = "m_iLineSpacing", .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__123,
            .m_Offset = reinterpret_cast<char*>(CLASS_PROPERTY(ZCHAROBJ, m_iLineSpacing))};
    }
    DECLARE_GEOM_CLASS_IMPL(ZCHAROBJ, ZWINOBJ, 0x009A2838, "ZCHAROBJ", 0x0077CF84, cProperties::LineSpacing, 0x0080E5D0, 0x009A27C4, 0x009A27C8);
#pragma endregion
}
