#include <BloodMoney/Game/ZKnifeThrower.h>

#include <BloodMoney/Background/ZHFlow.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHM3Damage, m_Coli, 0x18);
    RE_VERIFY_OFFSET(ZHM3Damage, m_eDamageType, 0x80);
    RE_VERIFY_OFFSET(ZHM3Damage, m_bBigForce, 0x84);
    RE_VERIFY_OFFSET(ZHM3Damage, m_fBaseDamage, 0x88);
    RE_VERIFY_OFFSET(ZHM3Damage, m_BodyPart, 0x8C);
    RE_VERIFY_OFFSET(Glacier::SRigidBodyVelocity, m_mMat, 0x24);
    RE_VERIFY_OFFSET(Glacier::SRigidBodyVelocity, m_vOldPos, 0x48);
    RE_VERIFY_OFFSET(Glacier::SRigidBodyVelocity, m_vPos, 0x54);
    RE_VERIFY_OFFSET(Glacier::SRigidBodyVelocity, m_fTime, 0x60);

    namespace
    {
        // PC 0x5BE9E0. Saturating the squared argument is intentional: |x| >= 1
        // returns atan2(0, 1), not asin(clamp(x, -1, 1)).
        double ThrowArcSine(float value)
        {
            const double square = static_cast<double>(value) * value;
            const double divisor = std::sqrt(1.0 - (square > 1.0 ? 1.0 : square));
            return std::atan2(divisor == 0.0 ? 0.0 : value / divisor, 1.0);
        }

        Glacier::ZMSGID Message(const char* name)
        {
            return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__);
        }

        // PC calls the nonvirtual ZGEOM::SetTransform (0x4E5DF0), not SetMat.
        void SetTransform(Glacier::ZGEOM* geom, const Glacier::ZMat3x3& matrix)
        {
            // VERIFIED WITH PC AT 0x4E5DF0
            geom->BaseGeom()->m_mMat = matrix;
            geom->BaseGeom()->m_lControl |= 0x100000u;
        }

        // PC 0x5BF33D..0x5BF77C: main-state primitive center is subtracted before
        // converting the embedded knife transform into the struck bone's frame.
        void EmbedKnife(ZHM3Actor* actor, ZHM3ItemWeapon* weapon,
            EHM3ItemType type, const Glacier::COLI& collision, uint8_t bone)
        {
            using namespace Glacier;
            ZMat3x3 boneMatrix;
            ZVector3 bonePosition;
            actor->GetBoneMatPos(&boneMatrix, &bonePosition, bone);

            ZVector3 direction = collision.ln;
            vnorm(direction);
            const ZVector3 up(0.0f, 1.0f, 0.0f);
            ZMat3x3 knifeMatrix;
            if (static_cast<int>(type) == 235 || static_cast<int>(type) == 319)
            {
                createmat(knifeMatrix.data, direction, up);
                const ZVector3 z = knifeMatrix.ZAxis();
                knifeMatrix.ZAxis() = knifeMatrix.YAxis();
                knifeMatrix.YAxis() = z;
                vneg(knifeMatrix.ZAxis());
            }
            else
            {
                ZMat3x3 templateMatrix;
                templateMatrix = ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon)->FirstChild()->Mat();
                if (templateMatrix.data[0] > 0.0f)
                    vneg(direction);
                createmat(knifeMatrix.data, direction, up);
            }
            ZVector3 knifePosition = collision.cp;
            actor->GetLocalMatPos(knifeMatrix, knifePosition);

            ZVector3 center, size;
            ZHM3ItemTool::GetLocalCenSize(weapon, center, size);
            ZMat3x3 mainMatrix;
            ZVector3 mainPosition;
            weapon->GetMain()->GetMatPos(mainMatrix, mainPosition);
            vmmul(center, center, mainMatrix.data);
            vadd(center, mainPosition);
            vmmul(center, center, knifeMatrix.data);
            vsub(knifePosition, center);

            ZVector3 attachedPosition;
            vsub(attachedPosition, knifePosition, bonePosition);
            vmtmul(attachedPosition, attachedPosition, boneMatrix.data);
            const ZMat3x3 localMatrix = knifeMatrix;
            mmtmul(knifeMatrix, localMatrix, boneMatrix);
            weapon->Hide(false);
            weapon->BaseGeom()->SetOwnerDraw(true);
            actor->AttachBaseGeomToBone(weapon->BaseGeom(), bone, knifeMatrix.data, attachedPosition);
            ZVector3 bloodDirection = collision.ln;
            vneg(bloodDirection);
            actor->ActivateBloodSpurt(bone, bloodDirection, KnifeSlit);
        }

        Glacier::ZItem* MakeBloody(ZHM3ItemWeapon* weapon,
            const Glacier::ZVector3& position, const Glacier::ZMat3x3& matrix)
        {
            auto* bloody = weapon->GetBloodyVersionOfWeapon();
            if (!bloody)
                return weapon;
            weapon->SetState(Glacier::IS_HIDE, nullptr);
            auto* owner = bloody->GetOwner(true);
            bloody->SetState(Glacier::IS_SHOW, nullptr);
            bloody->SetState(Glacier::eIS_NORMAL, nullptr);
            bloody->SetItemOwner(0, owner, false, true);
            bloody->SetWorldPosition(position);
            SetTransform(bloody, matrix);
            return bloody;
        }

        void MoveOutOfSurface(Glacier::ZItem* item, Glacier::ZGEOM* surface,
            const Glacier::COLI& collision)
        {
            using namespace Glacier;
            ZMat3x3 itemMatrix;
            ZVector3 itemPosition;
            item->GetMainItemRootTM(itemMatrix.data, itemPosition);
            ZVector3 center, size;
            ZHM3ItemTool::GetRootCenSize(item, center, size);
            ZVector3 centerOffset = center;
            item->GetRootPoint(center);

            // PC 0x4F5780: reverse-winding triangle normal, without CalcNormal's fallback.
            ZVector3 edge1, edge2, normal;
            vsub(edge1, collision.vP2, collision.vP1);
            vsub(edge2, collision.vP3, collision.vP1);
            vcross(normal, edge2, edge1);
            vnorm(normal);
            surface->GetRootVect(normal);

            char stripBuffer[51200];
            auto* collisions = ZCollisionBase::s_pCollisionBase;
            auto* box = collisions->LockCollisionBox(stripBuffer, sizeof(stripBuffer));
            ZMat3x3 identity;
            mreset(identity);
            const float diameter = static_cast<float>(2.0 * std::sqrt(
                static_cast<double>(size.x) * size.x + static_cast<double>(size.y) * size.y
                + static_cast<double>(size.z) * size.z));
            const ZVector3 boxSize(diameter);
            box->SetBox(identity.data, center, boxSize);
            box->GetStrips(32);
            vnorm(normal);
            vscalar(normal, static_cast<float>(diameter * 0.050000001f));
            for (int i = 0; i < 10; ++i)
            {
                if (!box->CheckBoxCollision(itemMatrix.data, center, size))
                    break;
                vadd(center, normal);
            }
            collisions->UnlockCollisionBox(box);
            // PC 0x5BFA0C / GetRootVec_Asm retains the dot products until float stores.
            vmmul(centerOffset, centerOffset, itemMatrix.data);
            vsub(center, centerOffset);
            item->SetWorldPosition(center);
        }
    }

    namespace KnifeThrowerProperties
    {
        using namespace Glacier;
        static RTP::ZDataProperty<ZGEOM*> Crowd{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZKnifeThrower, m_pCrowd)};
        static RTP::ZDataProperty<uchar> SpinAxis{
            .m_Node = {.m_Next = Crowd, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_uchar,
            .m_Offset = CLASS_PROPERTY(ZKnifeThrower, m_iSpinAxisOffset)};
        static RTP::ZDataProperty<float[3]> StartPosition{
            .m_Node = {.m_Next = SpinAxis, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZKnifeThrower, m_vStartPos))};
        static RTP::ZDataProperty<float[3]> Target{
            .m_Node = {.m_Next = StartPosition, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZKnifeThrower, m_vTarget))};
        static RTP::ZDataProperty<float> FlightTime{
            .m_Node = {.m_Next = Target, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZKnifeThrower, m_fMoveStep)};
        static RTP::ZDataProperty<float> LaunchAngle{
            .m_Node = {.m_Next = FlightTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZKnifeThrower, m_fMoveAngle)};
        static RTP::ZDataProperty<ZGEOMREF> Owner{
            .m_Node = {.m_Next = LaunchAngle, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZKnifeThrower, m_rOwner))};
        static RTP::ZDataProperty<float[3]> Direction{
            .m_Node = {.m_Next = Owner, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZKnifeThrower, m_vDirection))};
    }

    // PC factory 0x5BFA50 only constructs ZEventBase before InitBaseConRout.
    ZKnifeThrower::ZKnifeThrower() = default;
    ZKnifeThrower::~ZKnifeThrower() = default;

    const Glacier::RTP::ZPropertyInfo& ZKnifeThrower::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x5BED80
        return Info;
    }

    void ZKnifeThrower::Init()
    {
        // VERIFIED WITH PC AT 0x5BEA30
        m_fMoveStep = 0.0f;
        if (auto* item = Glacier::geom_cast<Glacier::ZItem>(GetGeom()))
            item->EnablePickup(false);
        m_iSpinAxisOffset = 6;
        int crowd = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rCrowd", &crowd);
        m_pCrowd = crowd ? Glacier::ZGEOM::RefToPtr(crowd) : nullptr;
    }

    int32_t ZKnifeThrower::ActivateRigidBody(Glacier::ZItem* item)
    {
        // PC 0x5BEAC0; source-port calling convention is not the original stdcall ABI.
        uint32_t material = item->GetItemTemplate()->GetMaterial();
        auto* rigid = item->AddEvent("ZGEOM_QRigidBody");
        if (!rigid)
            return 0;
        rigid->Call(32, nullptr, Message("Activate"));
        rigid->Call(32, &material, Message("SetMaterial"));
        bool sendImpact = item->GetItemTemplate()->m_bSendImpactEvent;
        if (!sendImpact)
            rigid->Call(32, &sendImpact, Message("SendImpactEvent"));
        Glacier::SRigidBodyVelocity velocity;
        item->GetRootTM(velocity.m_mOldMat, velocity.m_vOldPos);
        velocity.m_mMat = velocity.m_mOldMat;
        velocity.m_vPos = velocity.m_vOldPos;
        velocity.m_fTime = 0.017999999f;
        const Glacier::ZVector3 up(0.0f, 1.0f, 0.0f);
        Glacier::vaddscalar(velocity.m_vPos, velocity.m_vPos, up, 0.017999999f);
        return rigid->Call(32, &velocity, Message("SetVelocity"));
    }

    void ZKnifeThrower::InitializeThrow(const Glacier::ZVector3& target)
    {
        using namespace Glacier;
        ZGEOM* knife = GetGeom();
        ZVector3 start(0.0f);
        knife->GetRootPoint(start);
        m_vTarget = target;
        m_vStartPos = start;
        vsub(m_vDirection, target, start);
        vnorm(m_vDirection);
        const ZVector3 worldUp(0.0f, 1.0f, 0.0f);
        ZMat3x3 root;
        vcross(root.XAxis(), worldUp, m_vDirection);
        vcross(root.YAxis(), m_vDirection, root.XAxis());
        root.ZAxis() = m_vDirection;
        knife->SetRootTM(root, start);
        ZVector3 difference;
        vsub(difference, start, target);
        const double distance = std::sqrt(static_cast<double>(difference.z) * difference.z
            + static_cast<double>(difference.y) * difference.y
            + static_cast<double>(difference.x) * difference.x);
        const float trajectory = static_cast<float>(distance * 9.8100004f * 0.000004f);
        m_fMoveStep = 0.0f;
        m_fMoveAngle = static_cast<float>(ThrowArcSine(trajectory) * 0.5);
    }

    void ZKnifeThrower::FrameUpdate()
    {
        using namespace Glacier;
        auto* knife = GetGeom();
        ZVector3 previous(0.0f);
        knife->GetRootPoint(previous);
        const double time = g_pSysInterface->DeltaFrameTime * static_cast<double>(0.029999999f)
            * 200.0 + m_fMoveStep;
        m_fMoveStep = static_cast<float>(time);
        // PC FSIN/FCOS keep the result in x87; avoid the float overload's early rounding.
        const float height = static_cast<float>(std::sin(static_cast<double>(m_fMoveAngle)) * time * 500.0
            - time * time * 9.8100004f * 0.5);
        const float distance = static_cast<float>(std::cos(static_cast<double>(m_fMoveAngle)) * time * 500.0);
        ZVector3 position;
        vscalar(position, m_vDirection, distance);
        vadd(position, m_vStartPos);
        position.y = static_cast<float>(height * 20.0 + position.y);
        knife->SetWorldPosition(position);

        ZMat3x3 matrix, rotation;
        knife->GetMatrix(matrix.data);
        const float* axis = matrix.data + m_iSpinAxisOffset;
        mrotaxis(rotation.data, -30.0f, axis[0], axis[1], axis[2]);
        mmmul(matrix.data, rotation.data);
        vnorm(matrix.XAxis());
        vnorm(matrix.YAxis());
        vnorm(matrix.ZAxis());
        SetTransform(knife, matrix);

        COLI collision, crowdCollision;
        collision.lp = previous;
        vsub(collision.ln, position, previous);
        auto* owner = geom_cast<ZGEOM>(ZGEOM::RefToPtr(m_rOwner));
        const uint32_t ownerControl = owner->BaseGeom()->m_lControl & 0x16;
        const uint32_t knifeControl = knife->BaseGeom()->m_lControl & 0x16;
        owner->BaseGeom()->SetControl(0, ownerControl);
        knife->BaseGeom()->SetControl(0, knifeControl);
        if (m_pCrowd)
        {
            crowdCollision.lp = collision.lp;
            crowdCollision.ln = collision.ln;
            crowdCollision.t = 1.0f;
            crowdCollision.m_bBothSides = true;
        }
        const bool hit = g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, GT_StdObjs, 22, -1, true, true);
        owner->BaseGeom()->SetControl(ownerControl, 0);
        knife->BaseGeom()->SetControl(knifeControl, 0);
        if (!hit)
        {
            if (!m_pCrowd || !m_pCrowd->ChkLineColi(&crowdCollision, true))
                return;
            auto* game = static_cast<ZHM3GameData*>(g_pGameData);
            ZVector3 playerPosition(0.0f);
            game->m_Hitman3->GetRootPoint(playerPosition);
            crowdCollision.cp.y = playerPosition.y;
            if (m_pCrowd)
                static_cast<ZHFlow*>(m_pCrowd)->AddPanicSource(crowdCollision.cp, 200.0f);
            Remove();
            auto* weapon = geom_cast<ZHM3ItemWeapon>(m_pBaseGeom);
            const int type = weapon ? static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon)) : 0;
            if (weapon && (type == 201 || type == 235 || type == 316 || type == 319))
            {
                // PC 0x5BF559 passes the player-root local at S+0x24, not crowdCollision.cp.
                auto* item = MakeBloody(weapon, playerPosition, matrix);
                ActivateRigidBody(item);
                item->EnablePickup(true);
            }
            else
                m_pBaseGeom->MakeInactive();
            return;
        }

        auto* target = ZGEOM::RefToPtr(collision.ColiRef);
        if (!target)
            return;
        if (target->IsDerivedFrom<ZLNKOBJ>())
        {
            ZHM3Damage damage{};
            damage.HitInfo.pColi = &damage.m_Coli;
            damage.m_Coli.m_BoneId = 0;
            damage.m_Coli.m_bBothSides = false;
            damage.m_eDamageType = PROJECTILE;
            auto* weapon = geom_cast<ZHM3ItemWeapon>(m_pBaseGeom);
            damage.m_fBaseDamage = 2.5f;
            if (weapon && ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon))
                damage.m_fBaseDamage = static_cast<float>(
                    ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon)->m_fDamageMultiplier * 2.5);
            damage.m_Coli.cp = collision.cp;
            damage.m_Coli.ln = collision.ln;
            damage.HitInfo.rWeaponOwner = static_cast<ZHM3GameData*>(g_pGameData)->m_rPlayer;
            damage.HitInfo.rWeapon = m_pBaseGeom->GetRef();
            target->SendCommand(Message("ProjectileHit"), &damage, nullptr);
            if (m_pCrowd)
            {
                ZVector3 panicPosition(0.0f);
                target->GetRootPoint(panicPosition);
                panicPosition.x = collision.cp.x;
                panicPosition.z = collision.cp.z;
                if (m_pCrowd)
                    static_cast<ZHFlow*>(m_pCrowd)->AddPanicSource(panicPosition, 200.0f);
            }
        }

        ZVector3 backedOff;
        vsub(backedOff, previous, collision.cp);
        vnorm(backedOff);
        vscalar(backedOff, 10.0f);
        vadd(backedOff, collision.cp);
        knife->SetWorldPosition(backedOff);
        Remove();
        auto* actor = geom_cast<ZHM3Actor>(target);
        if (actor)
        {
            const auto type = ZHM3ItemTool::GetHM3Type(static_cast<ZItem*>(m_pBaseGeom));
            if (auto* weapon = geom_cast<ZHM3ItemWeapon>(m_pBaseGeom))
            {
                if (static_cast<int>(ZHM3ItemTool::GetItemCategory(type)) == 3)
                {
                    ZVector3 localPoint = collision.cp;
                    actor->GetLocalPoint(localPoint);
                    const int boneNumber = actor->GetBoneFromPoint(localPoint);
                    const uint8_t bone = actor->GetBoneDefinitions()[boneNumber].Id;
                    if (actor->GetHitpoints() <= 0.0f)
                    {
                        EmbedKnife(actor, weapon, type, collision, bone);
                        return;
                    }
                }
            }
        }

        auto* dropped = static_cast<ZItem*>(knife);
        if (actor)
        {
            if (auto* weapon = geom_cast<ZHM3ItemWeapon>(knife))
            {
                const int type = static_cast<int>(ZHM3ItemTool::GetHM3Type(static_cast<ZItem*>(m_pBaseGeom)));
                if (type == 201 || type == 235)
                    dropped = MakeBloody(weapon, backedOff, matrix);
            }
        }
        if (auto* item = geom_cast<ZItem>(dropped))
            item->EnablePickup(true);
        if (!target->IsDerivedFrom<ZActor>())
        {
            if (auto* item = geom_cast<ZItem>(m_pBaseGeom))
                MoveOutOfSurface(item, target, collision);
        }
        ActivateRigidBody(dropped);
    }

    Glacier::RTP::cNode* ZKnifeThrower::PropertyList()
    {
        return KnifeThrowerProperties::Direction;
    }

    DEFINE_ROUT_CLASS_NAMED(ZKnifeThrower, ZGEOM, KnifeThrower, 48, 0,
        0x0080CCE0, KnifeThrowerProperties::Direction, Glacier::ZEventBase, nullptr);
}
