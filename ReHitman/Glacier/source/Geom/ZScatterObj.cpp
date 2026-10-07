#include <Glacier/Geom/ZScatterObj.h>

#include <Glacier/Render/Prim/SPrimObjectScatter.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>

#include <cmath>


namespace Glacier
{
    // PC 0x5224D0.
    ZScatterObj::ZScatterObj(const char* psName, ZBaseGeom* pBaseGeom)
        : ZSTDOBJ(psName, pBaseGeom)
    {
    }

    // PC 0x5224A0.
    ZScatterObj::~ZScatterObj() = default;

    // PC 0x522480.
    const RTP::ZPropertyInfo& ZScatterObj::GetProperties() const
    {
        return ZScatterObj::Info;
    }

    // PC 0x522530.
    uint32_t ZScatterObj::GetObjectId() const
    {
        return ZScatterObj::m_Id;
    }

    // PC 0x522540.
    void ZScatterObj::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZScatterObj::m_Id;
        mask = ZScatterObj::m_Mask;
    }

    // PC 0x522490.
    ZGEOMCLASSINFO* ZScatterObj::GetOldClassInfo() const
    {
        return ZScatterObj::m_OldClassInfo;
    }

    // PC 0x522580.
    void ZScatterObj::CalcCenSize()
    {
        const uint32_t lPrim = BaseGeom()->m_lPrim;
        if (!lPrim)
        {
            SetCen(ZVector3(0.0f, 0.0f, 0.0f));
            SetSize(ZVector3(50.0f, 50.0f, 50.0f));
            SetRadius(51.0f);
            return;
        }

        ZASSERT(g_pRenderDll != nullptr);
        ZASSERT(g_pRenderDll->m_pPrimControl != nullptr);
        const ZPrimControlBase* pPrimControl = g_pRenderDll->m_pPrimControl;

        // The PC scatter wrapper stores a second-level handle at dword 6; that
        // record's first dword points at the SPrimObjectScatter payload.
        const auto* pWrapper = static_cast<const uint32_t*>(pPrimControl->GetPrimData(lPrim));
        ZASSERT(pWrapper != nullptr);
        const auto* pPayloadHandle = static_cast<const uint32_t*>(pPrimControl->GetPrimData(pWrapper[6]));
        ZASSERT(pPayloadHandle != nullptr);
        const auto* pScatter = static_cast<const SPrimObjectScatter*>(pPrimControl->GetPrimData(pPayloadHandle[0]));
        ZASSERT(pScatter != nullptr);

        SetCen(pScatter->vCen);
        SetSize(pScatter->vSize);
        SetRadius(std::sqrt(
            pScatter->vSize.x * pScatter->vSize.x +
            pScatter->vSize.y * pScatter->vSize.y +
            pScatter->vSize.z * pScatter->vSize.z) + 1.0f);
    }

#   pragma region " --- RTTI --- "
    DECLARE_GEOM_CLASS_IMPL(
        ZScatterObj,   // ClassName
        ZSTDOBJ,       // BaseClass
        0x0099C6C8,    // OldClassInfoAddr
        "ZScatterObj", // FactoryName
        0x00775F9C,    // FactoryNameAddr
        nullptr,       // FirstProperty (PC Info.First == nullptr)
        0x0080E3A8,    // PropertiesAddr
        0x0099C6C0,    // IdAddr
        0x0099C6C4     // MaskAddr
    );
#   pragma endregion
}
