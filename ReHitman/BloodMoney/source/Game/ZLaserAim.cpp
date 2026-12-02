#include <BloodMoney/Game/ZLaserAim.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Background/ZHFlow.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Camera/ZCameraSpace.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/Render/Material/ZRenderMaterialBuffer.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Sprite/SPRITETYPE.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementRaw.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    using Glacier::ZSTDOBJ;
    namespace
    {
        void ResetQuad(Glacier::SSpriteArrayElementRaw& sprite)
        {
            // PC 0x46D830 is an XY quad, unlike the existing XZ-plane helper.
            sprite.vertex[0] = Glacier::ZVector3(-0.5f, -0.5f, 0.0f);
            sprite.vertex[1] = Glacier::ZVector3( 0.5f, -0.5f, 0.0f);
            sprite.vertex[2] = Glacier::ZVector3( 0.5f,  0.5f, 0.0f);
            sprite.vertex[3] = Glacier::ZVector3(-0.5f,  0.5f, 0.0f);
        }
    }

    ZLaserAim::ZLaserAim(const char* name, Glacier::ZBaseGeom* base)
        : ZSTDOBJ(name, base), m_bBlocked(false), m_lSpritePrimitive(0), m_pSprites(nullptr), m_rCrowd(0)
    {
        for (auto& position : m_HitPositions)
            position = Glacier::ZVector3(1.0e38f);
    }
    ZLaserAim::~ZLaserAim()
    {
        if (m_pSprites)
        {
            if (m_pSprites->lNumSprites)
                Glacier::IDraw::Instance()->FreeSprites(m_pElements,
                    sizeof(Glacier::SSpriteArrayElementRaw) * m_pSprites->lNumSprites);
            Glacier::g_pRenderDll->m_pPrimControl->FreeSpriteArrays(m_pSprites, 1);
            m_pSprites = nullptr;
            m_pElements = nullptr;
        }
    }
    const Glacier::RTP::ZPropertyInfo& ZLaserAim::GetProperties() const { return Info; }
    uint32_t ZLaserAim::GetObjectId() const { return m_Id; }
    void ZLaserAim::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    Glacier::ZGEOMCLASSINFO* ZLaserAim::GetOldClassInfo() const { return m_OldClassInfo; }
    bool ZLaserAim::WantDrawBufferControl() const { return true; }

    void ZLaserAim::ClassInit()
    {
        SetWorldPosition(Glacier::ZVector3(1000000.0f));
        auto* prim = Glacier::g_pRenderDll->m_pPrimControl;
        const uint32_t material = prim->GetMaterialIdFromPrim(BaseGeom()->m_lPrim, 0);
        const uint32_t texture = Glacier::g_pRenderDll->m_pMaterialBuffer->GetTextureFromMaterial(material, "mapDiffuse");
        m_pSprites = prim->AllocSpriteArrays(1);
        if (!m_pSprites) return;
        m_pElements = static_cast<Glacier::SSpriteArrayElementRaw*>(Glacier::IDraw::Instance()->AllocSprites(
            4 * sizeof(Glacier::SSpriteArrayElementRaw)));
        if (!m_pElements) return;
        m_lSpritePrimitive = prim->CreateSpriteArray(texture, 262162, Glacier::SPRITETYPE_ARRAY_RAW, false);
        m_pSprites->pSpritesRaw = m_pElements;
        m_pSprites->lNumSprites = 4;
        for (int i = 0; i < 4; ++i)
        {
            auto& sprite = m_pElements[i];
            std::memset(&sprite, 0, sizeof(sprite));
            ResetQuad(sprite);
            sprite.ResetTextureCoordinates();
            sprite.fScale = Glacier::ZVector2(1.0f, 1.0f);
            for (auto& color : sprite.lColor) color = 0xFFFFFFFFu;
            sprite.uv[2] = 0.25f;
            sprite.uv[4] = 0.25f;
        }
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal("rLaserAim", static_cast<int>(GetRef()));
    }

    void ZLaserAim::ClassInit2()
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman && hitman->m_pCameraControl)
        {
            auto* camera = hitman->m_pCameraControl->m_pBaseGeom;
            ZASSERT(camera);
            static_cast<Glacier::ZCAMERA*>(camera)->AddAlwaysDrawGeom(BaseGeom());
        }
        for (auto& position : m_HitPositions)
            position = Glacier::ZVector3(1.0e38f);
        int ref = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rCrowd", &ref);
        m_rCrowd = ref;
    }

    bool ZLaserAim::GetHitPosition(Glacier::ZVector3& position, uint32_t index) const
    {
        position = m_HitPositions[index];
        return position.x != 1.0e38f || position.y != 1.0e38f || position.z != 1.0e38f;
    }
    void ZLaserAim::AddLine(const Glacier::ZVector3& from, const Glacier::ZVector3& to)
    {
        if (m_Lines.Count() < 4)
            m_Lines.Push(SLine{from, to});
    }

    bool ZLaserAim::DrawBufferViewUpdate(Glacier::ZDrawBuffer* buffer, Glacier::ZCameraSpace* camera)
    {
        if (!m_lSpritePrimitive || m_Lines.IsEmpty())
            return true;
        if (m_bBlocked)
        {
            m_Lines.Clear();
            return true;
        }
        for (auto& position : m_HitPositions)
            position = Glacier::ZVector3(1.0e38f);
        uint32_t spriteCount = 0;
        Glacier::ZMat3x3 local, identity;
        local.Reset();
        identity.Reset();
        const float uv0 = static_cast<float>((Glacier::g_pSysInterface->FrameTime.secs >> 5) & 3) * 0.25f;
        const float uv1 = uv0 + 0.25f;
        for (uint32_t i = 0; i < m_Lines.Count(); ++i)
        {
            const auto& line = *m_Lines.Get(i);
            Glacier::COLI coli;
            coli.lp = line.From;
            Glacier::vsub(coli.ln, line.To, line.From);
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            if (!hitman->IsFirstPersonCamera())
                hitman->BaseGeom()->SetControl(0, 2);
            bool crowdHit = false;
            if (auto* crowd = Glacier::ZGEOM::RefToPtr(m_rCrowd))
                crowdHit = static_cast<ZHFlow*>(crowd)->ChkLineColi(&coli);
            if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                    &coli, Glacier::GT_StdObjs, 6, -1, true, true) || crowdHit)
            {
                auto& sprite = m_pElements[spriteCount++];
                sprite.p = coli.cp;
                m_HitPositions[i] = coli.cp;
                Glacier::ZVector3 cameraPosition = coli.cp;
                camera->GetLocalMatPos(&local, &cameraPosition);
                double size = cameraPosition.z * 0.00050000002;
                if (size > 1.0) size = 1.0;
                const float scale = static_cast<float>(size * 12.0 + 3.0);
                ResetQuad(sprite);
                for (auto& vertex : sprite.vertex)
                {
                    Glacier::vscalar(vertex, scale);
                    vertex.z = -2.0f;
                }
                sprite.uv[0] = uv0;
                sprite.uv[1] = 1.0f;
                sprite.uv[2] = uv1;
                sprite.uv[3] = 1.0f;
                sprite.uv[4] = uv1;
                sprite.uv[5] = 0.0f;
                sprite.uv[6] = uv0;
                sprite.uv[7] = 0.0f;
            }
            if (!hitman->IsFirstPersonCamera())
                hitman->BaseGeom()->SetControl(2, 0);
        }
        ZASSERT(m_pSprites && buffer);
        m_pSprites->lNumSprites = spriteCount;
        Glacier::ZVector3 origin(0.0f);
        buffer->DrawSpriteArray(m_lSpritePrimitive, m_pSprites, identity, origin, 8, false, 0);
        m_Lines.Clear();
        return false;
    }

    STATIC_CLASS_VAR_IMPL(ZLaserAim, const char*, FactoryName, 0, "ZLaserAim");
    STATIC_CLASS_VAR_IMPL(ZLaserAim, Glacier::RTP::ZPropertyInfo, Info, 0x813A60,
        (Glacier::RTP::ZPropertyInfo{nullptr, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZLaserAim, 0x9B1BA0, 0x9B1BA4);
    REGISTER_GLACIER_GEOM_CLASS(ZLaserAim, ZSTDOBJ, ZLaserAim::m_TypeId, 0x9B1C58);
}
