#include <BloodMoney/Game/UI/ZGUITool.h>

#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/SPrimDrawSetup.h>
#include <Glacier/Render/Prim/SPrimHeaderStrip.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Prim/ZPrimHandle.h>
#include <Glacier/ZUniAssert.h>
#include <cstddef>

RE_VERIFY_OFFSET(Glacier::SPrimHeader, lType, 0x02);
RE_VERIFY_OFFSET(Glacier::SPrimDrawSetup, lTempHeader, 0x18);
RE_VERIFY_OFFSET(Glacier::SPrimObjectHeader, vMin, 0x20);
RE_VERIFY_OFFSET(Glacier::SPrimObjectHeader, vMax, 0x2C);
RE_VERIFY_OFFSET(Glacier::SPrimHeaderStrip, vMax, 0x20);
RE_VERIFY_OFFSET(Glacier::SPrimHeaderStrip, vMin, 0x2C);

namespace Hitman
{
    void ZGUITool::GetCenSize(Glacier::ZGEOM* pGeom, Glacier::ZVector3& vCenter, Glacier::ZVector3& vSize)
    {
        using namespace Glacier;

        auto* pBaseGeom = pGeom->BaseGeom();
        if (pGeom->IsDerivedFrom<ZItem>() && static_cast<ZItem*>(pGeom)->GetItemTemplate())
        {
            pBaseGeom = static_cast<ZItem*>(pGeom)->GetItemTemplate()->BaseGeom();
        }

        auto* pPrimControl = ZPrimControlBase::Instance();
        const void* pData = pPrimControl->GetPrimData(pBaseGeom->m_lPrim);
        if (!pData)
        {
            return;
        }

        ZVector3 vMin, vMax;
        switch (static_cast<const SPrimHeader*>(pData)->lType)
        {
        case PTOBJECTHEADER:
        {
            const auto* pObject = static_cast<const SPrimObjectHeader*>(pData);
            vMin = pObject->vMin;
            vMax = pObject->vMax;
            break;
        }
        case PTSTRIP:
        case PTSTRIPBONES:
        case PTDOT3STRIP:
        {
            ZPrimHandle handle;
            handle.m_lHandleValue = pBaseGeom->m_lPrim;
            const auto* pDrawSetup = handle.Get<SPrimDrawSetup>();
            // PC's SPrimInfo::PAD18_PrimId is the existing draw setup's lTempHeader.
            const auto* pStrip = static_cast<const SPrimHeaderStrip*>(pPrimControl->GetPrimData(pDrawSetup->lTempHeader));
            vMin = pStrip->vMin;
            vMax = pStrip->vMax;
            break;
        }
        default:
            ZASSERT(false);
            return;
        }

        vSize = (vMax - vMin) * 0.5f;
        vCenter = (vMin + vMax) * 0.5f;
        pBaseGeom->GetRootPoint(vCenter);
        pBaseGeom->GetRootVect(vSize);
    }
}
