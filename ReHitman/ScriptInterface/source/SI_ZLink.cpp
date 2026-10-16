#include <SI/SI_Common.h>
#include <SI/SI_ZLink.h>
#include <Glacier/Animation/ZAnimVariationHandle.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace
    {
        Animation::Header* GetScriptAnimHeader(ZLNKOBJ* pLink, anim animId)
        {
            ZAnimVariationHandle handle;
            handle.iIndex = animId;
            const float random = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
            return pLink->GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(pLink->m_iAnimVariationFlags), random);
        }
    }

    void Zlink__Stopallanims(ZREF rLink)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (pLnkObj)
            pLnkObj->StopAllAnims(false);
    }

    void Zlink__Stopubanims(ZREF rLink)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (pLnkObj)
            pLnkObj->StopUBAnims();
    }

    anim Zlink__Getanim(ZREF rLink, const char* name)
    {
        auto* pLnkObj = ZGEOM::RefToPtr(rLink);
        ZASSERT(pLnkObj->IsDerivedFrom<ZLNKOBJ>());
        if (!pLnkObj)
            return 0;
        ZAnimVariationHandle handle;
        const int status = static_cast<ZLNKOBJ*>(pLnkObj)->GetAnimVariationHandle(handle, name);
        if (status > 0)
            return handle.iIndex;
        if (status == 0)
            ZERROR("Couldn't GetAnim %s (required by script on %s)", name, pLnkObj->Name());
        return -1;
    }

    bool Zlink__Checkanimrunning(ZREF rLink, int animId)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        return pLnkObj && pLnkObj->IsAnimationRunning(animId) != nullptr;
    }

    int Zlink__Getnumberofframes(ZREF rLink, anim animId)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (!pLnkObj)
            return -1;
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        return pHeader ? pHeader->Length() : -1;
    }

    int Zlink__Playanimsegment(ZREF rLink, anim animId, int dwmode, float start, float end, float speed)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (!pLnkObj)
            return 0;
        if (animId == static_cast<anim>(-1))
        {
            ZERROR("Invalid animation handle (-1) used by script on %s", pLnkObj->Name());
            return 0;
        }
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        return pLnkObj->PlayAnimSegment(pHeader, dwmode, start, end, speed);
    }

    bool Zlink__Canplayanim(ZREF rLink, anim animId, int segment)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (!pLnkObj)
            return false;
        if (!pLnkObj->IsDerivedFrom<ZIKLNKOBJ>())
        {
            ZERROR("%s is not derived from ZIKLNKOBJ!", pLnkObj->Name());
            return false;
        }
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        if (Animation::instance->ToIndex(pHeader) < 0)
        {
            ZERROR("Invalid animation used by script on %s", pLnkObj->Name());
            return false;
        }
        if (!pHeader)
            return false;
        return static_cast<ZIKLNKOBJ*>(pLnkObj)->CanPlayAnimSegment(
            pHeader, 0.0f, static_cast<float>(pHeader->Length()), static_cast<int16_t>(segment) < 0);
    }

    bool Zlink__Canplayanimsegment(ZREF rLink, anim animId, float start, float end, float blendIn, float blendOut)
    {
        (void)blendIn;
        (void)blendOut;
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (!pLnkObj)
            return false;
        if (!pLnkObj->IsDerivedFrom<ZIKLNKOBJ>())
        {
            ZERROR("%s is not derived from ZIKLNKOBJ!", pLnkObj->Name());
            return false;
        }
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        if (Animation::instance->ToIndex(pHeader) == -1)
        {
            ZERROR("Invalid animation handle (-1) used by script on %s", pLnkObj->Name());
            return false;
        }
        return static_cast<ZIKLNKOBJ*>(pLnkObj)->CanPlayAnimSegment(pHeader, start, end, false);
    }

    int Zlink__Playaniminterpolated(ZREF rLink, anim animId, v3 position, v3 direction, float start, float end, float blendIn, float blendOut, int flags)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (!pLnkObj)
            return 0;
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        const int index = Animation::instance->ToIndex(pHeader);
        if (index == -1)
        {
            ZERROR("Invalid animation handle (-1) used by script on %s", pLnkObj->Name());
            return 0;
        }
        vneg(direction);
        int sequence = 0;
        if (index >= 0)
        {
            // Original float argument order: destination frame, from, to, speed.
            sequence = pLnkObj->PlayAnimSegment(pHeader, flags, end, blendIn, blendOut);
            if (sequence)
            {
                ZMat3x3 matrix;
                createmat(matrix, direction, nullptr);
                pLnkObj->SetActiveAnimDestination(matrix, position, start >= 0.0f ? start : static_cast<float>(pHeader->Length()));
            }
        }
        else
        {
            ZINFO("ZActorIf::PlayAnimInterpolated: script on %s is using ani id's that don't exist", pLnkObj->Name());
        }
        return sequence;
    }

    int Zlink__Setactiveanimdest(ZREF rLink, v3 position, v3 direction, float blendTime)
    {
        vneg(direction);
        ZMat3x3 matrix;
        createmat(matrix, direction, nullptr);
        GetValidLnkObj(rLink)->SetActiveAnimDestination(matrix, position, blendTime);
        return 0;
    }

    int Zlink__Getactiveanimdest(ZREF rLink, v3& position, v3& direction)
    {
        ZMat3x3 matrix;
        const bool result = GetValidLnkObj(rLink)->GetActiveAnimDestination(matrix, position);
        // Both PC and PS2 negate the supplied direction without copying the matrix row.
        vneg(direction);
        return result;
    }

    void Zlink__Lockfacing(ZREF rLink, ZREF rTarget)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (!pLnkObj->IsDerivedFrom<ZIKLNKOBJ>())
        {
            ZERROR("%s is not derived from ZIKLNKOBJ!", pLnkObj->Name());
            return;
        }
        auto* pIKLnkObj = static_cast<ZIKLNKOBJ*>(pLnkObj);
        ZIKCALLBACK callback{};
        callback.lCallBackId = -1;
        if (rTarget && ZBaseGeom::RefToPtr(rTarget))
            pIKLnkObj->SetFacingTarget(rTarget, 0.0f, callback);
        else
            pIKLnkObj->RemoveFacingTarget(0.0f, callback);
    }

    int Zlink__Getmetakeyframenr(ZREF rLink, anim animId, eMeta meta)
    {
        auto* pLnkObj = static_cast<ZLNKOBJ*>(ZGEOM::RefToPtr(rLink));
        if (!pLnkObj)
            return -1;
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        return pHeader ? Animation::instance->GetFrameFromMetaValue(pHeader->m_MetaDataOffset, meta, nullptr) : -1;
    }

    int Zlink__Getmetakeynrframenr(ZREF rLink, anim animId, eMeta meta, int metaIndex)
    {
        if (metaIndex < 0)
            return -1;
        auto* pLnkObj = static_cast<ZLNKOBJ*>(ZGEOM::RefToPtr(rLink));
        if (!pLnkObj)
            return -1;
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        if (!pHeader || !Animation::instance)
            return -1;
        const auto* keys = Animation::instance->GetMetaKeyData(pHeader->m_MetaDataOffset);
        const uint32_t count = Animation::instance->GetMetaKeyDataLength(pHeader->m_MetaDataOffset);
        if (static_cast<uint32_t>(metaIndex) >= count)
            return -1;
        int match = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            if (keys[i].lValue == static_cast<uint32_t>(meta))
            {
                if (match == metaIndex)
                    return static_cast<int>(keys[i].lFrame);
                ++match;
            }
        }
        return -1;
    }

    bool Zlink__Getanimendpoint(ZREF rLink, anim animId, ZREF rBase, v3& endpoint)
    {
        auto* pBase = ZGEOM::RefToPtr(rBase);
        auto* pLnkObj = static_cast<ZLNKOBJ*>(ZGEOM::RefToPtr(rLink));
        if (!pLnkObj)
            return false;
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        if (!pBase || !pHeader)
            return false;
        ZVector3 point{ pHeader->m_CycleDist };
        pBase->GetRootPoint(point);
        endpoint = point;
        return true;
    }

    int Zlink__Getmetakeyframenrfrommetastring(ZREF rLink, anim animId, const char* meta)
    {
        auto* pLnkObj = static_cast<ZLNKOBJ*>(ZGEOM::RefToPtr(rLink));
        if (!pLnkObj)
            return -1;
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        return pHeader ? Animation::instance->GetFrameFromMetaString(pHeader->m_MetaDataOffset, meta, 0) : -1;
    }

    void Zlink__Setholdweaponubanim(ZREF rLink, anim animId)
    {
        auto* pLnkObj = GetValidLnkObj(rLink);
        if (!pLnkObj)
            return;
        auto* pHeader = GetScriptAnimHeader(pLnkObj, animId);
        if (Animation::instance->ToIndex(pHeader) == -1)
        {
            ZERROR("Invalid animation handle (-1) used by script on %s", pLnkObj->Name());
            return;
        }
        static_cast<ZActor*>(pLnkObj)->SetHoldWeaponUBAnim(pHeader);
    }
}
