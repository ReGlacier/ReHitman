#include <Glacier/Render/Object/ZRenderObjectInstanceSpritesArrayD3D.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/Draw/ZDrawSurfaceD3D.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/Entry/ZRenderEntrySprite.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Material/ZRenderMaterialBinderList.h>
#include <Glacier/Render/Material/ZRenderMaterialBinderSpriteD3D.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Material/ZRenderMaterialSubClass.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Render/Prim/SPrimSpritesArray.h>
#include <Glacier/Render/Sprite/SPRITETYPE.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElement.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementParticle.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementRaw.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementUV.h>
#include <Glacier/Render/Sprite/SSpriteArrayParticle.h>
#include <Glacier/Render/View/ZRenderViewBase.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRD3DDynamicIB.h>
#include <Glacier/Render/ZRD3DDynamicVB.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRenderContext.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/ZTextureD3D.h>
#include <Glacier/Render/ZTextureManagerD3D.h>
#include <Glacier/System/ZSysInterface.h>

#include <algorithm>
#include <cmath>


namespace Glacier
{
    namespace
    {
        constexpr uint32_t kMaxBatchSprites = 0x800;
        constexpr uint32_t kVerticesPerSprite = 4;
        constexpr uint32_t kIndicesPerSprite = 6;

        struct SSpriteVertexD3D
        {
            ZVector3 p;
            uint32_t c;
            ZVector2 t;
        };
        RE_VERIFY_SIZE(SSpriteVertexD3D, 0x18);

        constexpr ZVector2 kCorners[4]
        {
            {-0.5f, -0.5f},
            { 0.5f, -0.5f},
            { 0.5f,  0.5f},
            {-0.5f,  0.5f},
        };

        constexpr ZVector2 kArrayUV[4]
        {
            {0.0f, 0.0f},
            {1.0f, 0.0f},
            {1.0f, 1.0f},
            {0.0f, 1.0f},
        };

        constexpr ZVector2 kParticleUV[4]
        {
            {0.0f, 1.0f},
            {1.0f, 1.0f},
            {1.0f, 0.0f},
            {0.0f, 0.0f},
        };

        uint32_t ConvertSpriteColor(uint32_t lColor)
        {
            return (lColor >> 1) & 0x7F7F7F7Fu;
        }

        ZMatrix BuildObjectToView(const ZRenderContext* pContext)
        {
            ZMatrix result;
            mmmul(result.m0, pContext->m_ObjectToWorldMatrix.m0, pContext->m_WorldToViewMatrix.m0);
            vmmul(result.p0.Get(), pContext->m_ObjectToWorldMatrix.p0.Get(), pContext->m_WorldToViewMatrix.m0.Get());
            result.p0 += pContext->m_WorldToViewMatrix.p0;
            return result;
        }

        ZVector3 TransformPoint(const ZVector3& point, const ZMatrix& transform)
        {
            ZVector3 result;
            vmmul(result.Get(), point.Get(), transform.m0.Get());
            result += transform.p0;
            return result;
        }

        void DrawSpriteQuads(uint32_t lQuadCount)
        {
            if (!lQuadCount)
                return;

            auto* pDynamicIB = ZSharedResourcesD3D::g_pInstance->m_pDIB;
            uint32_t lStartIndex = 0;
            auto* pIndices = static_cast<uint16_t*>(pDynamicIB->Lock(lQuadCount * kIndicesPerSprite, lStartIndex));
            ZASSERT(pIndices);
            if (!pIndices)
                return;

            for (uint32_t i = 0; i < lQuadCount; ++i)
            {
                const uint16_t lBase = static_cast<uint16_t>(i * kVerticesPerSprite);
                pIndices[i * 6 + 0] = lBase + 0;
                pIndices[i * 6 + 1] = lBase + 1;
                pIndices[i * 6 + 2] = lBase + 3;
                pIndices[i * 6 + 3] = lBase + 1;
                pIndices[i * 6 + 4] = lBase + 2;
                pIndices[i * 6 + 5] = lBase + 3;
            }

            pDynamicIB->Unlock();
            g_pd3dDevice->SetIndices(pDynamicIB->Interface());
            g_pd3dDevice->DrawIndexedPrimitive(
                D3DPT_TRIANGLELIST, 0, 0, lQuadCount * 4, lStartIndex, lQuadCount * 2);
        }

