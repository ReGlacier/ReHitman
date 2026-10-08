#include <BloodMoney/Game/CMapIconDraw.h>

#include <Glacier/Camera/ZCameraSpace.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/Render/Material/ZRenderMaterialBuffer.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace
    {
        constexpr uint32_t kIconCount = 30;
        constexpr uint32_t kMaxIcons = 256;
        constexpr uint32_t kMaxTexts = 32;

        const SIconDef g_IconDefs[kIconCount] = {
            {1, 0, 31, 31, 0xFFFFFFFFu, none, false, 3},
            {32, 0, 31, 31, 0xFFFFFFFFu, none, false, 3},
            {32, 128, 47, 47, 0xFF905000u, scale, false, 2},
            {96, 0, 31, 31, 0xFF21537Eu, none, false, 2},
            {128, 0, 31, 31, 0xFF535353u, jump, false, 3},
            {80, 72, 47, 47, 0xFFFFFFFFu, none, true, 3},
            {64, 32, 63, 31, 0xFFFFFFFFu, big, false, 0},
            {64, 64, 63, -31, 0xFFFFFFFFu, big, false, 0},
            {160, 0, 63, 31, 0xFF5060FFu, none, false, 4},
            {63, 175, 63, 31, 0xFFF2EDABu, small, false, 4},
            {144, 48, 63, 63, 0xFF215321u, none, true, 4},
            {144, 48, 63, 63, 0xFF5B3D01u, small, true, 2},
            {144, 48, 63, 63, 0xFF1A2018u, small, true, 3},
            {144, 48, 63, 63, 0xFF5E1003u, static_cast<EAnimMode>(scale | small), true, 4},
            {224, 0, 31, 31, 0xFFFF0000u, none, false, 0},
            {0, 96, 31, 31, 0xFF5B3D01u, small, true, 3},
            {144, 128, 63, 63, 0xFF5B3D01u, small, false, 2},
            {144, 128, 63, 63, 0xFF1A2018u, small, false, 3},
            {144, 128, 63, 63, 0xFF5E1003u, small, false, 4},
            {0, 96, 31, 31, 0xFF5B3D01u, small, false, 3},
            {144, 48, 63, 63, 0xFF1515F5u, small, true, 2},
            {144, 128, 63, 63, 0xFF1515F5u, small, true, 2},
            {0, 189, 64, 35, 0xFFFFFFFFu, big, false, 3},
            {144, 48, 63, 63, 0xFFB8B8B8u, small, true, 4},
            {224, 48, 31, 31, 0xFFB8B8B8u, small, true, 4},
            {96, 32, 32, 31, 0xFF606060u, small, false, 3},
            {63, 175, 63, 31, 0xFFF2EDABu, small, false, 4},
            {223, 63, 31, 31, 0xFFCCC10Fu, small, false, 3},
            {144, 48, 63, 63, 0xFF3A200Eu, static_cast<EAnimMode>(scale | small), true, 4},
            {144, 128, 63, 63, 0xFF3A200Eu, small, false, 2}
        };

        void Normalize(float* vector)
        {
            Glacier::vnorm(vector);
        }

        void BlendRotation(Glacier::ZMat3x3& result, const Glacier::ZMat3x3& from,
            const Glacier::ZMat3x3& to, float amount)
        {
            if (amount < 0.00012207031f)
            {
                result = from.data;
                return;
            }

            if (amount > 0.99987793f)
            {
                result = to.data;
                return;
            }

            for (uint32_t i = 0; i < 6; ++i)
                result.data[i] = from.data[i] + (to.data[i] - from.data[i]) * amount;

            Normalize(&result.data[0]);
            Normalize(&result.data[3]);
            Glacier::vcross(&result.data[6], &result.data[3], &result.data[0]);
            Normalize(&result.data[6]);
            Glacier::vcross(&result.data[3], &result.data[0], &result.data[6]);
        }
    }

    bool SMapText::operator==(const SMapText& other) const
    {
        return std::memcmp(this, &other, sizeof(*this)) == 0;
    }

    bool CMapIconDraw::SIconInfo::operator==(const SIconInfo& other) const
    {
        return m_iIcon == other.m_iIcon && m_rBaseGeom == other.m_rBaseGeom;
    }

    CMapIconDraw::CMapIconDraw(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : Glacier::ZSTDOBJ(psName, pBaseGeom)
    {
        for (uint32_t i = 0; i < kMaxTexts; ++i)
            std::memset(m_Texts.m_Array[i].szText, 0, sizeof(m_Texts.m_Array[i].szText));

        Glacier::CCom* pSceneCom = Glacier::g_pEngineData->GetSceneCom();
        pSceneCom->SetVal("rmapicondraw", GetRef(), Glacier::CCOM_TYPE_REF);
    }

    const Glacier::RTP::ZPropertyInfo& CMapIconDraw::GetProperties() const
    {
        return Info;
    }

    const Glacier::RTP::ZPropertyInfo& CMapIconDraw::Properties()
    {
        return Info;
    }

    uint32_t CMapIconDraw::GetObjectId() const
    {
        return m_Id;
    }

    void CMapIconDraw::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    uint32_t CMapIconDraw::GetClassId()
    {
        return m_Id;
    }

    void CMapIconDraw::GetClassIdAndMask(uint32_t& id, uint32_t& mask)
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* CMapIconDraw::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    void CMapIconDraw::CreateUV(Glacier::SSpriteArrayElementRaw* sprite, const float* direction,
        uint32_t iconIndex)
    {
        ZASSERT(sprite);
        ZASSERT(direction);
        ZASSERT(iconIndex < kIconCount);

        const SIconDef& icon = g_IconDefs[iconIndex];
        float flatDirection[3] = {direction[0], 0.0f, direction[2]};
        Normalize(flatDirection);

        float rotation[9];
        Glacier::createmat(rotation, flatDirection, nullptr);
        const float rotation2D[4] = {rotation[6], rotation[8], rotation[0], rotation[2]};

        const float halfWidth = static_cast<float>(icon.w) * (1.0f / 512.0f);
        const float halfHeight = static_cast<float>(icon.h) * (1.0f / 512.0f);
        const float center[2] = {
            static_cast<float>(icon.u) * (1.0f / 256.0f),
            static_cast<float>(icon.v) * (1.0f / 256.0f)};
        float corners[4][2] = {
            {-halfWidth, halfHeight},
            {halfWidth, halfHeight},
            {halfWidth, -halfHeight},
            {-halfWidth, -halfHeight}};

        for (uint32_t i = 0; i < 4; ++i)
        {
            const float x = corners[i][0];
            const float y = corners[i][1];
            sprite->uv[i * 2] = x * rotation2D[0] + y * rotation2D[2] + center[0];
            sprite->uv[i * 2 + 1] = x * rotation2D[1] + y * rotation2D[3] + center[1];
        }
    }

    void CMapIconDraw::AllocIconSprites()
    {
        Glacier::ZPrimControlBase* pPrimControl = Glacier::g_pRenderDll->m_pPrimControl;
        m_pPrims = pPrimControl->AllocPrimList(kIconCount);

        const uint32_t materialId = pPrimControl->GetMaterialIdFromPrim(m_baseGeom->m_lPrim, 0);
        const uint32_t textureId = Glacier::g_pRenderDll->m_pMaterialBuffer->GetTextureFromMaterial(
            materialId, "mapDiffuse");

        for (uint32_t i = 0; i < kIconCount; ++i)
        {
            m_pPrims[i] = pPrimControl->CreateSpriteArray(
                textureId, 0x160012u, Glacier::SPRITETYPE_ARRAY_RAW, false);
        }

        m_pSpriteArrays = pPrimControl->AllocSpriteArrays(kIconCount);
        m_pSprites = static_cast<Glacier::SSpriteArrayElementRaw*>(
            pPrimControl->AllocSprites(sizeof(Glacier::SSpriteArrayElementRaw) * kMaxIcons));
    }

    float CMapIconDraw::GetAnimTime(float period, float multiplier, float offset) const
    {
        const float time = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
        return std::sin(std::fmod(time, period) * multiplier) + offset;
    }

    void CMapIconDraw::CalcAnimValues(EAnimMode animMode, float* iconScale, float* jumpOffset,
        uint32_t* color) const
    {
        const uint32_t mode = static_cast<uint32_t>(animMode);

        if ((mode & scale) != 0)
            *iconScale *= GetAnimTime(0.6000000238418579f, 10.471975f, 1.0f) * 0.25f + 0.75f;
        if ((mode & big) != 0)
            *iconScale *= 1.5f;
        if ((mode & small) != 0)
            *iconScale *= 0.75f;
        if ((mode & jump) != 0)
            *jumpOffset += GetAnimTime(0.699999988079071f, 8.9759798f, 1.0f) * (m_fScale * 10.0f) * 0.5f;
        if ((mode & alpha) != 0)
        {
            const uint8_t animatedAlpha = static_cast<uint8_t>(
                GetAnimTime(1.0f, 6.2831855f, 1.0f) * 115.0f + 25.0f);
            *color = (*color & 0x00FFFFFFu) | (static_cast<uint32_t>(animatedAlpha) << 24);
        }
        if ((mode & saturation) != 0)
        {
            const float amount = GetAnimTime(2.099999904632568f, 2.9919932f, 1.0f) * 0.5f;
            const uint8_t red = static_cast<uint8_t>(*color);
            const uint8_t green = static_cast<uint8_t>(*color >> 8);
            const uint8_t blue = static_cast<uint8_t>(*color >> 16);
            *color += static_cast<uint32_t>(static_cast<uint8_t>((255u - red) * amount));
            *color += static_cast<uint32_t>(static_cast<uint8_t>((255u - green) * amount)) << 8;
            *color += static_cast<uint32_t>(static_cast<uint8_t>((255u - blue) * amount)) << 16;
        }
    }

    void CMapIconDraw::DrawIcons(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace)
    {
        uint32_t iconCounts[kIconCount] = {};
        for (uint32_t i = 0; i < m_Icons.Count(); ++i)
        {
            ZASSERT(m_Icons.m_Array[i].m_iIcon < kIconCount);
            ++iconCounts[m_Icons.m_Array[i].m_iIcon];
        }

        ZASSERT(m_pSprites);
        Glacier::SSpriteArrayElementRaw* pSprite = m_pSprites;

        for (uint32_t iconIndex = 0; iconIndex < kIconCount; ++iconIndex)
        {
            if (iconCounts[iconIndex] == 0)
                continue;

            const SIconDef& iconDef = g_IconDefs[iconIndex];
            Glacier::SSpriteArray& spriteArray = m_pSpriteArrays[iconIndex];
            spriteArray.pSpritesRaw = pSprite;
            spriteArray.lNumSprites = 0;

            float iconScale = m_fScale * 40.0f;
            float jumpOffset = 0.0f;
            uint32_t color = iconDef.iColor;
            CalcAnimValues(iconDef.eAnimMode, &iconScale, &jumpOffset, &color);
            Glacier::g_pRenderDll->m_pPrimControl->ColorUTOIU(&color, &color);

            Glacier::ZMat3x3 drawMatrix;
            drawMatrix.Reset();
            Glacier::ZVector3 drawPosition;
            drawPosition.Reset();

            for (uint32_t i = 0; i < m_Icons.Count(); ++i)
            {
                SIconInfo& icon = m_Icons.m_Array[i];
                if (icon.m_iIcon != iconIndex)
                    continue;

                Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(icon.m_rBaseGeom);
                ZASSERT(pGeom);

                Glacier::ZMat3x3 rootMatrix;
                Glacier::ZVector3 rootPosition;
                if (iconDef.bRotate)
                {
                    pGeom->GetRootTM(rootMatrix, rootPosition);
                    BlendRotation(icon.m_sLastPos.mPos, icon.m_sLastPos.mPos, rootMatrix,
                        Glacier::g_pSysInterface->DeltaFrameTime * 2.0f);
                    drawMatrix = icon.m_sLastPos.mPos.data;
                    Glacier::vneg(&drawMatrix.data[6]);
                    Glacier::vneg(&drawMatrix.data[0]);
                }
                else
                {
                    rootPosition.Reset();
                    pGeom->GetRootPoint(rootPosition);
                    rootMatrix.Reset();
                    icon.m_sLastPos.mPos.data[0] = rootMatrix.data[0];
                    icon.m_sLastPos.mPos.data[1] = rootMatrix.data[1];
                    icon.m_sLastPos.mPos.data[2] = rootMatrix.data[2];
                    drawMatrix = rootMatrix.data;
                }

                const float positionAmount = Glacier::g_pSysInterface->DeltaFrameTime * 2.0f;
                icon.m_sLastPos.vPos.x += (rootPosition.x - icon.m_sLastPos.vPos.x) * positionAmount;
                icon.m_sLastPos.vPos.y += (rootPosition.y - icon.m_sLastPos.vPos.y) * positionAmount;
                icon.m_sLastPos.vPos.z += (rootPosition.z - icon.m_sLastPos.vPos.z) * positionAmount;
                Glacier::ZVector3 position = icon.m_sLastPos.vPos;

                CreateUV(pSprite, drawMatrix.data, iconIndex);
                pSprite->vertex[0] = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
                pSprite->vertex[1] = Glacier::ZVector3(1.0f, 0.0f, 0.0f);
                pSprite->vertex[2] = Glacier::ZVector3(1.0f, 1.0f, 0.0f);
                pSprite->vertex[3] = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
                pSprite->fScale.x = iconScale;
                pSprite->fScale.y = std::fabs(static_cast<float>(iconDef.h)) * iconScale /
                    static_cast<float>(iconDef.w);

                position.x -= iconScale * 0.5f;
                position.z += jumpOffset - iconScale * 0.5f;
                pCameraSpace->TransformInversMatPos(&drawMatrix, &position);

                Glacier::ZVector2 projectedPosition;
                pCameraSpace->Proj2D(&projectedPosition, &position);
                if (std::fabs(projectedPosition.x) <= 0.60000002f &&
                    std::fabs(projectedPosition.y) <= 0.60000002f)
                {
                    pSprite->p = position;
                    pSprite->lColor[0] = color;
                    pSprite->lColor[1] = color;
                    pSprite->lColor[2] = color;
                    pSprite->lColor[3] = color;
                    ++spriteArray.lNumSprites;
                    ++pSprite;
                }
            }

            if (spriteArray.lNumSprites != 0)
            {
                pDrawBuffer->DrawSpriteArray(
                    m_pPrims[iconIndex], &spriteArray, drawMatrix.data, drawPosition.Get(), 8, true, 0);
            }
        }
    }

    void CMapIconDraw::DrawText(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace)
    {
        Glacier::ZVector3 center;
        center.Reset();

        for (uint32_t i = 0; i < m_Texts.Count(); ++i)
        {
            ZASSERT(i < m_TextObjects.Count());
            Glacier::ZCHAROBJ* pTextObject = m_TextObjects.m_Array[i];
            ZASSERT(pTextObject);

            SMapText& text = m_Texts.m_Array[i];
            Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(text.rGeomObj);
            ZASSERT(pGeom);

            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            if (text.bRotate)
                pGeom->GetRootTM(matrix, position);
            else
            {
                position.Reset();
                pGeom->GetRootPoint(position);
                matrix.Reset();
            }

            float textScale = text.fSize * m_fScale;
            float jumpOffset = 0.0f;
            uint32_t color = text.iColor | 0xFF000000u;
            const Glacier::ZVector3& textSize = pTextObject->m_baseGeom->m_vSize;

            switch (text.iAlignment)
            {
            case 0:
                position.x -= textScale * textSize.x;
                break;
            case 2:
                position.x -= textScale * textSize.x * 2.0f;
                break;
            case 3:
                position.y += textScale * textSize.y;
                break;
            case 4:
                position.y -= textScale * textSize.y;
                break;
            case 5:
                position.x += 32.0f;
                break;
            default:
                break;
            }

            CalcAnimValues(text.eAnimMode, &textScale, &jumpOffset, &color);
            position.z += jumpOffset;
            pCameraSpace->TransformInversMatPos(&matrix, &position);

            matrix.Reset();
            for (float& value : matrix.data)
                value *= textScale;

            pTextObject->Glacier::ZWINOBJ::SetColor(color, true);
            pTextObject->DrawRaw(pDrawBuffer, matrix, position, center, 10000.0f);
        }
    }

    void CMapIconDraw::Draw(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace)
    {
        DrawIcons(pDrawBuffer, pCameraSpace);
        DrawText(pDrawBuffer, pCameraSpace);
    }

    bool CMapIconDraw::WantDrawBufferControl() const
    {
        return true;
    }

    bool CMapIconDraw::DrawBufferViewUpdate(Glacier::ZDrawBuffer* pDrawBuffer,
        Glacier::ZCameraSpace* pCameraSpace)
    {
        Draw(pDrawBuffer, pCameraSpace);
        return false;
    }

    void CMapIconDraw::ClassInit()
    {
        Glacier::ZSTDOBJ::ClassInit();
        Glacier::ZMat3x3 matrix;
        matrix.Reset();
        Glacier::ZVector3 position;
        position.Reset();
        SetRootTM(matrix, position);
        AllocIconSprites();
    }

    void CMapIconDraw::CalcCenSize()
    {
        Glacier::ZVector3 center;
        center.Reset();
        SetCen(center);

        Glacier::ZVector3 size(30000.0f, 30000.0f, 30000.0f);
        SetSize(size);
        SetRadius(std::sqrt(size.x * size.x + size.y * size.y + size.z * size.z));
    }

    void CMapIconDraw::SetScale(float scaleValue)
    {
        m_fScale = scaleValue;
    }

    CMapIconDraw::SIconInfo* CMapIconDraw::AddIcon(uint32_t iconIndex, uint32_t baseGeomRef)
    {
        SIconInfo icon{};
        icon.m_iIcon = iconIndex;
        icon.m_rBaseGeom = baseGeomRef;
        ZASSERT(m_Icons.Count() <= kMaxIcons);
        ZASSERT(m_Icons.Find(&icon) == -1);
        const uint32_t index = m_Icons.Add(&icon);
        return m_Icons.Get(index);
    }

    void CMapIconDraw::AddText(const SMapText* text)
    {
        ZASSERT(text);
        ZASSERT(m_Texts.Count() <= kMaxTexts);
        ZASSERT(m_Texts.Find(text) == -1);
        const uint32_t index = m_Texts.Add(const_cast<SMapText*>(text));
        ZASSERT(index < m_TextObjects.Count());

        Glacier::ZCHAROBJ* pTextObject = m_TextObjects.m_Array[index];
        pTextObject->SetDrawMode(0x60012, -1);
        if (text->szText[0] == '%')
            pTextObject->SetText(&text->szText[1]);
        else
            pTextObject->SetTextId("", text->szText);
    }

    void CMapIconDraw::Clear()
    {
        m_Icons.Clear();
        m_Texts.Clear();
    }

    void CMapIconDraw::GetTextObjects(Glacier::REFTAB32& textObjects)
    {
        textObjects.Clear();
        for (uint32_t i = 0; i < m_TextObjects.Count(); ++i)
        {
            Glacier::ZCHAROBJ* pTextObject = m_TextObjects.m_Array[i];
            textObjects.Add(pTextObject ? pTextObject->GetRef() : 0);
        }
    }

    void CMapIconDraw::SetTextObjects(const Glacier::REFTAB32& textObjects)
    {
        m_TextObjects.Clear();
        const int32_t count = textObjects.Count();
        ZASSERT(count <= static_cast<int32_t>(kMaxTexts));
        for (int32_t i = 0; i < count; ++i)
        {
            Glacier::ZCHAROBJ* pTextObject = static_cast<Glacier::ZCHAROBJ*>(
                Glacier::ZGEOM::RefToPtr(textObjects[i]));
            m_TextObjects.Push(pTextObject);
        }
    }

    void CMapIconDraw::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZGEOM::LoadSave(stream, bSaving);
        stream.ExchangeRaw(stream.GetToken("Icons"), &m_Icons, sizeof(m_Icons));
        stream.ExchangeRaw(stream.GetToken("Texts"), &m_Texts, sizeof(m_Texts));

        int32_t textObjectCount = bSaving ? static_cast<int32_t>(m_TextObjects.Count()) : 0;
        stream.Exchange("numtextobjects", textObjectCount);

        if (bSaving)
        {
            for (int32_t i = 0; i < textObjectCount; ++i)
            {
                ZASSERT(static_cast<uint32_t>(i) < m_TextObjects.Count());
                Glacier::ZCHAROBJ* pTextObject = m_TextObjects.m_Array[i];
                uint32_t textObjectRef = pTextObject->GetRef();
                stream.Exchange("textob", textObjectRef);

                const char* text = pTextObject->GetText();
                int32_t stringLength = text ? static_cast<int32_t>(std::strlen(text)) : 0;
                stream.Exchange("strlen", stringLength);
                if (stringLength != 0)
                    stream.ExchangeRaw(stream.GetToken("charstr"), const_cast<char*>(text), stringLength);
            }
        }
        else
        {
            m_TextObjects.Clear();
            for (int32_t i = 0; i < textObjectCount; ++i)
            {
                uint32_t textObjectRef = 0;
                stream.Exchange("textob", textObjectRef);
                Glacier::ZCHAROBJ* pTextObject = static_cast<Glacier::ZCHAROBJ*>(
                    Glacier::ZGEOM::RefToPtr(textObjectRef));
                m_TextObjects.Push(pTextObject);

                int32_t stringLength = 0;
                stream.Exchange("strlen", stringLength);
                if (stringLength != 0)
                {
                    ZASSERT(stringLength < 511);
                    char text[512];
                    stream.ExchangeRaw(stream.GetToken("charstr"), text, stringLength);
                    text[stringLength] = '\0';
                    pTextObject->SetText(text);
                }
                else
                {
                    pTextObject->SetText(nullptr);
                }
            }
        }
    }

    namespace cMapIconDrawProperties
    {
        static Glacier::RTP::ZVirtualProperty<Glacier::REFTAB32> TextObjects{
            .m_Node = {.m_Next = nullptr, .m_Name = "TextObjects", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_REFTAB32,
            .m_Get = &CMapIconDraw::GetTextObjects,
            .m_Set = &CMapIconDraw::SetTextObjects};
    }

    DECLARE_GEOM_CLASS_IMPL(
        CMapIconDraw,
        Glacier::ZSTDOBJ,
        0x009B2DB8,
        "CMapIconDraw",
        0x007A0E58,
        cMapIconDrawProperties::TextObjects,
        0x00810608,
        0x009B2D98,
        0x009B2D9C
    );
}
