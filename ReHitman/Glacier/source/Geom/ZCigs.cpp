#include <Glacier/Geom/ZCigs.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>



namespace Glacier
{
    ZCigs::~ZCigs() = default;

    ZCigs::ZCigs(const char* psName, ZBaseGeom* pBaseGeom)
        : ZAllocMany(psName, pBaseGeom)
    {
    }

    ZREF ZCigs::GetCig(ZREF& rCig)
    {
        if (m_iNumFree <= 0)
            return 0;

        auto* pCigs = static_cast<ZGROUP*>(AllocOne(g_pEngineData->m_pRoot, false));
        if (!pCigs)
            return 0;

        pCigs->MakeActiveRecursive();
        ZREF rItem = 0;
        for (auto* pBase = pCigs->FirstChild(); pBase; pBase = pBase->Next())
        {
            auto* pGeom = pBase->GetGeom();
            if (pGeom->IsDerivedFrom<ZParticleEmitter>())
                rCig = pGeom->GetRef();
            else if (pGeom->IsDerivedFrom<Hitman::ZHM3Item>())
                rItem = pGeom->GetRef();
            else
                ZASSERT(false);
        }
        return rItem;
    }

    void ZCigs::FreeCig(ZREF rCig)
    {
        for (int i = 0; i < m_iNumObjects; ++i)
        {
            auto* pCigs = m_pFreeObjects[i];
            if (pCigs->FirstChild()->GetGeom()->GetRef() == rCig)
            {
                pCigs->Free(true);
                return;
            }
        }
    }

    const RTP::ZPropertyInfo& ZCigs::GetProperties() const
    {
        return ZCigs::Info;
    }

    uint32_t ZCigs::GetObjectId() const
    {
        return ZCigs::m_Id;
    }

    void ZCigs::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZCigs::m_Id;
        mask = ZCigs::m_Mask;
    }

    ZGEOMCLASSINFO* ZCigs::GetOldClassInfo() const
    {
        return ZCigs::m_OldClassInfo;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZCigs,
        ZAllocMany,
        0x009B08E8,
        "ZCigs",
        0x00770154,
        nullptr,
        0x0080F208,
        0x009B0898,
        0x009B089C
    );
#   pragma endregion
}
