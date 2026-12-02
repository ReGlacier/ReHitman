#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZLaserAim.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraScope.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace
    {
        // PC 0x431970 / wrapper 0x4E6980: transpose rotations only, without translation.
        void ToLocalDirection(Glacier::ZBaseGeom* base, Glacier::ZVector3& direction)
        {
            if (auto* parent = base->Parent())
            {
                ToLocalDirection(parent, direction);
                Glacier::vmtmul(direction, base->m_mMat);
            }
        }
        void MuzzleWorld(Glacier::ZItemWeapon& weapon, Glacier::ZMat3x3& mat, Glacier::ZVector3& position)
        {
            Glacier::ZMat3x3 root;
            Glacier::ZVector3 translation;
            weapon.GetFirePosition(&mat, &position);
            weapon.GetItemRootTM(root, translation);
            Glacier::vmmul(position, position, root);
            mat *= root;
            Glacier::vadd(position, translation);
        }
    }

    // PC 0x62F890, including the two distinct dual-weapon laser-ray constructions.
    bool ZHM3WeaponsControl::ControlSpecialWeapons(ZHM3ItemWeapon* weapon, ZHM3ItemTemplateWeapon* itemTemplate)
    {
        if (m_pHitman->IsDoingLinkActions())
            return false;
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (itemTemplate->GetLaserIndicator() && !m_pHitman->IsInScopeMode())
        {
            int32_t ref = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rLaserAim", &ref);
            if (ref)
            {
                auto* laser = static_cast<ZLaserAim*>(Glacier::ZGEOM::RefToPtr(ref));
                auto* scope = m_pHitman->m_pCameraControl->m_pCameraScope;
                Glacier::ZVector3 rightFrom, rightTo, leftFrom, leftTo;
                bool hasLeftRay = false;
                if (!m_pHitman->IsAiming() || m_pHitman->IsFirstPersonCamera())
                {
                    Glacier::ZMat3x3 mat;
                    MuzzleWorld(*weapon, mat, rightFrom);
                    if (m_pHitman->IsFirstPersonCamera() && m_pHitman->IsDualWeaponInBothHands()
                        && m_pHitman->m_fRecoil <= 0.0f)
                    {
                        Glacier::ZVector3 direction(0.0f, 0.0f, 1.0f);
                        scope->CameraGeom()->GetRootVect(direction);
                        Glacier::vaddscalar(rightTo, rightFrom, direction, 4000.0f);
                    }
                    else
                        Glacier::vaddscalar(rightTo, rightFrom, mat.ZAxis(), -4000.0f);
                    if (m_pHitman->IsDualWeaponInBothHands())
                    {
                        MuzzleWorld(*m_pHitman->GetLHandWeapon(), mat, leftFrom);
                        if (m_pHitman->IsFirstPersonCamera() && m_pHitman->m_fRecoil <= 0.0f)
                        {
                            Glacier::ZVector3 direction(0.0f, 0.0f, 1000.0f);
                            scope->CameraGeom()->GetRootPoint(direction);
                            Glacier::vsub(direction, direction, leftFrom);
                            Glacier::vnorm(direction);
                            Glacier::vaddscalar(leftTo, leftFrom, direction, 4000.0f);
                        }
                        else
                            Glacier::vaddscalar(leftTo, leftFrom, mat.ZAxis(), -4000.0f);
                        hasLeftRay = true;
                    }
                }
                else
                {
                    const float recoil = m_pHitman->m_fRecoil * 40.0f;
                    rightFrom = Glacier::ZVector3(0.0f);
                    const bool dual = m_pHitman->IsDualWeaponInBothHands();
                    m_pHitman->GetRootPoint(rightFrom);
                    scope->CameraGeom()->GetLocalPoint(rightFrom);
                    if (dual)
                    {
                        leftFrom = Glacier::ZVector3(15.0f, 0.0f, 0.0f);
                        m_pHitman->GetRootPoint(leftFrom);
                        scope->CameraGeom()->GetLocalPoint(leftFrom);
                        leftFrom.y = 0.0f;
                    }
                    rightFrom.x = rightFrom.y = 0.0f;
                    scope->CameraGeom()->GetRootPoint(rightFrom);
                    rightTo = Glacier::ZVector3(-recoil, recoil, 4000.0f);
                    if (dual)
                    {
                        scope->CameraGeom()->GetRootPoint(leftFrom);
                        leftTo = Glacier::ZVector3(recoil, recoil - 15.0f, 4000.0f);
                    }
                    scope->CameraGeom()->GetRootPoint(rightTo);
                    if (dual)
                    {
                        scope->CameraGeom()->GetRootPoint(leftTo);
                        hasLeftRay = true;
                    }
                }
                laser->AddLine(rightFrom, rightTo);
                if (hasLeftRay)
                    laser->AddLine(leftFrom, leftTo);
            }
        }

        const auto type = weapon->GetHM3ItemType();
        const int id = static_cast<int>(type);
        const bool mayFire = m_Flags.m_bFireWeapon && !m_Flags.m_bFireLock;
        switch (id)
        {
        case 8:
        {
            auto* hit = m_pHitman->m_pSegAimColi->m_pColiGeom;
            if (!hit) return true;
            auto* base = hit->BaseGeom();
            auto* parent = base->ParentGroup();
            if ((base->m_lControl & 0x40000) || (parent->BaseGeom()->m_lControl & 0x40000))
                return true;
            if (hit->FindEvent("MatPosAnim") || hit->FindEvent("SingleDoor")
                || parent->FindEvent("MultiDoor") || hit->FindEvent("WindowNormal"))
                return false;
            const auto position = m_pHitman->m_pSegAimColi->m_vColiPos;
            Glacier::ZVector3 pelvis;
            m_pHitman->GetIKBonePos(m_pHitman->PelvisBoneIndex(), pelvis);
            m_pHitman->GetRootPoint(pelvis);
            const auto normal = m_pHitman->m_pSegAimColi->m_vColiNormal;
            Glacier::ZVector3 towardPlayer;
            Glacier::vsub(towardPlayer, pelvis, position);
            Glacier::vnorm(towardPlayer);
            if (towardPlayer.x * normal.x + towardPlayer.y * normal.y + towardPlayer.z * normal.z <= 0.0f)
                return false;
            Glacier::ZVector3 localDirection;
            Glacier::vsub(localDirection, position, pelvis);
            ToLocalDirection(m_pHitman->BaseGeom(), localDirection);
            Glacier::vnorm(localDirection);
            const bool placeable = Glacier::vdist(pelvis, position) < 100.0f
                && localDirection.z < -0.70700002f && localDirection.y < 0.5f;
            if (game.m_OSD)
                game.m_OSD->SetCrosshair(placeable ? 3 : 1, 0xFFFFFF);
            if (m_Flags.m_bFireWeaponTap && placeable)
                m_pHitman->StartActionPlaceBomb(weapon);
            return true;
        }
        case 9:
            if (m_Flags.m_bFireWeaponTap && !m_Flags.m_bFireLock
                && Glacier::g_pSysInterface->FrameTime.secs > m_ttLastAttackTime.secs + 1024)
                m_pHitman->StartActionActivateRemoteBomb();
            return true;
        case 38:
            if (mayFire && Glacier::g_pSysInterface->FrameTime.secs > m_ttLastAttackTime.secs + 512)
                m_pHitman->StartActionUseSpecialWeapon(weapon, nullptr);
            return true;
        case 37: case 39: case 40: case 41: case 42: case 46: case 47: case 48:
        case 55: case 56: case 60: case 188: case 200: case 201: case 202: case 235:
        case 313: case 314: case 315: case 316: case 317: case 318: case 319:
            if (mayFire) m_pHitman->StartActionMelee(type);
            return true;
        case 57: case 59:
            if (mayFire) m_pHitman->PrepareTwoHandedMelee();
            return true;
        case 51: case 52: case 53: case 54: case 115: case 312:
            break;
        default:
            return false;
        }
        if (m_pHitman->m_Actions.m_bInjecting || m_pHitman->m_Actions.m_fInjectingTime > 0.0f
            || m_pHitman->IsDoingItemActions())
            return true;
        if (game.m_LevelControl && !game.m_LevelControl->CanHitmanUseSyringe(type))
            return true;
        game.m_OSD->ShowCrosshair(true);
        game.m_OSD->SetCrosshair(1, 0xFFFFFF);
        Glacier::COLI coli;
        coli.lp = Glacier::ZVector3(0.0f);
        coli.ln = Glacier::ZVector3(0.0f, 0.0f, 1000.0f);
        m_pHitman->m_pCameraControl->m_pBaseGeom->BaseGeom()->GetRootPointVect(coli.lp, coli.ln);
        auto* base = m_pHitman->BaseGeom();
        const uint32_t control = base->m_lControl & 2;
        base->SetControl(0, control);
        const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &coli, Glacier::GT_StdObjs, 6, -1, true, true);
        base->SetControl(control, 0);
        if (!hit) return true;
        auto* hitGeom = Glacier::ZGEOM::RefToPtr(coli.ColiRef);
        for (auto* targetBase = hitGeom->BaseGeom(); targetBase; targetBase = targetBase->Parent())
        {
            auto* target = targetBase->GetGeom();
            if (target == Glacier::g_pSysInterface->m_pEngineData->m_pRoot)
                return true;
            if (target && target->IsDerivedFrom<Glacier::ZItem>())
            {
                auto* item = static_cast<ZHM3Item*>(target);
                item->Name();
                float height = 0.0f;
                if (CanInfectItem(item, type) && m_pHitman->CanInjectItem(item, height))
                {
                    game.m_OSD->SetCrosshair(3, 0xFFFFFF);
                    if (mayFire)
                        m_pHitman->StartActionInjectItem(weapon, item, height);
                }
                return true;
            }
            if (target && target->IsDerivedFrom<ZHM3Actor>())
            {
                target->BaseGeom()->ParentGroup();
                if (target == Glacier::ZGEOM::RefToPtr(m_pHitman->m_rNearestFrontEnemy)
                    && m_pHitman->CanInjectActor(static_cast<ZHM3Actor*>(target), weapon)
                    && !m_Flags.m_bFireLock
                    && Glacier::g_pSysInterface->FrameTime.secs > m_ttLastAttackTime.secs + 1024)
                {
                    game.m_OSD->SetCrosshair(3, 0xFFFFFF);
                    if (m_Flags.m_bFireWeapon)
                        m_pHitman->StartActionUseSpecialWeapon(weapon, static_cast<ZHM3Actor*>(target));
                }
                return true;
            }
        }
        return true;
    }
}
