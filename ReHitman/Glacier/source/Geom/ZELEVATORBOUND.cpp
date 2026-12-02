#include <Glacier/Geom/ZELEVATORBOUND.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>

#include <cmath>
#include <cstring>

namespace Glacier
{
    ZELEVATORBOUND::ZELEVATORBOUND(const char* pName, ZBaseGeom* pBaseGeom)
        : ZSTDOBJ(pName, pBaseGeom),
          m_bHasTopBox(false),
          m_vTopBoxSize(),
          m_vTopBoxCenter()
    {
    }

    // PC 0x5DE080.
    bool ZELEVATORBOUND::PostLoad(ISerializerStream&)
    {
        BaseGeom()->SetControl(0x2000, 0xFF);
        return true;
    }

    // PC 0x5DE010.
    const RTP::ZPropertyInfo& ZELEVATORBOUND::GetProperties() const
    {
        return Info;
    }

    uint32_t ZELEVATORBOUND::GetObjectId() const
    {
        return m_Id;
    }

    void ZELEVATORBOUND::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    ZGEOMCLASSINFO* ZELEVATORBOUND::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    eGlobalTreeType ZELEVATORBOUND::GetBoundTreeType() const
    {
        return eGlobalTreeType::GT_None;
    }

    // PC 0x5DE0C0.
    void ZELEVATORBOUND::CalcCenSize()
    {
        ZSTDOBJ::CalcCenSize();

        ZGROUP* pElevatorGroup = BaseGeom()->ParentGroup();
        while (pElevatorGroup && pElevatorGroup != g_pEngineData->m_pRoot)
        {
            if ((pElevatorGroup->BaseGeom()->m_lControl & 0x40000) != 0
                || pElevatorGroup->FindEvent("ElevatorHouse"))
            {
                break;
            }
            pElevatorGroup = pElevatorGroup->BaseGeom()->ParentGroup();
        }

        if (!pElevatorGroup)
            return;

        ZBaseGeom* pCurrent = pElevatorGroup->BaseGeom();
        while (pCurrent)
        {
            ZGEOM* pGeom = pCurrent->GetGeom();
            const char* pName = pCurrent->m_Name ? pCurrent->m_Name : "<NONAME>";
            if (pGeom && std::strcmp(pName, "hatch") == 0)
            {
                m_bHasTopBox = true;
                m_vTopBoxSize = BaseGeom()->m_vSize;
                m_vTopBoxSize.y = 50.0f;
                m_vTopBoxCenter = BaseGeom()->m_vCen;
                m_vTopBoxCenter.y = BaseGeom()->m_vSize.y * 2.0f + 50.0f;

                ZVector3 size = BaseGeom()->m_vSize;
                ZVector3 center = BaseGeom()->m_vCen;
                size.y += 50.0f;
                center.y += 50.0f;
                SetRadius(std::sqrt(size.x * size.x + size.y * size.y + size.z * size.z) + 1.0f);
                SetSize(size);
                SetCen(center);
                return;
            }
            pElevatorGroup->RecurGetNext(&pCurrent);
        }
    }

    STATIC_CLASS_VAR_IMPL(ZELEVATORBOUND, const char*, FactoryName, 0x0078D79C, "ZELEVATORBOUND");
    STATIC_CLASS_VAR_IMPL(ZELEVATORBOUND, RTP::ZPropertyInfo, Info, 0x0080FE3C,
        (RTP::ZPropertyInfo{nullptr, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZELEVATORBOUND, 0x009B0948, 0x009B094C);
    REGISTER_GLACIER_GEOM_CLASS(ZELEVATORBOUND, ZSTDOBJ, ZELEVATORBOUND::m_TypeId, 0x009B09A0);
}
