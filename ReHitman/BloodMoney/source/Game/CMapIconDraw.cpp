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

        template <size_t Capacity, typename T>
        uint32_t AppendRaw(Glacier::ZStackArray<Capacity, T>& array, const T* value)
        {
            ZASSERT(array.m_lNrEntries + 1u <= Capacity);
            std::memcpy(&array.m_Array[array.m_lNrEntries], value, sizeof(array.m_Array) / Capacity);
            ++array.m_lNrEntries;
            ZASSERT(array.m_lNrEntries <= Capacity);
            return array.m_lNrEntries - 1u;
        }

        // All 30 records (including flags and difficulty bytes) match PC 0x7A0398.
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
        m_Icons.m_lNrEntries = 0;
        for (uint32_t i = 0; i < kMaxTexts; ++i)
            std::memset(m_Texts.m_Array[i].szText, 0, sizeof(m_Texts.m_Array[i].szText));
        m_Texts.m_lNrEntries = 0;
        m_TextObjects.m_lNrEntries = 0;

        Glacier::CCom* pSceneCom = Glacier::g_pSysInterface->m_pEngineData->GetSceneCom();
        pSceneCom->SetVal("rmapicondraw", GetRef(), Glacier::CCOM_TYPE_REF);
    }

    const Glacier::RTP::ZPropertyInfo& CMapIconDraw::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x666080
        return Info;
    }

    const Glacier::RTP::ZPropertyInfo& CMapIconDraw::Properties()
    {
        return Info;
    }

    uint32_t CMapIconDraw::GetObjectId() const
    {
        // VERIFIED WITH PC AT 0x6660A0
        return m_Id;
    }

    void CMapIconDraw::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        // VERIFIED WITH PC AT 0x6660B0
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
        // VERIFIED WITH PC AT 0x666090
        return m_OldClassInfo;
    }

    void CMapIconDraw::CreateUV(Glacier::SSpriteArrayElementRaw* sprite, const float* direction,
        uint32_t iconIndex)
    {
        // VERIFIED WITH PC AT 0x663280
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
            sprite->uv[i * 2] = static_cast<float>(static_cast<double>(y) * rotation2D[2] + static_cast<double>(x) * rotation2D[0]);
            sprite->uv[i * 2 + 1] = static_cast<float>(static_cast<double>(y) * rotation2D[3] + static_cast<double>(x) * rotation2D[1]);
            sprite->uv[i * 2] += halfWidth;
            sprite->uv[i * 2 + 1] += halfHeight;
            sprite->uv[i * 2] += center[0];
            sprite->uv[i * 2 + 1] += center[1];
        }
    }

    void CMapIconDraw::AllocIconSprites()
    {
        // VERIFIED WITH PC AT 0x6633C0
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

    double CMapIconDraw::GetAnimTime(double period, float multiplier, double offset) const
    {
        const double time = static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) / 1024.0;
        return std::sin(std::fmod(time, period) * static_cast<double>(multiplier)) + offset;
    }

    void CMapIconDraw::CalcAnimValues(EAnimMode animMode, float* iconScale, float* jumpOffset,
        uint32_t* color) const
    {
        // VERIFIED WITH PC AT 0x663510
        const uint32_t mode = static_cast<uint32_t>(animMode);

        if ((mode & scale) != 0)
            *iconScale = static_cast<float>((GetAnimTime(static_cast<double>(0.6f), 10.471975f, 1.0) * 0.25 + 0.75) * *iconScale);
        if ((mode & big) != 0)
            *iconScale *= 1.5f;
        if ((mode & small) != 0)
            *iconScale *= 0.75f;
        if ((mode & jump) != 0)
            *jumpOffset = static_cast<float>(GetAnimTime(static_cast<double>(0.7f), 8.9759798f, 1.0) *
                (static_cast<double>(m_fScale) * 10.0) * 0.5 + *jumpOffset);
        if ((mode & alpha) != 0)
        {
            const uint8_t animatedAlpha = static_cast<uint8_t>(static_cast<uint64_t>(
                GetAnimTime(1.0, 6.2831855f, 1.0) * 115.0 + 25.0));
            *color = (*color & 0x00FFFFFFu) | (static_cast<uint32_t>(animatedAlpha) << 24);
        }
        if ((mode & saturation) != 0)
        {
            const double amount = GetAnimTime(static_cast<double>(2.1f), 2.9919932f, 1.0) * 0.5;
            const uint32_t inverse = ~*color;
            const uint32_t green = static_cast<uint32_t>(static_cast<uint64_t>((inverse & 0xFF00u) * amount)) & 0xFF00u;
            const uint32_t blue = static_cast<uint32_t>(static_cast<uint64_t>((inverse & 0xFF0000u) * amount)) & 0xFF0000u;
            const uint32_t red = static_cast<uint8_t>(static_cast<uint64_t>((inverse & 0xFFu) * amount));
            *color += green | blue | red;
        }
    }

    void CMapIconDraw::DrawIcons(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace)
    {
        // VERIFIED WITH PC AT 0x664490
        uint32_t iconCounts[kIconCount] = {};
        for (uint32_t i = 0; i < m_Icons.Count(); ++i)
        {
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

            float iconScale = m_fScale * 40.0f;
            float jumpOffset = 0.0f;
            uint32_t color = iconDef.iColor;
            CalcAnimValues(iconDef.eAnimMode, &iconScale, &jumpOffset, &color);
            Glacier::g_pRenderDll->m_pPrimControl->ColorUTOIU(&color, &color);

            Glacier::ZMat3x3 spriteMatrix;
            spriteMatrix.Reset();
            Glacier::ZVector3 drawPosition;
            drawPosition.Reset();
            uint32_t spriteCount = 0;

            for (uint32_t i = 0; i < m_Icons.Count(); ++i)
            {
                SIconInfo& icon = m_Icons.m_Array[i];
                if (icon.m_iIcon != iconIndex)
                    continue;

                Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(icon.m_rBaseGeom);

                Glacier::ZMat3x3 rootMatrix;
                Glacier::ZVector3 rootPosition;
                if (iconDef.bRotate)
                {
                    pGeom->GetRootTM(rootMatrix, rootPosition);
                    const float rotationAmount = Glacier::g_pSysInterface->DeltaFrameTime +
                        Glacier::g_pSysInterface->DeltaFrameTime;
                    Glacier::mtblend(icon.m_sLastPos.mPos, icon.m_sLastPos.mPos, rootMatrix, rotationAmount);
                    rootMatrix = icon.m_sLastPos.mPos.data;
                    Glacier::vneg(rootMatrix.XAxis());
                    Glacier::vneg(rootMatrix.ZAxis());
                }
                else
                {
                    rootPosition.Reset();
                    pGeom->GetRootPoint(rootPosition);
                    rootMatrix.Reset();
                    icon.m_sLastPos.mPos.data[0] = rootMatrix.data[0];
                    icon.m_sLastPos.mPos.data[1] = rootMatrix.data[1];
                    icon.m_sLastPos.mPos.data[2] = rootMatrix.data[2];
                }

                const double positionAmount = static_cast<double>(Glacier::g_pSysInterface->DeltaFrameTime) +
                    Glacier::g_pSysInterface->DeltaFrameTime;
                const double y = (static_cast<double>(rootPosition.y) - icon.m_sLastPos.vPos.y) * positionAmount + icon.m_sLastPos.vPos.y;
                const double z = (static_cast<double>(rootPosition.z) - icon.m_sLastPos.vPos.z) * positionAmount + icon.m_sLastPos.vPos.z;
                icon.m_sLastPos.vPos.x = static_cast<float>((static_cast<double>(rootPosition.x) - icon.m_sLastPos.vPos.x) * positionAmount + icon.m_sLastPos.vPos.x);
                icon.m_sLastPos.vPos.y = static_cast<float>(y);
                icon.m_sLastPos.vPos.z = static_cast<float>(z);
                Glacier::ZVector3 position = icon.m_sLastPos.vPos;

                CreateUV(pSprite, rootMatrix.data, iconIndex);
                pSprite->vertex[0] = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
                pSprite->vertex[1] = Glacier::ZVector3(1.0f, 0.0f, 0.0f);
                pSprite->vertex[2] = Glacier::ZVector3(1.0f, 1.0f, 0.0f);
                pSprite->vertex[3] = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
                pSprite->fScale.x = iconScale;
                pSprite->fScale.y = static_cast<float>(std::fabs(static_cast<double>(iconDef.h)) * iconScale / iconDef.w);

                const double halfScale = static_cast<double>(iconScale) * 0.5;
                position.x = static_cast<float>(position.x - halfScale);
                position.z = static_cast<float>(position.z - halfScale + jumpOffset);
                pCameraSpace->TransformInversMatPos(&rootMatrix, &position);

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
                    ++spriteCount;
                    ++pSprite;
                }
            }

            spriteArray.lNumSprites = spriteCount;
            if (spriteCount != 0)
            {
                pDrawBuffer->DrawSpriteArray(
                    m_pPrims[iconIndex], &spriteArray, spriteMatrix.data, drawPosition.Get(), 8, true, 0);
            }
        }
    }

    void CMapIconDraw::DrawText(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace)
    {
        // VERIFIED WITH PC AT 0x664910
        Glacier::ZVector3 center;
        center.Reset();

        for (uint32_t i = 0; i < m_Texts.Count(); ++i)
        {
            ZASSERT(i < m_Texts.Count());
            ZASSERT(i < m_TextObjects.Count());
            Glacier::ZCHAROBJ* pTextObject = m_TextObjects.m_Array[i];

            SMapText& text = m_Texts.m_Array[i];
            Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(text.rGeomObj);
            const Glacier::ZVector3& textSize = pTextObject->m_baseGeom->m_vSize;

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

            switch (text.iAlignment)
            {
            case 0:
                position.x = static_cast<float>(position.x - static_cast<double>(textScale) * textSize.x);
                break;
            case 2:
            {
                const double extent = static_cast<double>(textScale) * textSize.x;
                position.x = static_cast<float>(position.x - (extent + extent));
                break;
            }
            case 3:
                position.y = static_cast<float>(static_cast<double>(textScale) * textSize.y + position.y);
                break;
            case 4:
                position.y = static_cast<float>(position.y - static_cast<double>(textScale) * textSize.y);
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
            static_cast<Glacier::ZWINOBJ*>(pTextObject)->SetColor(color, true);
            Glacier::vscalar(matrix.XAxis(), textScale);
            Glacier::vscalar(matrix.YAxis(), textScale);
            Glacier::vscalar(matrix.ZAxis(), textScale);
            pTextObject->DrawRaw(pDrawBuffer, matrix, position, center, 10000.0f);
        }
    }

    void CMapIconDraw::Draw(Glacier::ZDrawBuffer* pDrawBuffer, Glacier::ZCameraSpace* pCameraSpace)
    {
        // VERIFIED WITH PC AT 0x664B30
        DrawIcons(pDrawBuffer, pCameraSpace);
        DrawText(pDrawBuffer, pCameraSpace);
    }

    bool CMapIconDraw::WantDrawBufferControl() const
    {
        // VERIFIED WITH PC AT 0x580400
        return true;
    }

    bool CMapIconDraw::DrawBufferViewUpdate(Glacier::ZDrawBuffer* pDrawBuffer,
        Glacier::ZCameraSpace* pCameraSpace)
    {
        // VERIFIED WITH PC AT 0x6634F0
        Draw(pDrawBuffer, pCameraSpace);
        return false;
    }

    void CMapIconDraw::ClassInit()
    {
        // VERIFIED WITH PC AT 0x664380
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
        // VERIFIED WITH PC AT 0x663470
        Glacier::ZVector3 center;
        center.Reset();
        SetCen(center);

        Glacier::ZVector3 size(30000.0f, 30000.0f, 30000.0f);
        SetSize(size);
        SetRadius(std::sqrt(size.y * size.y + size.z * size.z + size.x * size.x));
    }

    void CMapIconDraw::SetScale(float scaleValue)
    {
        m_fScale = scaleValue;
    }

    CMapIconDraw::SIconInfo* CMapIconDraw::AddIcon(uint32_t iconIndex, uint32_t baseGeomRef)
    {
        SIconInfo key;
        key.m_iIcon = iconIndex;
        key.m_rBaseGeom = baseGeomRef;
        ZASSERT(m_Icons.Count() <= kMaxIcons);
        ZASSERT(m_Icons.Find(&key) == -1);
        ZASSERT(m_Icons.m_lNrEntries + 1u <= kMaxIcons);
        SIconInfo& icon = m_Icons.m_Array[m_Icons.m_lNrEntries];
        icon.m_iIcon = iconIndex;
        icon.m_rBaseGeom = baseGeomRef;
        // PC copies indeterminate history here; the caller supplies all of it.
        ++m_Icons.m_lNrEntries;
        ZASSERT(m_Icons.m_lNrEntries <= kMaxIcons);
        return m_Icons.Get(m_Icons.m_lNrEntries - 1u);
    }

    void CMapIconDraw::AddText(const SMapText* text)
    {
        // VERIFIED WITH PC AT 0x666450
        ZASSERT(m_Texts.Count() <= kMaxTexts);
        ZASSERT(m_Texts.Find(text) == -1);
        const uint32_t index = AppendRaw(m_Texts, text);
        ZASSERT(index < m_TextObjects.Count());

        Glacier::ZCHAROBJ* pTextObject = *m_TextObjects.Get(index);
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
        // VERIFIED WITH PC AT 0x4636F0
        ZASSERT(false);
    }

    void CMapIconDraw::SetTextObjects(const Glacier::REFTAB32& textObjects)
    {
        SetTextObjects(&textObjects);
    }

    void CMapIconDraw::SetTextObjects(const Glacier::REFTAB32* textObjects)
    {
        // VERIFIED WITH PC AT 0x6643D0
        if (!textObjects)
            return;

        Glacier::RefRun run;
        textObjects->RunInitNxtRef(&run);
        for (uint32_t ref = textObjects->RunNxtRef(&run); run; ref = textObjects->RunNxtRef(&run))
        {
            Glacier::ZCHAROBJ* pTextObject = Glacier::geom_cast<Glacier::ZCHAROBJ>(
                Glacier::ZGEOM::RefToPtr(ref));
            if (pTextObject)
            {
                AppendRaw(m_TextObjects, &pTextObject);
                pTextObject->Hide(true);
            }
        }
    }

    void CMapIconDraw::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        // VERIFIED WITH PC AT 0x6660D0
        Glacier::ZGEOM::LoadSave(stream, bSaving);
        stream.ExchangeRaw(stream.GetToken("Icons"), &m_Icons, sizeof(m_Icons));
        stream.ExchangeRaw(stream.GetToken("Texts"), &m_Texts, sizeof(m_Texts));

        int32_t textObjectCount;
        if (bSaving)
            textObjectCount = static_cast<int32_t>(m_TextObjects.Count());
        stream.Exchange("numtextobjects", textObjectCount);

        if (bSaving)
        {
            for (int32_t i = 0; i < textObjectCount; ++i)
            {
                uint32_t textObjectRef = (*m_TextObjects.Get(i))->GetRef();
                stream.Exchange("textob", textObjectRef);

                const char* text = (*m_TextObjects.Get(i))->GetText();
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
                uint32_t textObjectRef;
                stream.Exchange("textob", textObjectRef);
                Glacier::ZCHAROBJ* pTextObject = static_cast<Glacier::ZCHAROBJ*>(
                    Glacier::ZGEOM::RefToPtr(textObjectRef));
                AppendRaw(m_TextObjects, &pTextObject);

                int32_t stringLength;
                stream.Exchange("strlen", stringLength);
                if (stringLength != 0)
                {
                    ZASSERT(stringLength < 511);
                    char text[512];
                    stream.ExchangeRaw(stream.GetToken("charstr"), text, stringLength);
                    text[stringLength] = '\0';
                    (*m_TextObjects.Get(i))->SetText(text);
                }
                else
                {
                    (*m_TextObjects.Get(i))->SetText(nullptr);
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
            .m_Set = static_cast<void (CMapIconDraw::*)(const Glacier::REFTAB32&)>(&CMapIconDraw::SetTextObjects)};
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
