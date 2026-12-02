#include <Glacier/GUI/ZWinFaces.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementUV.h>
#include <Glacier/ZUniAssert.h>

#include <cstdlib>
#include <cstring>

namespace Glacier
{
    namespace
    {
        int SimpleUInt32Compare(const void* left, const void* right)
        {
            // VERIFIED WITH PC AT 0x55BA70
            const auto* lhs = static_cast<const STextureRef*>(left);
            const auto* rhs = static_cast<const STextureRef*>(right);
            return static_cast<int>(lhs->lTextureId - rhs->lTextureId);
        }
    }

    uint32_t CreateWinFaces(STextureRef* pTextures, SSpriteArrayElementUV* pSprites,
        uint32_t*& pPrims, SSpriteArray*& pSpriteArrays, uint32_t lNumSprites,
        uint32_t lDrawMode, ZWINOBJ* pOwner, uint32_t* pIconPrim)
    {
        // PC 0x55BA80; invalid zero-prefix and end-record accesses are not reproduced.
        if (!lNumSprites)
            return 0;

        std::qsort(pTextures, lNumSprites, sizeof(STextureRef), SimpleUInt32Compare);
        lDrawMode |= 0xC000u;
        for (uint32_t i = 0; i < lNumSprites; ++i)
        {
            uint32_t source = pTextures[i].iSprite;
            while (source < i)
                source = pTextures[source].iSprite;
            if (source != i)
            {
                unsigned char temporary[sizeof(SSpriteArrayElementUV)];
                std::memcpy(temporary, &pSprites[source], sizeof(temporary));
                std::memcpy(&pSprites[source], &pSprites[i], sizeof(temporary));
                std::memcpy(&pSprites[i], temporary, sizeof(temporary));
            }
        }

        uint32_t arrays = 0;
        uint32_t lastTexture = 0;
        for (uint32_t i = 0; i < lNumSprites; ++i)
        {
            if (lastTexture != pTextures[i].lTextureId)
            {
                ++arrays;
                lastTexture = pTextures[i].lTextureId;
            }
        }
        if (!arrays)
            return 0;

        // PC would flush this unallocated leading group to pSpriteArrays[-1].
        ZASSERT(pTextures[0].lTextureId != 0);
        if (pTextures[0].lTextureId == 0)
            return 0;

        if (!pPrims)
        {
            pPrims = g_pRenderDll->m_pPrimControl->AllocPrimList(arrays);
            pSpriteArrays = g_pRenderDll->m_pPrimControl->AllocSpriteArrays(arrays);
        }

        uint32_t array = 0;
        uint32_t groupSize = 0;
        lastTexture = 0;
        for (uint32_t i = 0; i <= lNumSprites; ++i)
        {
            if (i != lNumSprites && lastTexture == pTextures[i].lTextureId)
            {
                ++groupSize;
                continue;
            }
            if (i < lNumSprites)
            {
                if (pOwner)
                {
                    pPrims[array] = pOwner->CreateSpriteArray(pTextures[i].lTextureId,
                        lDrawMode, SPRITETYPE_ARRAY_UV);
                }
                else
                {
                    pPrims[array] = g_pRenderDll->m_pPrimControl->CreateSpriteArray(
                        pTextures[i].lTextureId, lDrawMode, SPRITETYPE_ARRAY_UV, true);
                }
                lastTexture = pTextures[i].lTextureId;
                pSpriteArrays[array].pSpritesUV = pSprites + i;
            }

            // An unmatched optional icon must not read pTextures[lNumSprites].
            if (pIconPrim && i < lNumSprites && *pIconPrim == pTextures[i].lTextureId)
            {
                *pIconPrim = pPrims[array];
                pIconPrim = nullptr;
            }
            if (groupSize)
                pSpriteArrays[array - 1].lNumSprites = groupSize;
            ++array;
            groupSize = i != lNumSprites ? 1u : 0u;
        }
        return arrays;
    }
}