        void BindSpriteMaterial(ZRenderObjectInstanceD3D* pInstance, const ZRenderEntrySprite* pEntry,
            const SPrimSpritesArray* pPrim, ZRenderContext* pContext)
        {
            ZTextureD3D* pBaseTexture = g_pRenderDll->m_pTexCon->GetTexture(pPrim->lTextureId, 0);
            ZASSERT(pBaseTexture);

            void* pDiffuseTexture = nullptr;
            void* pMaskTexture = pBaseTexture ? pBaseTexture->m_pUserData : nullptr;

            if (pEntry->m_unk2C)
            {
                // PC 0x499CF0: the sprite is drawn into a render-view surface, so the
                // diffuse texture is that view's colour texture while the mask stays the
                // base texture's D3D object.
                auto* pView = static_cast<ZRenderViewBase*>(IDraw::Instance()->FindView(pEntry->m_unk2C));
                auto* pSurface = static_cast<ZDrawSurfaceD3D*>(pView->m_pDrawSurface);
                pDiffuseTexture = pSurface->m_pColorTexture;
            }
            else
            {
                ZTextureD3D* pTexture = pBaseTexture;
                if (pTexture && pTexture->m_pAnimData)
                {
                    const uint32_t* pAnimData = pTexture->m_pAnimData;
                    const uint32_t lFrame = static_cast<uint32_t>(std::fmod(
                        static_cast<double>(g_pSysInterface->FrameTime.secs) * (25.0 / 1024.0),
                        static_cast<double>(pAnimData[0] - 1)));
                    ZASSERT(lFrame < pAnimData[0]);
                    pTexture = g_pRenderDll->m_pTexCon->GetTexture(pAnimData[lFrame + 1], 0);
                }

                pDiffuseTexture = pTexture ? pTexture->m_pUserData : nullptr;
                pMaskTexture = pDiffuseTexture;
            }

            auto* pMaterial = pInstance->m_pRenderObject->m_pMaterialInstance;
            auto* pSubClass = pMaterial->m_pMaterialSubClass;
            auto* pBinderList = pMaterial->m_pMaterialBinderList[pSubClass->m_lLayer];
            ZASSERT(pBinderList && pBinderList->m_BindersMaterial.m_lNumBinders &&
                pBinderList->m_BindersMaterial.m_pBinders);
            if (!pBinderList || !pBinderList->m_BindersMaterial.m_lNumBinders ||
                !pBinderList->m_BindersMaterial.m_pBinders)
            {
                return;
            }

            auto* pBinder = static_cast<ZRenderMaterialBinderSpriteD3D*>(
                pBinderList->m_BindersMaterial.m_pBinders[0]);
            pBinder->m_dwFlags = pPrim->lDrawMode;
            pBinder->m_pTextureDiffuse = reinterpret_cast<ZTextureD3D*>(pDiffuseTexture);
            pBinder->m_pTextureMask = reinterpret_cast<ZTextureD3D*>(pMaskTexture);
            pBinder->Execute(pContext);
        }

        float ParticleDecay(float x)
        {
            float p = 0.00000069060002f * x + 0.0000054302f;
            p = p * x + 0.000171562f;
            p = p * x + 0.0025913713f;
            p = p * x + 0.031257585f;
            p = p * x + 0.24999869f;
            p = p * x + 1.0f;
            const float p2 = p * p;
            return 1.0f / (p2 * p2);
        }

