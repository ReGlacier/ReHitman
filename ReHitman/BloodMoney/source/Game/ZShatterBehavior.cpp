#include <BloodMoney/Game/ZShatter.h>

#include <BloodMoney/Background/ZLightSwitch.h>
#include <BloodMoney/Game/Physics/ZRigidBodyPool.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Geom/ZAllocMany.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/SExplosionInfo.h>
#include <Glacier/Physics/SHitInfo.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x5776C0.
    bool ZShatter::PrepareShards(Glacier::ZGROUP*& shards, uint32_t count,
                                Glacier::ZArray<Glacier::ZGEOM*>& leftovers)
    {
        if (m_pShardPool->Unused() < count)
        {
            if ((m_Flags & Vital) != 0)
            {
                if (m_pShardPool->Count() < count)
                    return false;
            }
            else
            {
                count = m_pShardPool->Unused();
                if (count == 0)
                    return false;
            }
        }

        shards = Glacier::ref_cast<Glacier::ZGROUP>(m_rShards);
        ZASSERT(shards);
        if (auto* pool = Glacier::geom_cast<Glacier::ZAllocMany>(shards))
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            GetGeom()->GetMatPos(matrix, position);
            shards = static_cast<Glacier::ZGROUP*>(pool->DuplicateInitWithOriginalTransforms(
                GetGeom()->BaseGeom()->ParentGroup(), &matrix, &position, nullptr, true));
            if (!shards)
                return false;
        }

        shards->Freeze(true);
        shards->MakeActive();
        return m_pShardPool->Assign(shards, count, nullptr, &leftovers, (m_Flags & Vital) != 0);
    }

    // PC 0x5777F0. The owner/replacement comparison is internal, not a sixth argument.
    void ZShatter::Shatter(Glacier::ZGROUP* shards, Glacier::SRigidBodyVelocity* velocity,
                           Glacier::SExplosionInfo* explosion, float randomness,
                           Glacier::ZArray<Glacier::ZGEOM*>* leftovers)
    {
        const bool sameGeom = GetGeom() == shards;
        if (!sameGeom)
            GetGeom()->Freeze(true);

        Glacier::ZEventBase* flicker = GetGeom()->FindEvent("LightFlicker");
        if (!flicker)
            flicker = GetGeom()->BaseGeom()->ParentGroup()->FindEvent("LightFlicker");
        if (flicker)
            flicker->Delete();

        Glacier::ZEventBase* affected = GetGeom()->FindEvent("AffectedByLightSwitch");
        if (!affected)
        {
            Glacier::ZGROUP* parent = GetGeom()->BaseGeom()->ParentGroup();
            if (!parent->IsDerivedFrom<Glacier::ZROOM>())
                affected = GetGeom()->BaseGeom()->ParentGroup()->FindEvent("AffectedByLightSwitch");
        }
        if (affected)
        {
            ZASSERT(affected->m_pBaseGeom);
            Glacier::ZROOM* room = affected->m_pBaseGeom->BaseGeom()->GetOwnerRoom();
            const Glacier::ZREF switchRef = room->m_LightSwitches.GetRefNr(0);
            affected->Delete();
            if (Glacier::ZGEOM* switchGeom = Glacier::ZGEOM::RefToPtr(switchRef))
            {
                if (Glacier::ZEventBase* lightSwitch = switchGeom->FindEvent("LightSwitch"))
                    static_cast<ZLightSwitch*>(lightSwitch)->CheckIfAllBroken();
            }
        }

        if ((m_Flags & AlignPivot) != 0 && !sameGeom)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            GetGeom()->GetRootTM(matrix, position);
            shards->SetRootTM(matrix, position);
        }

        if (m_pRemovals)
        {
            for (uint32_t i = 1; i <= m_pRemovals[0]; ++i)
            {
                Glacier::ZGEOM* geom = Glacier::ref_cast<Glacier::ZGEOM>(m_pRemovals[i]);
                if (geom && geom != GetGeom())
                    geom->MakeInactive();
            }
        }
        if (m_pRemains)
        {
            for (uint32_t i = 1; i <= m_pRemains[0]; ++i)
            {
                Glacier::ZGEOM* geom = Glacier::ref_cast<Glacier::ZGEOM>(m_pRemains[i]);
                if (geom && geom != GetGeom())
                {
                    geom->MakeActive();
                    geom->SendCommandRecursive(m_msgActivate, nullptr, nullptr);
                }
            }
        }

        // Raw PC bytes initialize and send one material DWORD, not the decompiler's two-word array.
        uint32_t material = m_rShardMaterial;
        Glacier::ZMat3x3 matrix;
        if (velocity)
            matrix = velocity->m_mMat;

        shards->MakeActive();
        shards->Freeze(false);
        for (Glacier::ZBaseGeom* child = shards->FirstChild(); child; child = child->Next())
        {
            child->MakeActive();
            child->Hide(false);
            if (material != 0)
                child->SendCommand(m_msgSetMaterial, &material, nullptr);
            child->SendCommand(m_msgThaw, nullptr, nullptr);

            if (velocity && explosion)
            {
                velocity->m_mMat = matrix;
                velocity->m_mMat.data[6] += Glacier::g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__) * randomness;
                velocity->m_mMat.data[4] += Glacier::g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__) * randomness;
                velocity->m_mMat.data[2] += Glacier::g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__) * randomness;
                child->SendCommand(m_msgSetVelocity, velocity, nullptr);
                child->SendCommand(m_msgExplodeBomb, explosion, nullptr);
            }
            else
            {
                child->SendCommand(m_msgActivate, nullptr, nullptr);
            }
        }

        if (leftovers)
        {
            for (uint32_t i = 0; i < leftovers->Count(); ++i)
                (*leftovers)[i]->MakeInactive();
        }
        Remove();
        if (!sameGeom)
            GetGeom()->MakeInactive();
    }

    // PC 0x577C60.
    void ZShatter::Activate()
    {
        if ((m_Flags & Frozen) != 0)
            return;

        Glacier::ZArray<Glacier::ZGEOM*> leftovers;
        Glacier::ZGROUP* shards;
        if (PrepareShards(shards, m_lShardCount, leftovers))
            Shatter(shards, nullptr, nullptr, 0.0f, &leftovers);
    }

    // PC 0x577D20.
    void ZShatter::HandleProjectileHit(Glacier::SHitInfo* hit)
    {
        if (!hit || (m_Flags & Frozen) != 0 || (m_Flags & ProjectileHit) == 0)
            return;

        auto* weapon = Glacier::ref_cast<Glacier::ZItemWeapon>(hit->rWeapon);
        if (!weapon)
            return;
        Glacier::ZItemTemplateWeapon* itemTemplate = weapon->GetWeaponTemplate();
        if (!itemTemplate || !(itemTemplate->CalcDamage(weapon, hit->fRange) > 0.0))
            return;

        const float impact = static_cast<float>(itemTemplate->CalcImpact(weapon, hit->fRange));
        Glacier::ZArray<Glacier::ZGEOM*> leftovers;
        Glacier::ZGROUP* shards;
        if (!PrepareShards(shards, m_lShardCount, leftovers))
            return;

        const float dt = Glacier::g_pSysInterface->DeltaFrameTime;
        // PC leaves m_fTime unwritten; CRigidBody::SetVelocity consumes only the two pose samples.
        Glacier::SRigidBodyVelocity velocity;
        Glacier::mreset(velocity.m_mMat.data);
        Glacier::mreset(velocity.m_mOldMat.data);
        velocity.m_vOldPos = {};
        Glacier::vnorm(velocity.m_vPos.Get(), hit->pColi->ln.Get());
        Glacier::vscalar(velocity.m_vPos.Get(), (dt * 980.0f - 2.5f) * impact);

        Glacier::SExplosionInfo explosion;
        explosion.m_vector = hit->pColi->cp;
        explosion.m_velocity = (dt * 9.0f + 0.03f) * impact;
        if (m_rShatterSound != 0)
        {
            Glacier::ZGEOM* owner = GetGeom();
            Glacier::ZBaseGeom* base = owner->BaseGeom();
            base->ParentGroup()->AddSound3d(base->m_mMat.data, base->m_vPos.Get(),
                                           m_rShatterSound, 17, owner->GetRef(), 0);
        }
        Shatter(shards, &velocity, &explosion, 0.0f, &leftovers);
    }

    // PC 0x577F90.
    void ZShatter::HandleCollision(Glacier::COLI* collision)
    {
        if (!collision || !(m_fCollisionThreshold <= 0.0f || collision->t >= m_fCollisionThreshold))
            return;

        Glacier::ZArray<Glacier::ZGEOM*> leftovers;
        Glacier::ZGROUP* shards;
        if (!PrepareShards(shards, m_lShardCount, leftovers))
            return;

        if (Glacier::ZEventBase* rigidBody = GetGeom()->FindEvent("QRigidBody"))
            rigidBody->Command(m_msgRemove, nullptr);

        Glacier::SRigidBodyVelocity velocity;
        Glacier::mreset(velocity.m_mMat.data);
        Glacier::mreset(velocity.m_mOldMat.data);
        velocity.m_vPos = collision->lp;
        velocity.m_vOldPos = {};
        const float dt = Glacier::g_pSysInterface->DeltaFrameTime;
        Glacier::SExplosionInfo explosion;
        explosion.m_vector = collision->cp;
        Glacier::vaddscalar(explosion.m_vector.Get(), explosion.m_vector.Get(), collision->ln.Get(), 2.0f);
        explosion.m_velocity = (collision->t - m_fCollisionThreshold) * (dt * 0.085f + 0.0003f);

        if (Glacier::ref_cast<Glacier::ZGEOM>(collision->ColiRef) && Glacier::g_pSysInterface->GetSoundDll())
        {
            uint32_t sound;
            if (m_rCollisionSoundMapping != 0)
            {
                const uint32_t material = collision->m_iColiMaterialDescId ? collision->m_iColiMaterialDescId : 1u;
                const int soundMaterial = *Glacier::BS_Runtime::ZMaterialDescriptionDB::Instance().GetProperty<int>(
                    Glacier::BS_Runtime::PT_ResID_Audio, material, m_SoundMaterial.m_Value);
                sound = Glacier::g_pSysInterface->GetSoundDll()->GetMapping(m_rCollisionSoundMapping, soundMaterial);
            }
            else
            {
                sound = m_rShatterSound;
            }

            Glacier::ZMat3x3 matrix;
            Glacier::mreset(matrix.data);
            Glacier::ZVector3 position{};
            GetGeom()->GetMatPos(matrix, position);
            Glacier::ZGEOM* owner = GetGeom();
            owner->BaseGeom()->ParentGroup()->AddSound3d(matrix.data, position.Get(), sound, 17, owner->GetRef(), 0);
        }
        Shatter(shards, &velocity, &explosion, 0.0f, &leftovers);
    }

    // PC 0x578280.
    void ZShatter::HandleExplodeBomb(Glacier::SExplosionInfo* explosion)
    {
        if (!explosion || (m_Flags & Frozen) != 0)
            return;

        Glacier::ZArray<Glacier::ZGEOM*> leftovers;
        Glacier::ZGROUP* shards;
        if (!PrepareShards(shards, m_lShardCount, leftovers))
            return;

        Glacier::SExplosionInfo shardExplosion = *explosion;
        Glacier::ZMat3x3 rootMatrix;
        Glacier::ZVector3 rootPosition;
        GetGeom()->GetRootTM(rootMatrix, rootPosition);
        Glacier::ZVector3 direction = rootPosition - shardExplosion.m_vector;
        direction.y *= 0.1f;
        const float distance = Glacier::vnorm(direction.Get());
        const float dt = Glacier::g_pSysInterface->DeltaFrameTime;

        Glacier::SRigidBodyVelocity velocity;
        Glacier::mreset(velocity.m_mMat.data);
        Glacier::mreset(velocity.m_mOldMat.data);
        velocity.m_vPos = direction;
        velocity.m_vOldPos = {};
        shardExplosion.m_velocity = (5.39f - distance * 0.0078f) * shardExplosion.m_velocity * (dt * 80.0f + 0.5f);
        Shatter(shards, &velocity, &shardExplosion, 200.0f / distance, &leftovers);
    }
}
