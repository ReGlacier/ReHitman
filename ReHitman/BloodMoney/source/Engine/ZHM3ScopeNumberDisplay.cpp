#include <BloodMoney/Engine/ZHM3ScopeNumberDisplay.h>

#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/Render/Material/ZRenderMaterialBuffer.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Sprite/SPRITETYPE.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementRaw.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZUniAssert.h>

#include <cstring>

namespace Hitman
{
    ZHM3ScopeNumberDisplay::ZHM3ScopeNumberDisplay(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZGROUP(name, baseGeom)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3ScopeNumberDisplay::GetProperties() const
    {
        return Info;
    }

    uint32_t ZHM3ScopeNumberDisplay::GetObjectId() const
    {
        return m_Id;
    }

    void ZHM3ScopeNumberDisplay::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZHM3ScopeNumberDisplay::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    bool ZHM3ScopeNumberDisplay::WantDrawBufferControl() const
    {
        return true;
    }

    bool ZHM3ScopeNumberDisplay::DrawBufferViewUpdate(
        Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace*)
    {
        Glacier::ZMat3x3 identity;
        Glacier::mreset(identity.data);
        const Glacier::ZVector3 origin(0.0f, 0.0f, 0.0f);
        drawBuffer->DrawSpriteArray(*m_pPrims, m_pSpriteArray, identity.data, origin.Get(), 8, false, 0);
        return true;
    }

    void ZHM3ScopeNumberDisplay::SetNumber(float number)
    {
        int32_t wholePart = static_cast<int32_t>(static_cast<int64_t>(number));
        for (uint32_t digitIndex = 0; digitIndex < m_lDigitCount; ++digitIndex)
        {
            int32_t digit;
            if (digitIndex == 0)
            {
                digit = static_cast<int32_t>(static_cast<int64_t>(
                    (static_cast<double>(number) - wholePart) * 10.0)) % 10;
            }
            else
            {
                digit = wholePart % 10;
                wholePart /= 10;
            }

            Glacier::SSpriteArrayElementRaw& sprite = m_pDigits[digitIndex];
            sprite.uv[0] = sprite.uv[6] = digit * 0.1f;
            sprite.uv[2] = sprite.uv[4] = (digit + 1) * 0.1f;
        }
    }

    void ZHM3ScopeNumberDisplay::ClassInit()
    {
        Glacier::ZBaseGeom* counters[10] = {};
        m_lDigitCount = 0;
        for (Glacier::ZBaseGeom* child = m_pGroupLast; Glacier::ForNotGroupsCheck(child); child = child->GetPrev())
        {
            if (!std::strstr(child->Name(), "Counter_"))
                continue;

            child->MakeInactive();
            const size_t digitIndex = std::strlen(std::strstr(child->Name(), "1")) - 1;
            ZASSERT(digitIndex < 10);
            counters[digitIndex] = child;
            ++m_lDigitCount;
        }
        ZASSERT(m_lDigitCount > 0 && m_lDigitCount < 10);

        Glacier::ZPrimControlBase* primControl = Glacier::g_pRenderDll->m_pPrimControl;
        m_pPrims = primControl->AllocPrimList(1);
        const uint32_t materialId = primControl->GetMaterialIdFromPrim(counters[0]->m_lPrim, 0);
        const uint32_t textureId = Glacier::g_pRenderDll->m_pMaterialBuffer->GetTextureFromMaterial(
            materialId, "mapDiffuse");
        *m_pPrims = primControl->CreateSpriteArray(textureId, 0x60012u, Glacier::SPRITETYPE_ARRAY_RAW, false);
        m_pSpriteArray = primControl->AllocSpriteArrays(1);
        m_pDigits = static_cast<Glacier::SSpriteArrayElementRaw*>(
            Glacier::IDraw::Instance()->AllocSprites(sizeof(Glacier::SSpriteArrayElementRaw) * m_lDigitCount));

        for (uint32_t digitIndex = 0; digitIndex < m_lDigitCount; ++digitIndex)
        {
            Glacier::SSpriteArrayElementRaw& sprite = m_pDigits[digitIndex];
            sprite.vertex[0] = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
            sprite.vertex[1] = Glacier::ZVector3(1.0f, 0.0f, 0.0f);
            sprite.vertex[2] = Glacier::ZVector3(1.0f, 1.0f, 0.0f);
            sprite.vertex[3] = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
            sprite.uv[0] = sprite.uv[6] = 0.0f;
            sprite.uv[2] = sprite.uv[4] = 1.0f;
            sprite.uv[1] = sprite.uv[3] = 0.98f;
            sprite.uv[5] = sprite.uv[7] = 0.02f;
            for (uint32_t& color : sprite.lColor)
                color = 0xFFFFFFFFu;
        }

        for (uint32_t digitIndex = 0; digitIndex < m_lDigitCount; ++digitIndex)
        {
            Glacier::ZBaseGeom* counter = counters[digitIndex];
            ZASSERT(counter);
            Glacier::SSpriteArrayElementRaw& sprite = m_pDigits[digitIndex];
            counter->GetCen(sprite.p);
            counter->GetRootPoint(sprite.p);
            Glacier::ZVector3 halfSize;
            counter->GetSize(halfSize);
            sprite.fScale.x = halfSize.x + halfSize.x;
            sprite.fScale.y = halfSize.z + halfSize.z;
            sprite.p.x -= halfSize.x;
            sprite.p.y -= halfSize.z;
        }

        m_pSpriteArray->pSpritesRaw = m_pDigits;
        m_pSpriteArray->lNumSprites = m_lDigitCount;
    }

    const char* ZHM3ScopeNumberDisplay::FactoryName = "ZHM3ScopeNumberDisplay";
    STATIC_CLASS_VAR_IMPL(ZHM3ScopeNumberDisplay, Glacier::RTP::ZPropertyInfo, Info, 0x80A6DC,
        (Glacier::RTP::ZPropertyInfo{.First = nullptr, .Super = &Glacier::ZGROUP::Info, .Name = nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZHM3ScopeNumberDisplay, 0x9B0CA8, 0x9B0CAC);
    REGISTER_GLACIER_GEOM_CLASS(ZHM3ScopeNumberDisplay, ZGROUP, 0x100461u, 0x9B0D48);
}
