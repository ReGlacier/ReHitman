#include <SI/SI_Common.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Geom/ZCigs.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/System/ZSysInterface.h>


namespace Glacier
{
    ZGEOM* GetGeom(ZREF rGeom)
    {
        ZGEOM* pGeom = ZGEOM::RefToPtr(rGeom);
        if (!pGeom)
        {
            ZWARN1("ERROR: couldn't convert ref to pointer, in ZGeom.si, You probably called an interface function with a Null ref");
            return nullptr;
        }

        if (pGeom->IsDerivedFrom<ZGEOM>())
        {
            return pGeom;
        }

        ZWARN1("ERROR: %s isn't derived from ZGeom", pGeom->Name());
        return nullptr;
    }

    ZLNKWHANDS* GetValidIKLnkObj(ZREF rObj)
    {
        ZGEOM* pObj = ZGEOM::RefToPtr(rObj);
        if (!pObj)
        {
            ZWARN2("WARNING: Unable to locate actor");
            return nullptr;
        }

        if (!pObj->IsDerivedFrom<ZLNKWHANDS>())
        {
            ZWARN2("WARNING: Object %s is not an ZGT_ZLNKWHANDS", pObj->Name());
            return nullptr;
        }

        return static_cast<ZLNKWHANDS*>(pObj);
    }

    ZLNKOBJ* GetValidLnkObj(ZREF rObj)
    {
        ZGEOM* pObj = ZGEOM::RefToPtr(rObj);
        if (!pObj)
        {
            ZWARN1("ERROR: couldn't convert ref to pointer, in tracklink.si, shouldn't happen, jmw");
            return nullptr;
        }

        if (!pObj->IsDerivedFrom<ZLNKOBJ>())
        {
            ZWARN1("ERROR: %s isn't derived from ZLINKOBJ", pObj->BaseGeom()->ParentGroup()->Name());
            return nullptr;
        }

        return static_cast<ZLNKOBJ*>(pObj);
    }

    ZItem* GetValidItem(ZREF rItem)
    {
        ZGEOM* pItem = ZGEOM::RefToPtr(rItem);
        if (!pItem)
        {
            ZWARN2("WARNING: GetValidItem -> Unable to locate object");
            return nullptr;
        }

        if (!pItem->IsDerivedFrom<ZItem>())
        {
            ZWARN2("WARNING: Object %s is not an ZItem", pItem->Name());
            return nullptr;
        }

        return static_cast<ZItem*>(pItem);
    }

    // PC 0x59C70A/0x59C91C set AL=1; the wrong-hand exit at 0x59C93C clears AL.
    bool SlipItemFromHand(ZLNKWHANDS* pActor, ZItem* pItem, bool noImpactEvent)
    {
        ZASSERT(pActor);
        ZASSERT(pItem);

        if (pItem == pActor->GetLHandItem())
        {
            pActor->AttachLHandItem(0);
        }
        else if (pItem == pActor->GetRHandItem())
        {
            pActor->AttachRHandItem(0);
        }
        else
        {
            ZASSERT(false);
            return false;
        }

        if (pItem->BaseGeom()->ParentGroup()->IsDerivedFrom<ZCigs>())
            return true;

        ZMat3x3 matrix;
        ZVector3 position;
        pItem->GetRootTM(matrix, position);
        pItem->SetItemOwner(0, pActor->GetOwner(false), true, true);
        pItem->SetRootTM(matrix, position);

        auto* itemTemplate = pItem->GetItemTemplate();
        uint32_t material;
        if (itemTemplate)
            material = itemTemplate->GetMaterial();
        auto* rigidBody = pItem->AddEvent("ZGEOM_QRigidBody");
        auto* engineData = g_pSysInterface->m_pEngineData;
        if (itemTemplate)
        {
            const auto message = engineData->RegisterZMsg("SetMaterial", 0, __FILE__, __LINE__);
            rigidBody->Call(32, &material, message);
        }

        bool sendImpactEvent = !noImpactEvent && (!itemTemplate || itemTemplate->m_bSendImpactEvent);
        if (!sendImpactEvent)
        {
            const auto message = engineData->RegisterZMsg("SendImpactEvent", 0, __FILE__, __LINE__);
            rigidBody->Call(32, &sendImpactEvent, message);
        }

        SRigidBodyVelocity velocity;
        pItem->GetRootTM(velocity.m_mOldMat, velocity.m_vOldPos);
        velocity.m_mMat = velocity.m_mOldMat;
        velocity.m_vPos = velocity.m_vOldPos;
        const double elapsed = static_cast<double>(g_pSysInterface->FrameTime.secs
            - g_pSysInterface->PreFrameTime.secs) * 0.0009765625;
        velocity.m_fTime = static_cast<float>(elapsed * elapsed);
        const ZVector3 gravity(0.0f, -4.9f, 0.0f);
        vaddscalar(velocity.m_vPos.Get(), velocity.m_vOldPos.Get(), gravity.Get(), velocity.m_fTime);
        auto message = engineData->RegisterZMsg("SetVelocity", 0, __FILE__, __LINE__);
        rigidBody->Call(32, &velocity, message);
        message = engineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        rigidBody->Call(32, nullptr, message);
        return true;
    }

}
