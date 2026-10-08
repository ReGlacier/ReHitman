#include <Glacier/ZStartAnim.h>

#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    ZStartAnim::ZStartAnim() = default;
    ZStartAnim::~ZStartAnim() = default;

    // PC 0x500430.
    const RTP::ZPropertyInfo& ZStartAnim::GetProperties() const
    {
        return Info;
    }

    const RTP::ZPropertyInfo& ZStartAnim::Properties()
    {
        return Info;
    }

    // PC 0x500150.
    void ZStartAnim::Init()
    {
        if (m_rStartPos.GetRef())
        {
            ZGEOM* pStartPos = ZGEOM::RefToPtr(m_rStartPos.GetRef());
            if (pStartPos)
            {
                ZMat3x3 rootMat;
                ZVector3 rootPos;
                pStartPos->GetRootTM(rootMat, rootPos);

                ZASSERT(m_pBaseGeom);
                ZGROUP* pParent = m_pBaseGeom->BaseGeom()->ParentGroup();
                pParent->SetRootTM(rootMat, rootPos);
            }
        }

        ZASSERT(m_pBaseGeom);
        ZLNKOBJ* pLnkObj = static_cast<ZLNKOBJ*>(m_pBaseGeom);
        const char* pszName = m_pszName;
        Animation::Header* pAnim = m_bUseAnimHandle
            ? pLnkObj->GetAnimHeaderFromHandleName(pszName)
            : pLnkObj->GetAnim(pszName);

        pLnkObj->PlayAnimSegment(pAnim, 5, 0.0f, -1.0f, m_fSpeed);
        Remove();
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZDataProperty<float> Speed{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_fSpeed", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZStartAnim, m_fSpeed)};

        static RTP::ZDataProperty<bool> UseAnimHandle{
            .m_Node = {.m_Next = Speed, .m_Name = "m_bUseAnimHandle", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZStartAnim, m_bUseAnimHandle)};

        static RTP::ZDataProperty<ZRTString> Name{
            .m_Node = {.m_Next = UseAnimHandle, .m_Name = "m_pszName", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZStartAnim, m_pszName)};

        static RTP::ZDataProperty<ZGEOMREF> StartPos{
            .m_Node = {.m_Next = Name, .m_Name = "m_rStartPos", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = CLASS_PROPERTY(ZStartAnim, m_rStartPos)};
    }

    DEFINE_ROUT_CLASS(
        ZStartAnim,
        ZLNKOBJ,
        StartAnim,
        0,
        0,
        0x008080D0,
        cProperties::StartPos,
        ZEventBase
    );
#   pragma endregion
}
