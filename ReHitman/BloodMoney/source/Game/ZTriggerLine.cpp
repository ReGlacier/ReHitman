#include <BloodMoney/Game/ZTriggerLine.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/PF4/ZMetaNode.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    ZTriggerLine::ZTriggerLine()
        : m_fLength(0.0f), m_vStart(0.0f), m_vDirection(0.0f)
        , m_lActorCount(0), m_lActorIndex(0), m_lActorType(0), m_lHeroType(0)
    {
        m_Location.m_Component = m_Location.m_Graph = -1;
        m_Location.m_Inside = m_Location.PADDING = 0;
    }
    const Glacier::RTP::ZPropertyInfo& ZTriggerLine::GetProperties() const { return Info; }
    void ZTriggerLine::Init()
    {
        ZASSERT(m_pBaseGeom);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position,direction;
        m_pBaseGeom->GetRootTM(matrix,position);
        Glacier::vscalar(direction,matrix.ZAxis(),-500.0f);
        SetLine(position,direction);
    }
    void ZTriggerLine::SetLine(const Glacier::ZVector3& start, const Glacier::ZVector3& direction)
    {
        m_vStart=start; m_vDirection=direction;
        m_fLength=Glacier::vnorm(m_vDirection);
        Glacier::vaddscalar(m_vCenter,m_vStart,m_vDirection,m_fLength*0.5f);
        Glacier::createmat(m_mBox,m_vDirection,nullptr);
        auto* engine=Glacier::g_pSysInterface->m_pEngineData;
        engine->m_pPathfinder4Data->MapLocation(m_vCenter,m_Location);
        m_lActorType=engine->m_pEntityTracker->ActorType();
        m_lHeroType=engine->m_pEntityTracker->HeroType();
        m_lActorCount=m_lActorIndex=0;
        m_fArmTime=static_cast<float>((Glacier::g_pSysInterface->FrameTime.secs+3072)*0.0009765625);
        m_bArmed=false;
        Glacier::COLI coli; coli.lp=m_vCenter; coli.ln=Glacier::ZVector3(0.0f,-200.0f,0.0f);
        const bool hit=engine->m_pRoot->ChkLineColi(&coli,Glacier::GT_StdObjs,2,0x200002,true,false);
        m_vSize=Glacier::ZVector3(150.0f,hit ? m_vStart.y-coli.cp.y+10.0f : 130.0f,m_fLength*0.5f);
    }
    int ZTriggerLine::Side(Glacier::ZGEOM* actor) const
    {
        Glacier::ZVector3 position(0.0f); actor->GetRootPoint(position);
        Glacier::vsub(position,position,m_vCenter); Glacier::vmtmul(position,m_mBox);
        const int side=position.x>0.0f ? 1 : 2;
        position.x=std::fabs(position.x); position.y=std::fabs(position.y); position.z=std::fabs(position.z);
        return position.x>=m_vSize.x || position.y>=m_vSize.y || position.z>=m_vSize.z ? 0 : side;
    }
    void ZTriggerLine::AddActor(Glacier::ZGEOM* actor,int side)
    {
        for (uint32_t i=0;i<m_lActorCount;++i) if (m_Actors[i].Actor==actor) return;
        if (m_lActorCount<10) m_Actors[m_lActorCount++]={actor,side};
    }
    void ZTriggerLine::RemoveActor(Glacier::ZGEOM* actor)
    {
        for (uint32_t i=0;i<m_lActorCount;++i)
            if (m_Actors[i].Actor==actor)
            {
                --m_lActorCount;
                if (i<m_lActorCount) m_Actors[i]=m_Actors[m_lActorCount];
                m_Actors[m_lActorCount]={nullptr,0};
                return;
            }
    }
    void ZTriggerLine::PollActors()
    {
        Glacier::PF4::ZInterface::ZResult results[50];
        const int count=Glacier::g_pSysInterface->m_pEngineData->m_pEntityTracker->GetClosest(m_Location,results,50,m_fLength,-1);
        m_lActorIndex=0;
        for (int i=0;i<count;++i)
        {
            auto* node=results[i].pNode;
            if (node->m_Type==m_lActorType || node->m_Type==m_lHeroType)
            {
                auto* actor=node->GetOwner<Glacier::ZGEOM>();
                if (const int side=Side(actor)) AddActor(actor,side);
            }
        }
    }
    void ZTriggerLine::FrameUpdate()
    {
        if (!m_bArmed)
        {
            if (Glacier::g_pSysInterface->FrameTime.secs<static_cast<int32_t>(m_fArmTime*1024.0f)) return;
            m_bArmed=true;
        }
        if (m_lActorIndex<m_lActorCount)
        {
            auto& actor=m_Actors[m_lActorIndex];
            if (const int side=Side(actor.Actor))
            {
                if (side!=actor.Side)
                {
                    actor.Side=side;
                    ZASSERT(m_pBaseGeom);
                    m_pBaseGeom->SendCommand(m_rTarget.GetRef(),m_Message,nullptr);
                }
                ++m_lActorIndex;
            }
            else RemoveActor(actor.Actor);
        }
        else PollActors();
    }
    int ZTriggerLine::Command(Glacier::ZMSGID message,Glacier::ZDATA)
    {
        ZASSERT(static_cast<bool>(m_RemoveMessage));
        if (message==static_cast<Glacier::ZMSGID>(m_RemoveMessage)) Remove();
        return 0;
    }
    namespace TriggerProperties
    {
        using namespace Glacier::RTP;
        static ZDataProperty<bool> Armed{{nullptr,nullptr,2},&VirtualTables::Data_bool,CLASS_PROPERTY(ZTriggerLine,m_bArmed)};
        static ZDataProperty<float> Time{{Armed,nullptr,2},&VirtualTables::Data_float,CLASS_PROPERTY(ZTriggerLine,m_fArmTime)};
        static ZDataProperty<float[3]> Direction{{Time,nullptr,2},&VirtualTables::Data_float_3,reinterpret_cast<decltype(Direction.m_Offset)>(CLASS_PROPERTY(ZTriggerLine,m_vDirection))};
        static ZDataProperty<float[3]> Start{{Direction,nullptr,2},&VirtualTables::Data_float_3,reinterpret_cast<decltype(Start.m_Offset)>(CLASS_PROPERTY(ZTriggerLine,m_vStart))};
        static ZDataProperty<float> Length{{Start,nullptr,1},&VirtualTables::Data_float,CLASS_PROPERTY(ZTriggerLine,m_fLength)};
        static ZDataProperty<Glacier::ZMsg> Message{{Length,nullptr,1},&VirtualTables::Data_ZMsg,reinterpret_cast<Glacier::ZMsg*>(CLASS_PROPERTY(ZTriggerLine,m_Message))};
        static ZDataProperty<Glacier::ZGEOMREF> Target{{Message,nullptr,1},&VirtualTables::Data_ZGEOMREF,CLASS_PROPERTY(ZTriggerLine,m_rTarget)};
    }
    DEFINE_ROUT_CLASS_NAMED(ZTriggerLine,ZGEOM,TriggerLine,48,0,0x809254,TriggerProperties::Target,Glacier::ZEventBase,nullptr);
    STATIC_CLASS_VAR_IMPL(ZTriggerLine,Glacier::ZMessageResolver,m_RemoveMessage,0x9B0A60,{"RemoveTriggerLine"});
}