        uint32_t WriteArrayVertices(SSpriteVertexD3D* pVertices, const SSpriteArrayElement* pSprites,
            uint32_t lCount, const ZMatrix& objectToView)
        {
            for (uint32_t i = 0; i < lCount; ++i)
            {
                const SSpriteArrayElement& sprite = pSprites[i];
                const ZVector3 center = TransformPoint(sprite.p, objectToView);
                const float fSin = std::sin(sprite.fAngle);
                const float fCos = std::cos(sprite.fAngle);
                const uint32_t lColor = ConvertSpriteColor(sprite.lColor);

                for (uint32_t j = 0; j < 4; ++j)
                {
                    const float x = kCorners[j].x * sprite.fScale;
                    const float y = kCorners[j].y * sprite.fScale;
                    SSpriteVertexD3D& vertex = pVertices[i * 4 + j];
                    vertex.p.x = center.x + x * fCos + y * fSin;
                    vertex.p.y = center.y + y * fCos - x * fSin;
                    vertex.p.z = center.z;
                    vertex.c = lColor;
                    vertex.t = kArrayUV[j];
                }
            }
            return lCount;
        }

        uint32_t WriteArrayUVVertices(SSpriteVertexD3D* pVertices, const SSpriteArrayElementUV* pSprites,
            uint32_t lCount, const ZMatrix& objectToView)
        {
            // PC 0x499CF0 case 5: fScaleX = |data[6..8]| (X axis), fScaleY = |data[3..5]| (Y axis).
            const float fScaleX = vlen(objectToView.m0.XAxis());
            const float fScaleY = vlen(objectToView.m0.YAxis());

            for (uint32_t i = 0; i < lCount; ++i)
            {
                const SSpriteArrayElementUV& sprite = pSprites[i];
                const ZVector3 center = TransformPoint(sprite.p, objectToView);
                const float fHalfWidth = sprite.fScale.x * fScaleX * 0.5f;
                const float fHalfHeight = sprite.fScale.y * fScaleY * 0.5f;
                const uint32_t lColor = ConvertSpriteColor(sprite.lColor);
                const ZVector2 uv[4]
                {
                    {sprite.u.x, sprite.v.x},
                    {sprite.u.y, sprite.v.x},
                    {sprite.u.y, sprite.v.y},
                    {sprite.u.x, sprite.v.y},
                };

                for (uint32_t j = 0; j < 4; ++j)
                {
                    SSpriteVertexD3D& vertex = pVertices[i * 4 + j];
                    vertex.p.x = center.x + (j == 0 || j == 3 ? -fHalfWidth : fHalfWidth);
                    vertex.p.y = center.y + (j < 2 ? -fHalfHeight : fHalfHeight);
                    vertex.p.z = center.z;
                    vertex.c = lColor;
                    vertex.t = uv[j];
                }
            }
            return lCount;
        }

        uint32_t WriteArrayRawVertices(SSpriteVertexD3D* pVertices, const SSpriteArrayElementRaw* pSprites,
            uint32_t lCount, const ZMatrix& objectToView)
        {
            for (uint32_t i = 0; i < lCount; ++i)
            {
                const SSpriteArrayElementRaw& sprite = pSprites[i];
                const ZVector3 center = TransformPoint(sprite.p, objectToView);
                for (uint32_t j = 0; j < 4; ++j)
                {
                    SSpriteVertexD3D& vertex = pVertices[i * 4 + j];
                    vertex.p.x = center.x + sprite.vertex[j].x * sprite.fScale.x;
                    vertex.p.y = center.y + sprite.vertex[j].y * sprite.fScale.y;
                    vertex.p.z = center.z + sprite.vertex[j].z;
                    vertex.c = ConvertSpriteColor(sprite.lColor[j]);
                    vertex.t.x = sprite.uv[j * 2 + 0];
                    vertex.t.y = sprite.uv[j * 2 + 1];
                }
            }
            return lCount;
        }

