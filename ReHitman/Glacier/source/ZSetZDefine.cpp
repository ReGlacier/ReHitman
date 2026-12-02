#include <Glacier/ZSetZDefine.h>

#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    ZSetZDefine::ZSetZDefine() = default;
    ZSetZDefine::~ZSetZDefine() = default;

    // PC 0x53B840.
    const RTP::ZPropertyInfo& ZSetZDefine::GetProperties() const
    {
        return Info;
    }

    const RTP::ZPropertyInfo& ZSetZDefine::Properties()
    {
        return Info;
    }

    // PC 0x53B7C0.
    void ZSetZDefine::CopyData(const ZEventBase* pSource)
    {
        const ZSetZDefine* pSetZDefine = static_cast<const ZSetZDefine*>(pSource);
        m_bUseParent = pSetZDefine->m_bUseParent;
        m_pszOptionalName = pSetZDefine->m_pszOptionalName;
    }

    // PC 0x53B350.
    void ZSetZDefine::Init()
    {
        ZASSERT(m_pBaseGeom != nullptr);

        ZGEOM* pValueGeom = m_pBaseGeom;
        if (m_bUseParent)
            pValueGeom = m_pBaseGeom->BaseGeom()->ParentGroup();

        const char* pszOptionalName = m_pszOptionalName;
        const char* pszName = pszOptionalName && *pszOptionalName
            ? pszOptionalName
            : m_pBaseGeom->Name();

        CCom* pSceneCom = g_pEngineData->GetSceneCom();
        pSceneCom->SetVal(pszName, pValueGeom->GetRef(), CCOM_TYPE_REF);

        Remove();
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZDataProperty<ZRTString> OptionalName{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_pszOptionalName", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZSetZDefine, m_pszOptionalName)};

        static RTP::ZDataProperty<bool> UseParent{
            .m_Node = {.m_Next = OptionalName, .m_Name = "m_bUseParent", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSetZDefine, m_bUseParent)};
    }

    DEFINE_ROUT_CLASS(
        ZSetZDefine,
        ZGEOM,
        ZSetZDefine,
        0x200,
        0,
        0x00814D28,
        cProperties::UseParent,
        ZEventBase
    );
#   pragma endregion
}
