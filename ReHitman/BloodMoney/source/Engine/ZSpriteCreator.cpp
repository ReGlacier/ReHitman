#include <BloodMoney/Engine/ZSpriteCreator.h>
#include <Glacier/Com/CCOMType.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Sprite/SPRITETYPE.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZTextureBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace
    {
        // Consumed columns of the 16 native five-dword descriptors at PC 0x806210.
        struct SSpriteDescriptor
        {
            int m_iSpriteId;
            uint32_t m_lDrawFlags;
            Glacier::SPRITETYPE m_eSpriteType;
        };

        constexpr SSpriteDescriptor SpriteDescriptors[] = {
            {0,  0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {1,  0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {2,  0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {3,  0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {4,  0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {5,  0x00060200u, Glacier::SPRITETYPE_ARRAY_RAW},
            {6,  0x00060200u, Glacier::SPRITETYPE_ARRAY_RAW},
            {8,  0x00060200u, Glacier::SPRITETYPE_ARRAY_RAW},
            {11, 0x01060000u, Glacier::SPRITETYPE_ARRAY_RAW},
            {12, 0x01060000u, Glacier::SPRITETYPE_ARRAY_RAW},
            {13, 0x01060000u, Glacier::SPRITETYPE_ARRAY_RAW},
            {10, 0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {9,  0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {14, 0x00060200u, Glacier::SPRITETYPE_ARRAY_RAW},
            {15, 0x00060200u, Glacier::SPRITETYPE_ARRAY_UV},
            {16, 0x00060200u, Glacier::SPRITETYPE_ARRAY_UV}
        };

        Glacier::RTP::ZDataProperty<uint32_t[128]> SpriteTextures{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint_128,
            .m_Offset = CLASS_PROPERTY(ZSpriteCreator, m_aSpriteTextures)};
    }

    ZSpriteCreator::ZSpriteCreator(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom)
    {
        // PC 0x673A70 constructs only the base; scene loading supplies the textures.
    }

    ZSpriteCreator::~ZSpriteCreator() = default;

    const Glacier::RTP::ZPropertyInfo& ZSpriteCreator::GetProperties() const
    {
        return Info;
    }

    uint32_t ZSpriteCreator::GetObjectId() const
    {
        return m_Id;
    }

    void ZSpriteCreator::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZSpriteCreator::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    bool ZSpriteCreator::RequestCustomDraw()
    {
        // PC slot 48 targets 0x69D5C0, bypassing ZSTDOBJ's geom-control changes.
        return false;
    }

    void ZSpriteCreator::CopyData(const Glacier::ZGEOM*)
    {
        // PC slot 104 targets nullsub_4 (0x6F7550), not ZGEOM::CopyData.
    }

    void ZSpriteCreator::ClassInit()
    {
        // PC 0x673B00 deliberately does not call ZSTDOBJ::ClassInit.
        auto* sceneCom = Glacier::g_pSysInterface->m_pEngineData->GetSceneCom();
        sceneCom->SetVal("rSpriteCreator", GetRef(), Glacier::CCOM_TYPE_REF);
        for (int spriteId = 0; spriteId < 17; ++spriteId)
        {
            const uint32_t textureId = m_aSpriteTextures[spriteId];
            if (!textureId)
                continue;
            uint32_t drawFlags = 0;
            auto spriteType = Glacier::SPRITETYPE_ARRAY_UV;
            for (const auto& descriptor : SpriteDescriptors)
            {
                if (descriptor.m_iSpriteId == spriteId)
                {
                    drawFlags = descriptor.m_lDrawFlags;
                    spriteType = descriptor.m_eSpriteType;
                    break;
                }
            }
            auto& resource = m_aSpriteResources[spriteId];
            resource.m_lPrimitive = Glacier::g_pRenderDll->m_pPrimControl->CreateSpriteArray(
                textureId, drawFlags | 0x10u, spriteType, true);
            const auto* texture = Glacier::g_pRenderDll->GetTexture(textureId);
            resource.m_iWidth = texture->m_usSize[0];
            resource.m_iHeight = texture->m_usSize[1];
        }
    }

    const ZOSD::SSpriteResource* ZSpriteCreator::GetSpriteResources() const
    {
        return m_aSpriteResources;
    }

    const char* ZSpriteCreator::FactoryName = "ZSpriteCreator";
    STATIC_CLASS_VAR_IMPL(ZSpriteCreator, Glacier::RTP::ZPropertyInfo, Info, 0x8155B0,
        (Glacier::RTP::ZPropertyInfo{.First = SpriteTextures,
            .Super = &Glacier::ZSTDOBJ::Info, .Name = nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZSpriteCreator, 0x9B3640, 0x9B3644);
    REGISTER_GLACIER_GEOM_CLASS(ZSpriteCreator, ZSTDOBJ, 0x200453u, 0x9B3690);
}