        uint32_t WriteParticleVertices(SSpriteVertexD3D* pVertices,
            const SSpriteArrayElementParticle* pSprites, uint32_t lCount,
            const SSpriteArrayParticle* pArray, const ZMatrix& objectToView)
        {
            const float fNow = static_cast<float>(g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
            uint32_t lEmitted = 0;

            for (uint32_t i = 0; i < lCount; ++i)
            {
                const SSpriteArrayElementParticle& sprite = pSprites[i];
                if (fNow > sprite.fEndTime)
                    continue;

                const float fAge = fNow - sprite.fStartTime;
                const float fDecay = ParticleDecay(fAge * pArray->fFriction);

                ZVector3 center = sprite.vC1 + sprite.vC2 * fDecay + pArray->vScaledGravity * fAge;
                ZVector3 motion = pArray->vScaledGravity - sprite.vC2 * fDecay;

                const float fSign = (sprite.u8Flags & 1u) ? -1.0f : 1.0f;
                const float fAngle = sprite.fStartAngle +
                    ((0.5f * pArray->fAngleSpeedAcc * fAge + pArray->fAngleSpeedVel) * fAge +
                     pArray->fAngleSpeed) * fSign * fAge;
                const float fScale =
                    (0.5f * pArray->fScaleAcc * fAge + pArray->fScaleVel) * fAge + sprite.fStartScale;

                const float fNormalizedAge = fAge / (sprite.fEndTime - sprite.fStartTime);
                int32_t lColorIndex = static_cast<int32_t>(
                    fNormalizedAge * static_cast<float>((pArray->lColorRepeat << 7) - 1));
                lColorIndex %= 128;
                if (lColorIndex < 0 || !pArray->piColorTable)
                    continue;
                const uint32_t lColor = ConvertSpriteColor(pArray->piColorTable[lColorIndex]);

                vmmul(center.Get(), objectToView.m0.Get());
                if ((sprite.u8Flags & 4u) && motion.y < 0.0f)
                {
                    center.x += std::sin((motion.y * 0.03f * -10.0f +
                        static_cast<float>(sprite.u8Phase)) * 0.17f) * motion.y * 0.03f;
                }
                vmmul(motion.Get(), objectToView.m0.Get());
                center += objectToView.p0;

                float fOrientCos;
                float fOrientSin;
                if (pArray->bAlignWithDir)
                {
                    const float fLength = std::sqrt(motion.x * motion.x + motion.y * motion.y);
                    if (fLength == 0.0f)
                    {
                        fOrientCos = 1.0f;
                        fOrientSin = 0.0f;
                    }
                    else
                    {
                        fOrientCos = motion.y / fLength;
                        fOrientSin = motion.x / fLength;
                    }
                }
                else
                {
                    fOrientCos = std::cos(fAngle);
                    fOrientSin = std::sin(fAngle);
                }

                float fHorizontalEnvelope = 1.0f;
                if (sprite.u8Flags & 2u)
                {
                    const int32_t lClock = (g_pSysInterface->FrameTime.secs *
                        static_cast<int32_t>(16.0f * 1024.0f)) >> 10;
                    const int32_t lPhaseClock = lClock - static_cast<int32_t>(
                        static_cast<float>(sprite.u8Phase) * 0.017000001f * -1024.0f);
                    fHorizontalEnvelope = 1.0f - std::fabs(std::sin(
                        static_cast<double>(lPhaseClock) * (1.0 / 1024.0)));
                }

                const ZVector3 stretch = motion * pArray->fMotionStretch;
                for (uint32_t j = 0; j < 4; ++j)
                {
                    const float x = fHorizontalEnvelope * kCorners[j].x * fScale;
                    const float y = kCorners[j].y * fScale;
                    const float fRotatedX = x * fOrientCos + y * fOrientSin;
                    const float fRotatedY = y * fOrientCos - x * fOrientSin;
                    const float fStretchProjection = fRotatedX * stretch.x + fRotatedY * stretch.y;

                    SSpriteVertexD3D& vertex = pVertices[lEmitted * 4 + j];
                    vertex.p.x = center.x + fRotatedX + stretch.x * fStretchProjection;
                    vertex.p.y = center.y + fRotatedY + stretch.y * fStretchProjection;
                    vertex.p.z = center.z;
                    vertex.c = lColor;
                    vertex.t = kParticleUV[j];
                }
                ++lEmitted;
            }

            return lEmitted;
        }
    }

