#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>

namespace Hitman
{
    bool ZHitman3::GetHideInThisView() const { return !m_bVisibleToCameraUpdate; }
    bool ZHitman3::IsInCutsequence()
    {
        const bool dialog = GetDialog();
        return dialog | (Glacier::g_pSysInterface->WindowFirst->m_lInCutSequence != 0) | m_bCutSequence;
    }
    void ZHitman3::DisableControls(bool keepSecondaryActionMenu)
    {
        Glacier::ZPlayer::DisableControls();
        m_bUseAction = false; // PC writes +0x779, not the input-active byte.
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->Disable(keepSecondaryActionMenu);
    }
    Glacier::Animation::ActiveAnimation* ZHitman3::ActivateAnimSegmentWithCameraBone(
        Glacier::Animation::Header* header, int mode, float first, float last, float speed)
    {
        auto* animation = Glacier::ZLNKOBJ::ActivateAnimSegment(header, mode, first, last, speed);
        if (header->HasBone(Glacier::Animation::instance, static_cast<Glacier::EBoneID>(57)))
            m_pCameraControl->SetAndActivatePositionalCameraFollowCameraBone(this, animation);
        return animation;
    }
    Glacier::ZAction* ZHitman3::GetNearestActionObject()
    {
        // PC 0x5F3D30 returns an action, not a geom. iOS corroborates the corrupted
        // PC decompiler locals; weighting, stale-ref removal and exclusions are PC.
        Glacier::ZMat3x3 matrix{};
        Glacier::ZVector3 position{};
        GetRootCenter(matrix, position);
        auto* items = GetNearItems();
        if (!items) return nullptr;
        Glacier::ZAction* best = nullptr;
        float bestWeight = -1.0e38f;
        Glacier::RefRun run;
        items->RunInitNxtRef(&run);
        for (auto ref = items->RunNxtRef(&run); run; ref = items->RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (!geom) { items->RunDelRef(&run); continue; }
            if (GetRHandItem() == geom || GetLHandItem() == geom || (geom->BaseGeom()->m_lControl & 0x800u)) continue;
            Glacier::ActionArray* actions = nullptr;
            geom->SendCommand(m_msgAction_GetActionList, &actions, this);
            if (!actions) continue;
            Glacier::ZVector3 center;
            geom->GetCen(center);
            geom->GetRootPoint(center);
            auto direction = position - center;
            const float inverseDistance = 1.0f / (direction.Length() + 0.000000001f);
            const float facing = Glacier::vdot(direction, matrix.Row(0)) * inverseDistance;
            auto* itemGeom = geom;
            if (!itemGeom->IsDerivedFrom<Glacier::ZItem>())
            {
                auto* parent = geom->BaseGeom()->ParentGroup();
                if (parent && parent->IsDerivedFrom<Glacier::ZItem>()) itemGeom = parent;
            }
            if (itemGeom->IsDerivedFrom<Glacier::ZItem>())
            {
                Glacier::ZMat3x3 unusedMatrix;
                Glacier::ZVector3 unusedPosition;
                static_cast<Glacier::ZItem*>(itemGeom)->GetMainMatPos(unusedMatrix.data, unusedPosition.Get(), 25);
                itemGeom->GetRootMatPos(unusedMatrix, unusedPosition);
            }
            for (uint32_t i = 0; i < actions->Count(); ++i)
            {
                auto* action = *actions->Get(i);
                if (!action || (action->m_lActionControl & 7u)
                    || action->m_eType == Glacier::AT_PICKUP || action->m_eType == Glacier::AT_CLOTHES) continue;
                const float weight = static_cast<float>(action->m_lPriority) * inverseDistance * facing;
                if (weight > bestWeight) { bestWeight = weight; best = action; }
            }
        }
        return best;
    }
}
