#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZExtCharObj.h>
#include <Glacier/GUI/Font/ZFONT.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <cstring>

#ifdef GetCharWidth
#undef GetCharWidth
#endif


namespace Glacier
{
    namespace
    {
        unsigned int GetLineChar(const char*& text)
        {
            const uint8_t first = static_cast<uint8_t>(*text++);
            if (first < 0x80)
                return first;

            const uint8_t second = static_cast<uint8_t>(*text++);
            if ((first & 0xE0) == 0xC0)
                return ((first & 0x1F) << 6) | (second & 0x3F);

            const uint8_t third = static_cast<uint8_t>(*text++);
            if ((first & 0xF0) == 0xE0)
                return ((first & 0x0F) << 12) | ((second & 0x3F) << 6) | (third & 0x3F);

            const uint8_t fourth = static_cast<uint8_t>(*text++);
            return ((first & 7) << 18) | ((second & 0x3F) << 12) | ((third & 0x3F) << 6) | (fourth & 0x3F);
        }

    }

    ZLINEOBJ::ZLINEOBJ(const char* psName, ZBaseGeom* pBaseGeom)
        : ZCHAROBJ(psName, pBaseGeom)
        , m_szText(nullptr)
        , m_iWidth(0)
        , m_iNumberOfLines(0)
    {
    }

    ZLINEOBJ::~ZLINEOBJ()
    {
        ZUniMemory::Free(m_szText);
    }

    const RTP::ZPropertyInfo& ZLINEOBJ::GetProperties() const { return Info; }
    uint32_t ZLINEOBJ::GetObjectId() const { return m_Id; }
    void ZLINEOBJ::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    ZGEOMCLASSINFO* ZLINEOBJ::GetOldClassInfo() const { return m_OldClassInfo; }

    bool ZLINEOBJ::SetText(const char* text)
    {
        ZUniMemory::Free(m_szText);
        m_szText = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(std::strlen(text) + 1)));
        std::strcpy(m_szText, text);
        return Wrap();
    }

    void ZLINEOBJ::Clear()
    {
        ZCHAROBJ::Clear();
        ZUniMemory::Free(m_szText);
        m_szText = nullptr;
    }

    bool ZLINEOBJ::Wrap()
    {
        m_iNumberOfLines = 0;
        if (!m_iWidth || !m_szText)
            return ZCHAROBJ::SetText("");

        int rWindows = 0;
        g_pEngineData->GetSceneCom()->GetVal("rWindows", &rWindows);
        const auto* pWindows = static_cast<ZWINDOWS*>(ZGEOM::RefToPtr(rWindows));
        const int width = static_cast<int>(m_iWidth * (pWindows ? pWindows->m_fBgScale : 1.0f));

        MYSTR formatted;
        const char* line = m_szText;
        m_iNumberOfLines = 1;

        while (*line)
        {
            const char* cursor = line;
            const char* lastSeparator = nullptr;
            int charsSinceSeparator = 0;
            int remaining = width;
            bool lineFinished = false;

            while (*cursor)
            {
                const char* charStart = cursor;
                const unsigned int character = GetLineChar(cursor);
                if (character == '\n' || character == '\r')
                {
                    const int lineLength = static_cast<int>(charStart - line);
                    char* chunk = static_cast<char*>(ZUniMemory::Allocate(lineLength + 1));
                    std::memcpy(chunk, line, lineLength);
                    chunk[lineLength] = '\0';
                    formatted += MYSTR(chunk);
                    ZUniMemory::Free(chunk);
                    formatted += MYSTR("\n");
                    ++m_iNumberOfLines;

                    line = cursor;
                    if (character == '\r' && *line == '\n')
                        ++line;
                    lineFinished = true;
                    break;
                }

                SGlyph* glyph = m_pFont->GetCharInfo(character);
                const int charWidth = glyph ? glyph->vAdvance[0] : 0;
                if (remaining - charWidth < 0)
                {
                    const bool breakAtSeparator = lastSeparator && charsSinceSeparator <= 25;
                    const char* lineEnd = breakAtSeparator ? lastSeparator : charStart;
                    const char* nextLine = breakAtSeparator ? lastSeparator + 1 : charStart;

                    if (lineEnd == line)
                    {
                        lineEnd = cursor;
                        nextLine = cursor;
                    }

                    const int lineLength = static_cast<int>(lineEnd - line);
                    char* chunk = static_cast<char*>(ZUniMemory::Allocate(lineLength + 1));
                    std::memcpy(chunk, line, lineLength);
                    chunk[lineLength] = '\0';
                    formatted += MYSTR(chunk);
                    ZUniMemory::Free(chunk);
                    formatted += MYSTR("\n");
                    ++m_iNumberOfLines;

                    line = nextLine;
                    lineFinished = true;
                    break;
                }

                remaining -= charWidth;
                if (character == ' ' || character == '\t')
                {
                    lastSeparator = charStart;
                    charsSinceSeparator = 0;
                }
                else
                {
                    ++charsSinceSeparator;
                }
            }

            if (lineFinished)
                continue;

            formatted += MYSTR(line);
            break;
        }

        return ZCHAROBJ::SetText(static_cast<const char*>(formatted));
    }
    int ZLINEOBJ::GetCharWidth(const char** text)
    {
        return m_pFont->GetCharInfo(GetLineChar(*text))->vAdvance[0];
    }
    int ZLINEOBJ::GetStringWidth(const char* text, int length)
    {
        int width = 0;
        while (*text && length--)
            width += GetCharWidth(&text);
        return width;
    }
    void ZLINEOBJ::SetWidth(int width) { m_iWidth = width; if (m_szText) Wrap(); }
    float ZLINEOBJ::GetWidth() { return static_cast<float>(m_iWidth); }

    int32_t ZLINEOBJ::GetLineHeight()
    {
        return static_cast<int32_t>(m_pFont->GetCharInfo(' ')->vAdvance[1] * 1.5f) + m_iLineSpacing;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZDataProperty<int> Width
        {
            .m_Node = { .m_Next = nullptr, .m_Name = "m_iWidth", .m_Filter = 1 },
            .m_VirtualTable = VirtualTable_DP__7,
            .m_Offset = CLASS_PROPERTY(ZLINEOBJ, m_iWidth)
        };
    }

    STATIC_CLASS_VAR_IMPL(ZLINEOBJ, const char*, FactoryName, 0x0077E7E0, "ZLINEOBJ");
    STATIC_CLASS_VAR_IMPL(ZLINEOBJ, RTP::ZPropertyInfo, Info, 0x008121D8, (RTP::ZPropertyInfo {
        .First = cProperties::Width,
        .Super = &ZExtCharObj::Info,
        .Name = ZLINEOBJ::FactoryName
    }));
    DECLARE_ID_AND_MASK_IMPL(ZLINEOBJ, 0x009A2B98, 0x009A2B9C);
    REGISTER_GLACIER_GEOM_CLASS(ZLINEOBJ, ZCHAROBJ, ZLINEOBJ::m_TypeId, 0x009A2BE8);
#   pragma endregion
}
