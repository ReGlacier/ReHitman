#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBody.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBundle.h>
#include <BloodMoney/Game/Actions/ZHitmanActionBalconyJump.h>
#include <BloodMoney/Game/ZPlaceItemToPos.h>
#include <BloodMoney/Game/Actions/ZHM3ActionControlActions.h>
#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/OnLevel/CBodyContainer.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/ZPlaceBomb.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Prim/ZPrimHandle.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Hitman
{

    namespace GuiActions
    {
        // Keep the float store before acos, as in PC 0x5F4870/0x5F49E0.
        double AngleDegrees(double dot)
        {
            const float storedDot = static_cast<float>(dot);
            const double angle = dot > 1.0 ? 0.0
                : storedDot >= -1.0f ? std::acos(static_cast<double>(storedDot)) : 3.1415927f;
            return angle * 57.295776f;
        }
    }

    namespace
    {
        using namespace Glacier;

        ZHM3GameData& Game() { return *static_cast<ZHM3GameData*>(g_pGameData); }
        bool OnGuide(ZHitman3& hitman)
        {
            return hitman.GetActiveMovementType() == 17 || hitman.GetActiveMovementType() == 18;
        }
        ZVector3 Origin(const ZGEOM& geom)
        {
            ZVector3 position(0.0f, 0.0f, 0.0f);
            geom.GetRootPoint(position);
            return position;
        }
        ZVector3 Center(const ZGEOM& geom)
        {
            ZVector3 position;
            geom.GetCen(position);
            geom.GetRootPoint(position);
            return position;
        }
        void BoneWorld(ZIKLNKOBJ& geom, int bone, ZVector3& position)
        {
            geom.GetIKBonePos(bone, position);
            geom.GetRootPoint(position);
        }
        void PelvisWorld(ZHitman3& hitman, ZMat3x3& matrix, ZVector3& position)
        {
            hitman.GetIKBoneMatPos(hitman.PelvisBoneIndex(), matrix, position);
            hitman.GetRootMatPos(matrix, position);
        }
        bool Trace(COLI& collision, int mask)
        {
            return g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                &collision, GT_StdObjs, mask, -1, true, false);
        }
        bool ActorDeadOrUnconscious(ZHM3Actor& actor)
        {
            return actor.IsDead() || static_cast<int>(actor.GetActorState()) == 2;
        }

        // PC 0x64B500: world-space primitive bounds, including the main-state geom.
        void ItemBounds(ZGEOM& geom, ZVector3& center, ZVector3& size)
        {
            auto* base = geom.IsDerivedFrom<ZItem>()
                ? static_cast<ZItem&>(geom).GetMain()->BaseGeom() : geom.BaseGeom();
            auto* primitives = ZPrimControlBase::Instance();
            const auto* data = static_cast<const SPrimObjectHeader*>(primitives->GetPrimData(base->m_lPrim));
            ZASSERT(data);
            const auto* bounds = data;
            if (data->lType <= 1)
            {
                ZPrimHandle handle{{base->m_lPrim}};
                const auto* object = handle.Get<SPrimObjectHeader>();
                bounds = static_cast<const SPrimObjectHeader*>(primitives->GetPrimData(object->lObjectTable));
            }
            else
                ZASSERT(data->lType == 7);
            center = (bounds->vMin + bounds->vMax) * 0.5f;
            size = data->lType <= 1 ? (bounds->vMin - bounds->vMax) * 0.5f
                : (bounds->vMax - bounds->vMin) * 0.5f;
            base->GetRootPoint(center);
            base->GetRootVect(size);
        }

        bool PickupPoint(ZAction& action, ZGEOM*& item, ZVector3& point, bool primitiveBounds)
        {
            auto* object = action.m_pBaseGeom;
            ZASSERT(object);
            item = object;
            if (object->IsDerivedFrom<ZItem>())
            {
                if (primitiveBounds && static_cast<int>(ZHM3ItemTool::GetHM3Type(static_cast<ZItem*>(object))) == 195)
                {
                    ZVector3 size;
                    ItemBounds(*object, point, size);
                }
                else
                    object->GetCen(point);
                // PC applies this even after the special primitive-bounds helper.
                object->GetRootPoint(point);
            }
            else if (auto* parent = object->BaseGeom()->ParentGroup(); parent && parent->IsDerivedFrom<ZItem>())
            {
                item = parent;
                point = Center(*parent);
            }
            else
            {
                if (!ZGEOM::RefToPtr(action.UserData)) return false;
                ZMat3x3 matrix;
                mreset(matrix);
                point = ZVector3(0.0f, 0.0f, 0.0f);
                if (object->IsDerivedFrom<ZIKLNKOBJ>())
                {
                    auto& linked = static_cast<ZIKLNKOBJ&>(*object);
                    linked.GetIKBoneMatPos(linked.PelvisBoneIndex(), matrix, point);
                    if (object->IsDerivedFrom<ZHM3Actor>() && static_cast<ZHM3Actor*>(object)->m_eBodyPosition == eLyingDown)
                        point.y += 20.0f;
                }
                object->GetRootMatPos(matrix, point);
                item = ZGEOM::RefToPtr(action.UserData);
            }
            if (!item) return false;
            auto* itemTemplate = item->IsDerivedFrom<ZItemTemplate>() ? static_cast<ZItemTemplate*>(item)
                : static_cast<ZItem*>(item)->GetItemTemplate();
            return action.m_eType != AT_PICKUP || (itemTemplate && itemTemplate->GetItemHands() != IH_NONE);
        }

        // PC 0x5F40A0.
        bool InsidePickupSphere(ZHitman3& hitman, ZAction& action)
        {
            ZGEOM* item;
            ZVector3 position;
            if (!PickupPoint(action, item, position, false)) return false;
            hitman.GetLocalPoint(position);
            if (std::fabs(position.z) > 30.0 || std::fabs(position.x) > 30.0 || position.y <= 0.0f)
                return false;
            const double height = hitman.GetCenterHeight();
            return height + height - 30.0 > position.y;
        }

        // PC 0x5F4870.
        bool InFront(ZHitman3& hitman, ZAction& action, float degrees)
        {
            auto direction = Origin(*action.m_pBaseGeom) - Origin(hitman);
            direction.y = 0.0f;
            vnorm(direction.Get());
            ZVector3 forward(0.0f, 0.0f, hitman.IsFirstPersonCamera() ? 100.0f : -100.0f);
            if (hitman.IsFirstPersonCamera())
            {
                hitman.m_pCameraControl->m_pActiveSubCamera->CameraGeom()->GetRootVect(forward);
                forward.y = 0.0f;
            }
            else
                hitman.GetRootVect(forward);
            vnorm(forward.Get());
            const double dot = static_cast<double>(forward.z) * direction.z
                + static_cast<double>(forward.x) * direction.x + static_cast<double>(forward.y) * direction.y;
            return GuiActions::AngleDegrees(dot) <= degrees;
        }

        // PC 0x5F42D0: both LOS attempts shorten the ray by five units.
        bool PickupInRange(ZHitman3& hitman, ZAction& action, int range)
        {
            ZGEOM* item;
            ZVector3 target;
            if (!PickupPoint(action, item, target, true)) return false;
            ZMat3x3 matrix;
            ZVector3 hand;
            if (hitman.IsFirstPersonCamera()) hitman.GetRootCenter(matrix, hand);
            else PelvisWorld(hitman, matrix, hand);
            ZVector3 root;
            hitman.GetRootTM(matrix, root);
            auto offset = root - target;
            offset.y = 0.0f;
            vnorm(offset.Get());
            target += offset * 10.0f;
            offset = target - hand;
            vmtmul(offset.Get(), matrix.data);
            if (!(offset.y > -120.0f && offset.y < 155.0f)) return false;
            offset.y = 0.0f;
            if (!(static_cast<double>(range * range) > static_cast<double>(offset.x) * offset.x
                    + static_cast<double>(offset.z) * offset.z)) return false;
            COLI collision;
            for (int attempt = 0; attempt < 2; ++attempt)
            {
                collision.ColiRef = 0;
                collision.t = 1.0f;
                collision.m_bBothSides = true;
                if (hitman.IsFirstPersonCamera())
                {
                    collision.lp = Origin(hitman);
                    const double height = hitman.GetCenterHeight();
                    collision.lp.y = static_cast<float>(collision.lp.y + (attempt == 0 ? height + height - 20.0 : height));
                }
                else
                    BoneWorld(hitman, attempt == 0 ? hitman.HeadBoneIndex() : hitman.PelvisBoneIndex(), collision.lp);
                collision.ln = target - collision.lp;
                const double length = collision.ln.Length() - 5.0;
                vsetlen(collision.ln.Get(), static_cast<float>(length <= 0.00012207031 ? 0.00012207031 : length));
                Trace(collision, 32);
                auto* obstruction = ZGeomBuffer::m_Instance->GeomRefToBasePtr(collision.ColiRef);
                if (!obstruction || obstruction == action.m_pBaseGeom->BaseGeom()) return true;
            }
            return false;
        }

        // PC 0x5EB9E0 / 0x5F3FE0: only two group levels are searched.
        bool DoorPartInRange(ZHitman3& hitman, ZGEOM& geom, float scale)
        {
            ZMat3x3 matrix, playerMatrix;
            ZVector3 center, size, player;
            geom.GetRootTM(matrix, center);
            ZVector3 localCenter;
            geom.GetCen(localCenter);
            geom.GetSize(size);
            size.y += 20.0f;
            vmmul(localCenter.Get(), matrix.data);
            center += localCenter;
            hitman.GetRootCenter(playerMatrix, player);
            auto local = center;
            hitman.GetLocalPoint(local);
            ZVector3 playerSize(local.z >= 0.0f ? 30.0f : 90.0f, 40.0f, local.z >= 0.0f ? 40.0f : 90.0f);
            playerSize = playerSize * scale;
            return rectBoxColi(playerMatrix.data, player.Get(), playerSize.Get(), matrix.data, center.Get(), size.Get());
        }
        bool DoorInRange(ZHitman3& hitman, ZGEOM& geom, float scale)
        {
            if (!geom.IsDerivedFrom<ZGROUP>()) return DoorPartInRange(hitman, geom, scale);
            for (auto* child = static_cast<ZGROUP&>(geom).FirstChild(); child; child = child->Next())
            {
                auto* part = child->GetGeom();
                if (part->IsDerivedFrom<ZGROUP>())
                {
                    for (auto* nested = static_cast<ZGROUP*>(part)->FirstChild(); nested; nested = nested->Next())
                        if (DoorPartInRange(hitman, *nested->GetGeom(), scale)) return true;
                }
                else if (DoorPartInRange(hitman, *part, scale)) return true;
            }
            return false;
        }

        bool CanChangeClothes(ZHitman3& hitman, ZGEOM* geom)
        {
            ZASSERT(hitman.m_pCurrentSuit);
            if (!geom) return false;
            auto position = Origin(*geom);
            hitman.GetLocalPoint(position);
            if (position.y > 200.0f || (hitman.m_CurrentStatus & 0x800u) || hitman.m_Actions.m_bChangingClothes)
                return false;
            ZGEOM* suit;
            if (geom->IsDerivedFrom<ZHM3Actor>())
            {
                auto& actor = static_cast<ZHM3Actor&>(*geom);
                if (!ActorDeadOrUnconscious(actor) || !actor.m_ExtraFlags.m_bClothActionShown) return false;
                suit = ZGEOM::RefToPtr(actor.GetHitmanAs());
            }
            else
            {
                if (!geom->IsDerivedFrom<ZHM3ClothBundle>()) return false;
                suit = ZGEOM::RefToPtr(static_cast<ZHM3ClothBundle*>(geom)->m_rHitmanAs);
            }
            return suit && suit->IsDerivedFrom<ZHM3HmAs>() && suit != hitman.m_pCurrentSuit
                && static_cast<ZHM3HmAs*>(suit)->m_iDisguiseGroup != hitman.m_pCurrentSuit->m_iDisguiseGroup;
        }
        bool CanDragBody(ZHitman3& hitman, ZGEOM* geom)
        {
            if (!geom || !geom->IsDerivedFrom<ZHM3Actor>() || hitman.GetOwnerMoveSpeed() != 0.0f
                || (hitman.m_CurrentStatus & 0x800u)) return false;
            auto& actor = static_cast<ZHM3Actor&>(*geom);
            if (!ActorDeadOrUnconscious(actor) || !actor.m_ExtraFlags.m_bDragActionShown) return false;
            auto position = Origin(actor);
            hitman.GetLocalPoint(position);
            return position.y <= 200.0f;
        }
        bool BodyInRange(ZHitman3& hitman, ZGEOM& geom, bool clothes)
        {
            if (OnGuide(hitman) || !(clothes ? CanChangeClothes(hitman, &geom) : CanDragBody(hitman, &geom))) return false;
            ZMat3x3 matrix;
            ZVector3 target;
            if (geom.IsDerivedFrom<ZActor>())
            {
                static_cast<ZLNKOBJ&>(geom).GetBoneMatPos(&matrix, &target, 2);
                geom.GetRootMatPos(matrix, target);
            }
            else target = Center(geom);
            auto player = Center(hitman);
            if (std::fabs(static_cast<double>(target.y) - player.y) > 150.0) return false;
            auto delta = target - player;
            delta.y = 0.0f;
            if (delta.Length() < 50.0f) return true;
            if (vdist(player.Get(), target.Get()) >= 120.0f) return false;
            COLI collision;
            collision.lp = player;
            collision.ln = target - player;
            collision.m_bBothSides = true;
            collision.ColiRef = 0;
            if (!Trace(collision, 32)) return true;
            player = Origin(hitman);
            const double height = hitman.GetCenterHeight();
            player.y = static_cast<float>(player.y + height + height - 20.0);
            collision.lp = player;
            collision.ln = target - player;
            collision.t = 1.0f;
            return !Trace(collision, 32);
        }
        bool HasRetrievableItem(ZItemContainer& container)
        {
            const auto* items = container.GetContainedItems();
            if (!items->Count() || !container.GetContainedItems()) return false;
            RefRun run;
            items->RunInitNxtRef(&run);
            for (auto ref = items->RunNxtRef(&run); run; ref = items->RunNxtRef(&run))
            {
                auto* geom = ZGEOM::RefToPtr(ref);
                if (geom->IsDerivedFrom<ZHM3Item>())
                {
                    if (static_cast<ZHM3Item*>(geom)->m_bForceUnpickable) continue;
                }
                else if (geom->IsDerivedFrom<ZHM3ItemContainer>())
                {
                    if (static_cast<ZHM3ItemContainer*>(geom)->m_bForceUnpickable) continue;
                }
                else if (!geom->IsDerivedFrom<ZItem>()) continue;
                if (static_cast<ZItem*>(geom)->GetItemTemplate()->GetItemHands() != IH_NONE) return true;
            }
            return false;
        }
        bool ContainerInRange(ZHitman3& hitman, ZAction& action)
        {
            if (OnGuide(hitman)) return false;
            auto* geom = action.m_pBaseGeom;
            if (!geom || !geom->IsDerivedFrom<ZItemContainer>()) return true;
            auto& container = static_cast<ZItemContainer&>(*geom);
            bool overridden = false;
            if (auto* level = Game().m_LevelControl)
            {
                const bool result = action.m_eType == AT_PLACEITEM
                    ? level->CanHMPlaceItemToContainer(&container, overridden)
                    : level->CanHMRetrieveItemFromContainer(&container, overridden);
                if (overridden) return result;
            }
            if (action.m_eType == AT_PLACEITEM)
            {
                if (container.IsContainerFull() || !hitman.m_pInventory) return false;
                bool available = false;
                RefRun run;
                hitman.m_pInventory->RunInitNxtRef(&run);
                for (auto ref = hitman.m_pInventory->RunNxtRef(&run); run; ref = hitman.m_pInventory->RunNxtRef(&run))
                {
                    auto* item = ZGEOM::RefToPtr(ref);
                    if (item && item != geom && container.CanContainItem(static_cast<ZItem*>(item))
                        && (!item->IsDerivedFrom<ZItemWeapon>() || !hitman.IsItemSuitcase(&container, true)))
                    { available = true; break; }
                }
                if (!available) return false;
            }
            else if (!HasRetrievableItem(container)) return false;
            if (hitman.GetRHandItem() == geom || hitman.GetLHandItem() == geom) return true;
            return InFront(hitman, action, 60.0f) && PickupInRange(hitman, action, 80);
        }
        bool GenericInRange(ZHitman3& hitman, ZAction& action, float extraHeight)
        {
            ZMat3x3 matrix, playerMatrix;
            ZVector3 center, size, player;
            auto& geom = *action.m_pBaseGeom;
            geom.GetRootTM(matrix, center);
            ZVector3 local;
            geom.GetCen(local);
            geom.GetSize(size);
            size.y += extraHeight;
            vmmul(local.Get(), matrix.data);
            center += local;
            hitman.GetRootCenter(playerMatrix, player);
            const ZVector3 playerSize(90.0f, 40.0f, 90.0f);
            return rectBoxColi(playerMatrix.data, player.Get(), playerSize.Get(), matrix.data, center.Get(), size.Get());
        }
        ZItem* CombineItem(ZHitman3& hitman, ZAction& action)
        {
            auto* receiver = ZGEOM::RefToPtr(action.m_rReceiver);
            ZItemTemplate* itemTemplate = nullptr;
            receiver->SendCommand(hitman.m_msgGetCombineWithItemTemplate, &itemTemplate, nullptr);
            auto* right = hitman.GetRHandItem();
            if (right && right->GetItemTemplate() == itemTemplate) return right;
            auto* left = hitman.GetLHandItem();
            return left && left->GetItemTemplate() == itemTemplate ? left : nullptr;
        }

        bool CanGrab(ZHitman3& hitman, ZGEOM& geom)
        {
            if (hitman.m_pGrab) return false;
            ZVector3 player, target;
            ZMat3x3 matrix;
            hitman.GetIKBoneMatPos(hitman.m_BoneGrabIndex, matrix, player);
            hitman.GetRootMatPos(matrix, player);
            if (geom.IsDerivedFrom<ZLNKOBJ>())
            {
                auto& linked = static_cast<ZLNKOBJ&>(geom);
                target = player;
                geom.GetLocalPoint(target);
                const int bone = linked.GetBoneFromPoint(target.Get());
                if (!bone) return false;
                const auto& selected = linked.GetBones()[bone];
                matrix = selected._Mat;
                target = selected._Pos;
                geom.GetRootMatPos(matrix, target);
            }
            else
            {
                target = Center(geom);
                player = Center(hitman);
            }
            auto difference = target - player;
            if (!geom.IsDerivedFrom<ZLNKOBJ>()) difference.y = 0.0f;
            return vdot(difference.Get(), difference.Get()) < 2500.0f && std::fabs(hitman.GetAngleToObject(geom.GetRef())) < 100.0;
        }
        bool CanOperateLid(ZHitman3& hitman, ZGEOM& geom)
        {
            ZMat3x3 matrix, playerMatrix;
            ZVector3 root, player, size, center;
            hitman.GetRootCenter(playerMatrix, player);
            geom.GetRootTM(matrix, root);
            geom.GetSize(size);
            geom.GetCen(center);
            center.y = 0.0f;
            geom.GetRootPoint(center);
            const auto centerOffset = center - root;
            ZVector3 edge(0.0f, hitman.GetCenterHeight(), -size.z);
            geom.GetRootPoint(edge);
            edge += centerOffset;
            auto local = player - edge;
            vmtmul(local.Get(), matrix.data);
            if (std::fabs(local.x) >= size.x || std::fabs(local.y) >= hitman.GetCenterHeight()
                || std::fabs(local.z) >= 40.0f) return false;
            hitman.GetRootTM(playerMatrix, player);
            ZVector3 forward(-playerMatrix.data[0], -playerMatrix.data[1], -playerMatrix.data[2]);
            vnorm(forward.Get());
            ZVector3 normal(0.0f, 0.0f, 1.0f);
            geom.GetRootVect(normal);
            return vdot(normal.Get(), forward.Get()) > 0.5f;
        }
        bool CanOperateLidAtPoint(ZHitman3& hitman, ZGEOM& geom)
        {
            auto position = Origin(geom);
            hitman.GetLocalPoint(position);
            return position.Length() < 100.0f && std::fabs(hitman.GetAngleToGeomDir(geom.GetRef())) < 45.0;
        }
        bool CanUseReader(ZHitman3& hitman, ZAction& action)
        {
            auto& geom = *action.m_pBaseGeom;
            const auto target = Origin(geom);
            ZMat3x3 matrix;
            ZVector3 player;
            if (hitman.IsFirstPersonCamera()) hitman.GetRootCenter(matrix, player);
            else PelvisWorld(hitman, matrix, player);
            if (vdist(player.Get(), target.Get()) >= 80.0f || !InFront(hitman, action, 60.0f)) return false;
            ZVector3 normal(0.0f, 0.0f, -1.0f);
            geom.GetRootVect(normal);
            auto difference = player - Center(geom);
            vnorm(normal.Get());
            vnorm(difference.Get());
            return vdot(difference.Get(), normal.Get()) >= 0.0f;
        }
        bool CanOperateSwitch(ZHitman3& hitman, ZAction& action)
        {
            auto& geom = *action.m_pBaseGeom;
            ZVector3 target(0.0f, 0.0f, 0.0f), player;
            if (action.m_eType == AT_USELIGHTSWITCH || action.m_eType == AT_USEFIREALARM) geom.GetCen(target);
            geom.GetRootPoint(target);
            ZMat3x3 matrix;
            PelvisWorld(hitman, matrix, player);
            if (action.m_eType == AT_USEFIREALARM) player.y += 55.0f;
            if (vdist(player.Get(), target.Get()) >= 80.0f || !InFront(hitman, action, 60.0f)) return false;
            auto difference = player - target;
            difference.y = 0.0f;
            vnorm(difference.Get());
            ZVector3 normal(0.0f, 0.0f, -100.0f);
            geom.GetRootVect(normal);
            vnorm(normal.Get());
            const float dot = vdot(difference.Get(), normal.Get());
            return std::acos(dot) * 57.295776f <= 30.0f;
        }
        bool CanElevatorButton(ZHitman3& hitman, ZGEOM& geom)
        {
            ZMat3x3 matrix;
            ZVector3 player, target;
            geom.GetWorldPosition(target);
            PelvisWorld(hitman, matrix, player);
            if (vdist(player.Get(), target.Get()) >= 100.0f) return false;
            COLI collision;
            collision.lp = player;
            collision.ln = target - player;
            collision.m_bBothSides = true;
            return !Trace(collision, 32) || collision.ColiRef == geom.GetRef();
        }
        bool CanPlaceBomb(ZHitman3& hitman, ZGEOM& geom)
        {
            ZMat3x3 matrix;
            ZVector3 target, player;
            geom.GetRootTM(matrix, target);
            hitman.GetRootCenter(matrix, player);
            bool available = false;
            if (vdist(player.Get(), target.Get()) < 135.0f)
            {
                if (auto* event = static_cast<ZPlaceBomb*>(geom.FindEvent("PlaceBomb")))
                    available = event->ZPlaceBomb::CanPlace();
            }
            hitman.m_pLastPlaceBombGeom = available ? &geom : nullptr;
            return available;
        }
        bool CanClimbHatch(ZHitman3& hitman, ZGEOM& geom)
        {
            if (!hitman.IsInElevator()) return false;
            ZMat3x3 matrix;
            ZVector3 player, root, size;
            hitman.GetRootCenter(matrix, player);
            geom.GetRootTM(matrix, root);
            geom.GetSize(size);
            size.x += 30.0f;
            size.z += 30.0f;
            if (player.y > root.y) return false;
            auto local = player - root;
            vmtmul(local.Get(), matrix.data);
            return std::fabs(local.x) < size.x && std::fabs(local.z) < size.z;
        }
        bool CanStrangleInElevator(ZHitman3& hitman, ZGEOM& geom)
        {
            hitman.m_pElevatorStrangleTarget = nullptr;
            if (!hitman.IsInElevator()) return false;
            auto* weapon = hitman.GetRHandItem();
            if (!weapon || !weapon->IsDerivedFrom<ZHM3ItemWeapon>()
                || static_cast<ZHM3ItemWeapon*>(weapon)->GetHM3ItemType() != EHM3ItemType::eHM3CC_FiberWire_01) return false;
            ZMat3x3 playerMatrix, matrix;
            ZVector3 player, root, size;
            hitman.GetRootCenter(playerMatrix, player);
            geom.GetRootTM(matrix, root);
            geom.GetSize(size);
            size.x += 30.0f;
            size.z += 30.0f;
            if (player.y < root.y) return false;
            hitman.GetRootTM(playerMatrix, player);
            root.y = player.y;
            auto difference = root - player;
            if (difference.Length() > 150.0f) return false;
            ZVector3 forward(-playerMatrix.data[0], -playerMatrix.data[1], -playerMatrix.data[2]);
            vnorm(forward.Get());
            vnorm(difference.Get());
            if (vdot(difference.Get(), forward.Get()) < 0.5f) return false;
            auto* elevator = ZGEOM::RefToPtr(hitman.m_rContainingElevator);
            ZVector3 elevatorSize;
            elevator->GetSize(elevatorSize);
            size.y = elevatorSize.y + elevatorSize.y;
            ZBaseGeom* groups[32];
            const auto count = ZCollisionBase::s_pCollisionBase->GetGeomsInBox(groups, groups + 32,
                GT_Groups, matrix.data, root.Get(), size.Get(), 18, false, true, true);
            for (uint32_t index = 0; index < count; ++index)
            {
                if (!groups[index]->GetGeom()->IsDerivedFrom<ZGROUP>()) continue;
                auto* group = static_cast<ZGROUP*>(groups[index]->GetGeom());
                for (auto* child = group->FirstChild(); child; child = child->Next())
                {
                    auto* actor = geom_cast<ZHM3Actor>(child->GetGeom());
                    if (!actor || static_cast<int>(actor->GetActorState()) != 1 || !actor->IsInElevator()) continue;
                    const auto actorRoot = Origin(*actor);
                    ZVector3 head;
                    actor->GetBoneMatPos(&playerMatrix, &head, 7);
                    actor->GetRootMatPos(playerMatrix, head);
                    if (std::fabs(std::fabs(head.y) - std::fabs(actorRoot.y)) >= 120.0f)
                        hitman.m_pElevatorStrangleTarget = actor;
                }
            }
            return hitman.m_pElevatorStrangleTarget != nullptr;
        }
        bool CanHideBodyOnTable(ZHitman3& hitman, ZAction& action)
        {
            if (!(hitman.m_CurrentStatus & 0x800u)) return false;
            auto* actor = static_cast<ZHM3Actor*>(ZGEOM::RefToPtr(hitman.GetDraggedActorRef()));
            if (!actor || actor->IsWearingClothes()) return false;
            auto local = Origin(*action.m_pBaseGeom);
            hitman.GetLocalPoint(local);
            local.y = 0.0f;
            if (vnorm(local.Get()) > 100.0f || local.z > 0.0f) return false;
            local = Origin(hitman);
            action.m_pBaseGeom->GetLocalPoint(local);
            return local.x <= 30.0f && local.x >= -30.0f;
        }
        bool CanStoreWeapon(ZHitman3& hitman, ZHitmanWeaponStorage& storage, ZHM3ItemWeapon& weapon)
        {
            if (hitman.m_pDualWeaponsPickupItem) return false;
            const int type = static_cast<int>(weapon.GetHM3ItemType());
            bool supported = type >= 2 && type <= 7;
            switch (type)
            {
            case 11: case 12: case 13: case 16: case 17: case 18: case 19: case 22: case 23:
            case 24: case 25: case 26: case 27: case 29: case 30: case 31: case 32: case 33:
            case 34: case 35: case 36: supported = true; break;
            default: break;
            }
            if (!supported) return false;
            if (g_pSysInterface->FrameTime.secs > static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(storage.m_fAllowUpdateStorageTime) * 1024.0)))
            {
                storage.UpdateStorage();
                storage.m_fAllowUpdateStorageTime = static_cast<float>(static_cast<double>(g_pSysInterface->FrameTime.secs + 1024) / 1024.0);
            }
            for (int index = 0; index < storage.m_iNrOfRiflesInBox + storage.m_iNrOfPistolsInBox; ++index)
                if (storage.m_aWeapons[index]->GetHM3ItemType() == weapon.GetHM3ItemType()) return false;
            ZVector3 center, size;
            ItemBounds(weapon, center, size);
            size.x = std::fabs(size.x); size.y = std::fabs(size.y); size.z = std::fabs(size.z);
            double maximum = size.x <= size.y ? size.y : size.x;
            if (maximum <= size.z) maximum = size.z;
            int slots = static_cast<int>(maximum / storage.m_Storage.m_vSlotSize.z + 0.5);
            if (slots >= 8) slots = 8;
            int layer, slot;
            storage.m_Storage.FindConsecutiveFreeSlots(slots, layer, slot);
            return slot != -1;
        }
        bool CanUseStorage(ZHitman3& hitman, ZAction& action)
        {
            auto* weapon = hitman.GetRHandWeapon();
            if (!weapon || hitman.m_pDualWeaponsPickupItem || !weapon->GetWeaponTemplate()->CanFireProjectiles()) return false;
            auto position = Origin(*action.m_pBaseGeom);
            hitman.GetLocalPoint(position);
            if (std::fabs(position.y) > 150.0f) return false;
            position.y = 0.0f;
            if (vnorm(position.Get()) > 200.0f || position.z > 0.0f) return false;
            auto* storage = static_cast<ZHitmanWeaponStorage*>(action.m_pBaseGeom->FindEvent("ZHitmanWeaponStorage"));
            return storage && CanStoreWeapon(hitman, *storage, *static_cast<ZHM3ItemWeapon*>(weapon));
        }
    }

    // PC 0x5D6840: existing class, no new event layout or virtual declaration.
    bool ZPlaceBomb::CanPlace()
    {
        if (!m_bPickupable) return false;
        auto* hitman = Game().m_Hitman3;
        if (m_iItemType == PLACEITEMTYPE_BOMB)
        {
            m_pItem = hitman->GetItemInInventory(static_cast<EHM3ItemType>(8));
            return m_pItem && m_pItem->IsDerivedFrom<ZHM3ItemBomb>();
        }
        if (m_iItemType == PLACEITEMTYPE_SUITCASE)
        {
            m_pItem = hitman->GetLHandItem();
            return m_pItem && m_pItem->IsDerivedFrom<ZHM3ItemContainer>()
                && static_cast<int>(ZHM3ItemTool::GetHM3Type(m_pItem)) == 105;
        }
        return false;
    }

    bool ZHitman3::CanOperateObject(Glacier::ZAction* action, Glacier::ZMat3x3&, Glacier::ZVector3&, bool)
    {
        using namespace Glacier;
        ZASSERT(action->m_pBaseGeom);
        auto& geom = *action->m_pBaseGeom;
        const auto type = action->m_eType;
        if (m_pHumanShieldTarget || (m_pCameraControl && (m_bFakeScopeMode
            || m_pCameraControl->m_eActiveMode == eCameraMode_Scope || m_pCameraControl->m_eActiveMode == eCameraMode_Binocular)))
            if (type != AT_OPERATEDOOR && type != AT_ELEVATORBUTTON) return false;
        switch (type)
        {
        case AT_PICKUP:
        {
            if (OnGuide(*this)) return false;
            if (InsidePickupSphere(*this, *action)) return true;
            if (geom.IsDerivedFrom<ZItemAmmo>())
                return PickupInRange(*this, *action, InFront(*this, *action, 60.0f) ? 60 : 45);
            const int radius = geom.IsDerivedFrom<ZHM3Actor>() ? 140 : 80;
            if (!InFront(*this, *action, 120.0f)
                || !PickupInRange(*this, *action, InFront(*this, *action, 70.0f) ? radius : radius / 2)) return false;
            auto* item = &geom;
            if (geom.IsDerivedFrom<ZHM3Actor>() && action->UserData) item = ZGEOM::RefToPtr(action->UserData);
            else if (!geom.IsDerivedFrom<ZItem>()) return true;
            if (!item || !item->IsDerivedFrom<ZHM3ItemWeapon>() || item->IsDerivedFrom<ZHM3ItemBomb>()) return true;
            auto* weapon = static_cast<ZHM3ItemWeapon*>(item);
            if (ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon)->CanHaveMagazines()) return true;
            return !GetItemInInventory(weapon->GetHM3ItemType());
        }
        case AT_CLOTHES: case AT_DRAG: return BodyInRange(*this, geom, type == AT_CLOTHES);
        case AT_DIALOG:
        {
            ZMat3x3 playerMatrix, matrix;
            ZVector3 player, target;
            geom.GetRootTM(matrix, target);
            GetRootTM(playerMatrix, player);
            if (vdist(player.Get(), target.Get()) >= 200.0f) return false;
            auto direction = target - player;
            vnorm(direction.Get());
            ZVector3 forward(-playerMatrix.data[0], -playerMatrix.data[1], -playerMatrix.data[2]);
            vnorm(forward.Get());
            if (vdot(direction.Get(), forward.Get()) < 0.0f) return false;
            direction = direction * -1.0f;
            forward = ZVector3(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
            vnorm(forward.Get());
            if (vdot(direction.Get(), forward.Get()) < 0.0f) return false;
            BoneWorld(*this, HeadBoneIndex(), player);
            if (geom.IsDerivedFrom<ZIKLNKOBJ>())
            {
                auto& linked = static_cast<ZIKLNKOBJ&>(geom);
                BoneWorld(linked, linked.HeadBoneIndex(), target);
            }
            COLI collision;
            collision.lp = player; collision.ln = target - player;
            collision.m_bBothSides = false; collision.ColiRef = 0;
            Trace(collision, 16);
            ZGeomBuffer::m_Instance->GeomRefToBasePtr(collision.ColiRef);
            return !collision.ColiRef || collision.ColiRef == geom.GetRef();
        }
        case AT_GENERIC:
            if (auto* level = Game().m_LevelControl)
            {
                bool overridden = false;
                const bool result = level->CanHitmanOperateGenericAction(action, overridden);
                if (overridden) return result;
            }
            return GenericInRange(*this, *action, 20.0f);
        case AT_PLACEITEM: case AT_RETRIEVEITEM: return ContainerInRange(*this, *action);
        case AT_PICKDOOR:
        {
            if (CheckActionQueueForId(0x10000005u) || !DoorInRange(*this, geom, 1.0f)) return false;
            SDoorPickLockRequest request{};
            request.rPicker = m_rThis;
            geom.SendCommand(m_msgPickLockReqeust, &request, nullptr);
            return !request.bUnlocked && IsItemInInventory("LockPick", true) != 0;
        }
        case AT_PEEKHOLE:
        {
            if (!(m_CurrentStatusExtended & 0x80020u) || CheckActionQueueForId(0x10000005u) || IsFiringWeapon()) return false;
            SPeekKeyHoleRequest request{};
            request.rPeeker = 0;
            geom.SendCommand(action->m_msgMessage, &request, this);
            return !request.bDeny && DoorInRange(*this, geom, 1.0f);
        }
        case AT_DROPBODY: return (m_CurrentStatus & 0x800u) != 0;
        case AT_HIDECLOSET:
        {
            const float deadline = m_fLastExitClosetTime + 0.5f;
            if (g_pSysInterface->FrameTime.secs < static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(deadline) * 1024.0))) return false;
            ZMat3x3 matrix, unused;
            ZVector3 player, root, size;
            GetCenterMatPos(unused.data, player.Get());
            geom.GetRootTM(matrix, root);
            geom.GetCen(root); geom.GetRootPoint(root); geom.GetSize(size);
            ZVector3 front(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
            vnorm(front.Get()); front = front * (size.z + 40.0f); front += root; size.z = 40.0f;
            if (vdist(player.Get(), front.Get()) > 300.0f) return false;
            player -= front; vmtmul(player.Get(), matrix.data);
            return std::fabs(player.x) <= size.x && std::fabs(player.y) <= size.y && std::fabs(player.z) <= size.z;
        }
        case AT_GRAB: return CanGrab(*this, geom);
        case AT_RELEASE: return m_pGrab != nullptr;
        case AT_PUTITEMELEVATOR:
            return Game().m_LevelControl && Game().m_LevelControl->CanHMPutItemIntoElevator(&geom) && DoorInRange(*this, geom, 1.0f);
        case AT_JUMPBALCONY:
        {
            auto position = Center(geom);
            GetLocalPoint(position);
            return position.z < 0.0f && position.Length() < 100.0f;
        }
        case AT_PLACEBOMB: return CanPlaceBomb(*this, geom);
        case AT_ACTIONKILL:
        {
            Game().m_LevelLinking.GetCurrentLevelNum();
            ZMat3x3 matrix;
            ZVector3 target, player;
            geom.GetRootTM(matrix, target); GetRootCenter(matrix, player);
            return vdist(player.Get(), target.Get()) < 200.0f && std::fabs(GetAngleToGeomDir(geom.GetRef())) < 30.0;
        }
        case AT_USESWITCH: case AT_USELIGHTSWITCH: case AT_USEFIREALARM: return CanOperateSwitch(*this, *action);
        case AT_HIDEBODYTABLE: return CanHideBodyOnTable(*this, *action);
        case AT_OPENLID: case AT_CLOSELID: case AT_BODYCONTAINER:
        {
            auto* container = static_cast<CBodyContainer*>(geom.FindEvent("BodyContainer"));
            ZASSERT(container);
            return container->m_eType == BC_GARBAGETRUCK ? CanOperateLidAtPoint(*this, *container->m_pOperatePoint)
                : CanOperateLid(*this, geom);
        }
        case AT_OPERATEDOOR:
            if (!DoorInRange(*this, geom, 1.0f)) return false;
            m_pLastDoor = &geom; return true;
        case AT_USEKEYCARD: return CanUseReader(*this, *action);
        case AT_CLIMBHATCH: return CanClimbHatch(*this, geom);
        case AT_STRANGELINELEVATOR: return CanStrangleInElevator(*this, geom);
        case AT_ELEVATORBUTTON:
            if (CanElevatorButton(*this, geom))
            {
                bool overridden = false;
                if (auto* level = Game().m_LevelControl)
                {
                    const bool result = level->CanHMOperateElevatorButton(action, overridden);
                    if (overridden) return result;
                }
                return true;
            }
            return CanPlaceBomb(*this, geom);
        case AT_PLACEITEMTOPOS:
        {
            if (!InFront(*this, *action, 60.0f)) return false;
            auto position = Origin(geom); GetLocalPoint(position); position.y = 0.0f;
            if (vnorm(position.Get()) > 100.0f || position.z > 0.0f) return false;
            auto* event = geom.FindEvent("PlaceItemToPos");
            return event && static_cast<ZPlaceItemToPos*>(event)->CanPlace();
        }
        case AT_HMUSEWEAPONSTORAGE: return CanUseStorage(*this, *action);
        case AT_BREAKUTILBOX:
        {
            ZMat3x3 matrix;
            ZVector3 target, player;
            geom.GetRootTM(matrix, target); GetRootCenter(matrix, player); target.y = player.y;
            if (vdist(target.Get(), player.Get()) >= 110.0f) return false;
            ZVector3 front(0.0f, 0.0f, -100.0f); geom.GetRootPoint(front);
            front = target - front; vnorm(front.Get());
            auto direction = target - player; vnorm(direction.Get());
            return std::fabs(GuiActions::AngleDegrees(vdot(direction.Get(), front.Get()))) < 60.0
                && InFront(*this, *action, 60.0f);
        }
        case AT_SURRENDWEAPON:
        {
            auto player = Origin(*this), target = Origin(geom); player.y = target.y = 0.0f;
            return vdist(player.Get(), target.Get()) < 200.0f;
        }
        case AT_STEALTAPE:
        {
            auto position = Origin(geom); GetLocalPoint(position);
            if (std::fabs(position.y) > 150.0f) return false;
            position.y = 0.0f;
            if (vnorm(position.Get()) > 100.0f || position.z > 0.0f) return false;
            position = Origin(*this); geom.GetLocalPoint(position);
            return position.z <= 0.0f;
        }
        case AT_LAST: return CombineItem(*this, *action) && GenericInRange(*this, *action, 60.0f);
        default: return true;
        }
    }

    void ZHitman3::OperateObject(Glacier::ZAction* action)
    {
        using namespace Glacier;
        ZASSERT(action->m_pBaseGeom);
        auto& geom = *action->m_pBaseGeom;
        switch (action->m_eType)
        {
        case AT_PICKUP:
            if (geom.IsDerivedFrom<ZItem>()) PickupItem(static_cast<ZItem*>(&geom));
            else if (auto* parent = geom.BaseGeom()->ParentGroup(); parent && parent->IsDerivedFrom<ZItem>())
                PickupItem(static_cast<ZItem*>(parent));
            else if (auto* item = ZGEOM::RefToPtr(action->UserData))
            {
                ZASSERT(item->IsDerivedFrom<ZItem>());
                ZMat3x3 matrix;
                ZVector3 position;
                if (geom.IsDerivedFrom<ZIKLNKOBJ>())
                {
                    auto& linked = static_cast<ZIKLNKOBJ&>(geom);
                    linked.GetIKBoneMatPos(linked.PelvisBoneIndex(), matrix, position);
                    geom.GetRootPoint(position);
                    position += ZVector3(matrix.data[0], matrix.data[1], matrix.data[2]) * 40.0f;
                }
                else geom.GetPos(position);
                item->SetPos(position);
                mreset(matrix); item->SetMat(matrix);
                PickupItem(static_cast<ZItem*>(item));
            }
            break;
        case AT_OPENDOOR: case AT_CLOSEDOOR: case AT_PICKDOOR: case AT_PEEKHOLE: case AT_OPERATEDOOR:
            ZASSERT(false); break;
        case AT_CLOTHES:
            if (geom.IsDerivedFrom<ZHM3Actor>())
            {
                auto* actor = static_cast<ZHM3Actor*>(&geom);
                auto* suit = ZGEOM::RefToPtr(actor->GetHitmanAs());
                ZASSERT(suit && suit->IsDerivedFrom<ZHM3HmAs>());
                StartActionChangeClothesFromBody(static_cast<ZHM3HmAs*>(suit), actor);
            }
            else StartActionChangeClothesFromBundle(static_cast<ZHM3ClothBundle*>(&geom));
            break;
        case AT_DRAG:
            if (!(m_CurrentStatusExtended & 0x80020u))
            {
                // PC 0x6038DA only creates/configures this action; it neither
                // prepares the left hand nor calls RunLnkAction here.
                auto* drag = static_cast<ZHitmanActionStartDragBody*>(CreateLnkAction(0x10000033u));
                drag->m_pTarget = &geom;
                drag->m_pAnimation = m_pAnimStartDragBody;
            }
            break;
        case AT_DROPBODY:
            if (m_CurrentStatus & 0x800u) DragBody(nullptr);
            break;
        case AT_HIDECLOSET: OnHideClosetEnter(&geom); break;
        case AT_GRAB:
            if (!m_pGrab)
            {
                ZMat3x3 matrix;
                ZVector3 position;
                GetIKBoneMatPos(m_BoneGrabIndex, matrix, position);
                GetRootMatPos(matrix, position);
                m_GrabData.target = position;
                m_GrabData.grabbing = false;
                m_GrabData.par = 0;
                geom.SendCommand(m_msgGrab, &m_GrabData, nullptr);
                m_pGrab = m_GrabData.grabbing ? &geom : nullptr;
            }
            break;
        case AT_RELEASE:
            if (m_pGrab)
            {
                geom.SendCommand(m_msgRelease, &m_GrabData, nullptr);
                m_pGrab = m_GrabData.grabbing ? &geom : nullptr;
                if (!m_pGrab) m_GrabData.par = 0;
            }
            break;
        case AT_JUMPBALCONY: StartActionBalconyJump(&geom); break;
        case AT_ACTIONKILL: StartActionKill(action); break;
        case AT_HIDEBODYTABLE: StartActionHideBodyOnTable(action); break;
        case AT_HMUSEWEAPONSTORAGE: StartActionUseWeaponStorage(action); break;
        case AT_LAST:
        {
            auto* receiver = ZGEOM::RefToPtr(action->m_rReceiver);
            ZASSERT(receiver);
            receiver->SendCommand(m_msgCombineItems, CombineItem(*this, *action), nullptr);
            break;
        }
        default:
            if (action->m_eType == AT_GENERIC) ZASSERT(action->m_rReceiver && action->m_msgMessage);
            action->Run(m_rThis);
            break;
        }
    }

    // PC 0x6030E0 deliberately permits queuing while another link action exists.
    bool ZHitman3::StartActionPlaceItemToPos(Glacier::ZGEOM* target, Glacier::ZItem* item, bool enablePickup)
    {
        auto* left = GetLHandItem();
        auto* right = GetRHandItem();
        if (left != item && right != item)
        {
            if (right && !EmptyRHand(false)) return false;
            AddAction(8, item->GetRef());
        }
        auto* action = static_cast<ZHitmanActionPlaceItemToPos*>(CreateLnkAction(0x10000026u));
        action->m_pItem = item;
        action->m_pTarget = target;
        action->m_bEnablePickup = enablePickup;
        RunLnkAction(action);
        return true;
    }

    void ZHitman3::StartActionChangeClothesFromBundle(ZHM3ClothBundle* bundle)
    {
        if (CurrentLnkActionId() || !EmptyRHand(false) || !EmptyLHand(false, false)) return;
        auto* action = static_cast<ZHitmanActionChangeClothesFromBundle*>(CreateLnkAction(ZHitmanActionChangeClothesFromBundle::ActionId));
        action->m_pAnimation = m_pAnimChangeClothes;
        action->m_pBundle = bundle;
        action->m_pSuit = static_cast<ZHM3HmAs*>(Glacier::ZGEOM::RefToPtr(bundle->m_rHitmanAs));
        RunLnkAction(action);
        if (auto* level = Game().m_LevelControl) level->DisguiseUsed(bundle->m_rHitmanAs);
    }
    void ZHitman3::StartActionChangeClothesFromBody(ZHM3HmAs* suit, ZHM3Actor* actor)
    {
        if (CurrentLnkActionId() || !EmptyRHand(false) || !EmptyLHand(false, false)) return;
        auto* action = static_cast<ZHitmanActionChangeClothesFromBody*>(CreateLnkAction(ZHitmanActionChangeClothesFromBody::ActionId));
        action->m_pActor = actor;
        action->m_pAnimation = m_pAnimChangeClothes;
        action->m_pSuit = suit;
        RunLnkAction(action);
        if (auto* level = Game().m_LevelControl) level->DisguiseUsed(suit->GetRef());
    }
    void ZHitman3::StartActionBalconyJump(Glacier::ZGEOM* balcony)
    {
        if (CurrentLnkActionId()) return;
        const bool dragging = (m_CurrentStatus & 0x800u) != 0;
        m_CurrentStatus &= 0x800u;
        if (dragging) DragBody(nullptr);
        auto* action = static_cast<ZHitmanActionBalconyJump*>(CreateLnkAction(ZHitmanActionBalconyJump::ActionId));
        action->m_pAnimation = m_pAnimJumpBalcony;
        action->m_pBalcony = balcony;
        RunLnkAction(action);
    }
}
