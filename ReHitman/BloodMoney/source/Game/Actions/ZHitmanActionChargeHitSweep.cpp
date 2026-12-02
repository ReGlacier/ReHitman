#include <BloodMoney/Game/Actions/ZHitmanActionChargeHit.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Animation/ZBone.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        // PC 0x428390, specialized to the symmetric box used by 0x615520.
        bool BoxFraction(const Glacier::ZVector3& half, const Glacier::ZVector3& origin,
            const Glacier::ZVector3& direction, float& fraction)
        {
            const float lower[3]={-half.x,-half.y,-half.z};
            const float upper[3]={half.x,half.y,half.z};
            const float p[3]={origin.x,origin.y,origin.z};
            const float d[3]={direction.x,direction.y,direction.z};
            ZASSERT(lower[0]<=upper[0] && lower[1]<=upper[1] && lower[2]<=upper[2]);
            if (lower[0]<=p[0] && p[0]<=upper[0] && lower[1]<=p[1] && p[1]<=upper[1] && lower[2]<=p[2] && p[2]<=upper[2])
            { fraction=0.0f; return true; }
            float t[3]={-1.0f,-1.0f,-1.0f};
            for (int i=0;i<3;++i)
                if (d[i]!=0.0f) t[i]=static_cast<float>(((d[i]>=0.0f?lower[i]:upper[i])-static_cast<double>(p[i]))/d[i]);
            const int axis=t[0]>=t[1] && t[0]>=t[2] ? 0 : (t[1]>=t[2]?1:2);
            const float selected=t[axis];
            for (int i=0;i<3;++i)
            {
                if (i==axis) continue;
                const double point=selected*static_cast<double>(d[i])+p[i];
                if (!(lower[i]<=point && point<=upper[i])) return false;
            }
            fraction=selected;
            return selected>=0.0f && selected<=1.0f;
        }
        void BoneBounds(Glacier::ZLNKOBJ& target, uint32_t index, Glacier::ZVector3& center, Glacier::ZVector3& size)
        {
            // PC 0x46F1D0 / 0x515FD0; use the existing typed bone resolver.
            const auto* bones=target.GetBoneModifier()->GetBones(&target);
            const auto& definition=target.GetBoneDefinitions()[index];
            Glacier::vmmul(center,definition.Center,bones[index]._Mat);
            Glacier::vadd(center,bones[index]._Pos);
            size=definition.Size;
            Glacier::TransformBox(bones[index]._Mat,size);
            Glacier::ZVector3 lower,upper;
            Glacier::vsub(lower,center,size); Glacier::vadd(upper,center,size);
            Glacier::vsub(size,upper,lower); Glacier::vscalar(size,0.5f); Glacier::vsub(center,upper,size);
        }
    }
    ZHM3Actor* ZHitmanActionChargeHit::Sweep(const Glacier::ZVector3& from, const Glacier::ZVector3& to, float radius)
    {
        Glacier::ZVector3 ray,center;
        Glacier::vsub(ray,to,from); Glacier::vscalar(center,ray,0.5f);
        Glacier::ZMat3x3 matrix;
        Glacier::createmat(matrix,center,nullptr);
        const Glacier::ZVector3 size(radius,radius,center.Length());
        Glacier::vadd(center,from);
        Glacier::ZBaseGeom* bases[256];
        const uint32_t count=Glacier::ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
            bases,bases+256,Glacier::GT_StdObjs,matrix,center,size,2,false,true,true);
        Glacier::ZLNKWHANDS* candidates[256];
        uint32_t candidateCount=0;
        for (uint32_t i=0;i<count;++i)
        {
            auto* geom=bases[i]->GetGeom();
            auto* linked=Glacier::geom_cast<Glacier::ZLNKWHANDS>(geom);
            if (!linked || geom==m_pOwner) continue;
            if ((m_pOwner->IsDerivedFrom<Glacier::ZLNKWHANDS>() && !geom->IsDerivedFrom<ZHM3Actor>())
                || m_pOwner->IsDerivedFrom<ZHitman3>())
                candidates[candidateCount++]=linked;
        }
        ZHM3Actor* last=nullptr;
        const Glacier::ZVector3 extent(radius,0.0f,radius);
        for (uint32_t i=0;i<candidateCount;++i)
        {
            auto* target=candidates[i];
            auto localStart=from;
            auto localRay=ray;
            target->GetLocalPoint(localStart);
            // PC wrapper 0x4E6980 transposes each non-root rotation.
            const auto transform=[](auto&& self, Glacier::ZBaseGeom* base, Glacier::ZVector3& vector)->void
            {
                if (auto* parent=base->Parent()) { self(self,parent,vector); Glacier::vmtmul(vector,base->m_mMat); }
            };
            transform(transform,target->BaseGeom(),localRay);
            float hitFraction=1.0f;
            auto halfExtent=extent;
            const uint32_t bone=target->CheckLineCollision(&hitFraction,localStart,localRay,halfExtent);
            if (static_cast<int32_t>(bone) <= 0) continue;
            const auto* lookup=Glacier::g_pRenderDll->m_pPrimControl->GetBoneIdToIndexLookup(target->BaseGeom()->m_lPrim);
            const uint32_t index=lookup[bone];
            m_lBodyPart=target->GetBoneDefinitions()[index].BodyPart;
            Glacier::ZMat3x3 boneMatrix;
            Glacier::ZVector3 boneCenter,half;
            target->GetBoneMatPos(&boneMatrix,&boneCenter,bone);
            BoneBounds(*target,index,boneCenter,half);
            auto localPoint=from;
            target->GetLocalPoint(localPoint);
            Glacier::vsub(localPoint,localPoint,boneCenter); Glacier::vmtmul(localPoint,boneMatrix);
            Glacier::ZVector3 reverse=localPoint; Glacier::vscalar(reverse,-1.0f);
            float fraction=0.0f;
            if (!BoxFraction(half,localPoint,reverse,fraction)) fraction=1.0f;
            target->GetRootPoint(boneCenter);
            Glacier::vsub(m_vDirection,boneCenter,from); Glacier::vscalar(m_vDirection,fraction);
            Glacier::vadd(m_vContact,from,m_vDirection); Glacier::vnorm(m_vDirection);
            last=static_cast<ZHM3Actor*>(target);
            if (m_fHitFraction>hitFraction)
            { m_fHitFraction=hitFraction; m_pTarget=last; GetActionId(); }
        }
        return last;
    }
}
