#include <Glacier/GUI/XMLInterface/System/ZAddResourcesFrontend.h>

#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    ZAddResourcesFrontend::ZAddResourcesFrontend() = default;

    ZAddResourcesFrontend::~ZAddResourcesFrontend() = default;

    const RTP::ZPropertyInfo& ZAddResourcesFrontend::GetProperties() const
    {
        return ZAddResourcesFrontend::Info;
    }

    void ZAddResourcesFrontend::Init2()
    {
        int resourceGroupRef = 0;
        g_pEngineData->GetSceneCom()->GetVal("rResourceGroup", &resourceGroupRef);

        ZGEOM* pResourceGeom = ZGEOM::RefToPtr(static_cast<ZREF>(resourceGroupRef));
        ZASSERT(pResourceGeom && pResourceGeom->IsDerivedFrom<ZGROUP>());
        if (!pResourceGeom || !pResourceGeom->IsDerivedFrom<ZGROUP>())
        {
            return;
        }

        ZASSERT(m_pBaseGeom);
        if (!m_pBaseGeom)
        {
            return;
        }

        auto* pResourceGroup = static_cast<ZGROUP*>(pResourceGeom);
        auto* pFrontendGroup = static_cast<ZGROUP*>(m_pBaseGeom);

        for (ZBaseGeom* pBaseGeom = pFrontendGroup->m_pGroupFirst;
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
    DEFINE_ROUT_CLASS(
        ZAddResourcesFrontend,
        ZGROUP,
        ZAddResourcesFrontend,
        0,
        1,
        0x00814C6C,
        nullptr,
        ZEventBase);
#   pragma endregion
}