    void DrawSpriteArrayD3D(ZRenderObjectInstanceD3D* pInstance, ZRenderContext* pContext)
    {
        ZASSERT(pInstance && pContext && pInstance->m_pRenderEntry && pInstance->m_pRenderObject);
        if (!pInstance || !pContext || !pInstance->m_pRenderEntry || !pInstance->m_pRenderObject)
            return;

        const auto* pEntry = static_cast<const ZRenderEntrySprite*>(pInstance->m_pRenderEntry);
        const auto* pPrim = pInstance->m_pRenderObject->m_hPrim.Get<SPrimSpritesArray>();
        ZASSERT(pPrim);
        if (!pPrim)
            return;

        BindSpriteMaterial(pInstance, pEntry, pPrim, pContext);
        const ZMatrix objectToView = BuildObjectToView(pContext);
        const SSpriteArray* pArray = pEntry->m_pSpriteArray;
        if (!pArray)
            return;

        if (pPrim->lSpriteType != SPRITETYPE_ARRAY &&
            pPrim->lSpriteType != SPRITETYPE_ARRAY_UV &&
            pPrim->lSpriteType != SPRITETYPE_ARRAY_RAW &&
            pPrim->lSpriteType != SPRITETYPE_ARRAY_PARTICLE)
        {
            return;
        }

        auto* pDynamicVB = ZSharedResourcesD3D::g_pInstance->m_pDVB;
        uint32_t lRemaining = pArray->lNumSprites;
        uint32_t lFirst = 0;
        while (lRemaining)
        {
            const uint32_t lBatchCount = std::min(lRemaining, kMaxBatchSprites);
            lRemaining -= lBatchCount;

            uint32_t lBaseVertex = 0;
            auto* pVertices = static_cast<SSpriteVertexD3D*>(pDynamicVB->Lock(
                lBatchCount * kVerticesPerSprite, sizeof(SSpriteVertexD3D), lBaseVertex));
            ZASSERT(pVertices);
            if (!pVertices)
                return;

            uint32_t lEmitted = 0;
            switch (pPrim->lSpriteType)
            {
            case SPRITETYPE_ARRAY:
                lEmitted = WriteArrayVertices(pVertices, pArray->pSprites + lFirst,
                    lBatchCount, objectToView);
                break;
            case SPRITETYPE_ARRAY_UV:
                lEmitted = WriteArrayUVVertices(pVertices, pArray->pSpritesUV + lFirst,
                    lBatchCount, objectToView);
                break;
            case SPRITETYPE_ARRAY_RAW:
                lEmitted = WriteArrayRawVertices(pVertices, pArray->pSpritesRaw + lFirst,
                    lBatchCount, objectToView);
                break;
            case SPRITETYPE_ARRAY_PARTICLE:
                lEmitted = WriteParticleVertices(pVertices, pArray->pSpritesParticle + lFirst,
                    lBatchCount, reinterpret_cast<const SSpriteArrayParticle*>(pArray), objectToView);
                break;
            default:
                break;
            }

            pDynamicVB->Unlock();
            g_pd3dDevice->SetStreamSource(0, pDynamicVB->Interface(),
                lBaseVertex * sizeof(SSpriteVertexD3D), sizeof(SSpriteVertexD3D));
            DrawSpriteQuads(lEmitted);
            lFirst += lBatchCount;
        }
    }

    ZRenderObjectInstanceSpritesArrayD3D::~ZRenderObjectInstanceSpritesArrayD3D() = default;

    void ZRenderObjectInstanceSpritesArrayD3D::Draw(ZRenderContext* pContext)
    {
        DrawSpriteArrayD3D(this, pContext);
    }
}
