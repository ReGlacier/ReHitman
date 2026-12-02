#include <Glacier/GUI/XMLInterface/System/ZAddResourcesBriefing.h>

#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    ZAddResourcesBriefing::ZAddResourcesBriefing() = default;

    ZAddResourcesBriefing::~ZAddResourcesBriefing() = default;

    const RTP::ZPropertyInfo& ZAddResourcesBriefing::GetProperties() const
    {
        return ZAddResourcesBriefing::Info;
    }

    ZEventBase::EEventPriority ZAddResourcesBriefing::GetEventPriority()
    {
        return PRIORITY_AboveNormal;
    }

    void ZAddResourcesBriefing::Init2()
    {
        int resourceGroupRef = 0;
        g_pEngineData->GetSceneCom()->GetVal("rResourceGroup", &resourceGroupRef);

        ZGEOM* pResourceGeom = ZGEOM::RefToPtr(static_cast<ZREF>(resourceGroupRef));
        if (!pResourceGeom)
        {
            return;
        }

        ZASSERT(m_pBaseGeom);
        if (!m_pBaseGeom)
        {
            return;
        }

        auto* pResourceGroup = static_cast<ZGROUP*>(pResourceGeom);
        auto* pBriefingGroup = static_cast<ZGROUP*>(m_pBaseGeom);

        for (ZBaseGeom* pBaseGeom = pBriefingGroup->m_pGroupFirst;
             ForGroupsCheck(pBaseGeom);
             pBaseGeom = pBaseGeom->Next())
        {
            auto* pSourceGroup = static_cast<ZGROUP*>(pBaseGeom->GetGeom());
            const char* pszName = pBaseGeom->Name();
            if (!pszName)
            {
                pszName = "<NONAME>";
            }

            ZGEOM* pDestinationGeom = pResourceGroup->FindGeom(pszName, nullptr);
            if (!pDestinationGeom)
            {
                continue;
            }

            ZASSERT(pDestinationGeom->IsDerivedFrom<ZGROUP>());
            if (!pDestinationGeom->IsDerivedFrom<ZGROUP>())
            {
                continue;
            }

            auto* pDestinationGroup = static_cast<ZGROUP*>(pDestinationGeom);
            while (pSourceGroup->m_pGroupFirst)
            {
                pDestinationGroup->AttachGeom(pSourceGroup->m_pGroupFirst->GetGeom(), true);
            }
        }
    }

#   pragma region " --- RTTI --- "
    DEFINE_ROUT_CLASS_NAMED(
        ZAddResourcesBriefing,
        ZGROUP,
        ZAddResourcesBriefing,
        0,
        1,
        0x00814C78,
        nullptr,
        ZEventBase,
        nullptr);
#   pragma endregion
}
