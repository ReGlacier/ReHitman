#include <Glacier/GameBase/ZActorCommunication.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>


namespace Glacier
{
    ZActorCommunication::ZActorCommunication()
        : CBaseEvent<ZBoxPrimitive>()
    {
        m_iNrOfRadioUsers = 0;
        m_pActorList = nullptr;
        memset(m_aRadioUsers, 0, sizeof(m_aRadioUsers));
    }

    ZActorCommunication::~ZActorCommunication() = default;

    void ZActorCommunication::sRadioOwner::LoadSave(ISerializerStream& stream)
    {
        stream.Exchange("rUser", rUser);

        auto iChannelValue = static_cast<char>(iChannel);
        stream.Exchange("iChannel", iChannelValue);
        iChannel = static_cast<uint8_t>(iChannelValue);
    }

    bool ZActorCommunication::PostLoad(ISerializerStream& stream)
    {
        const bool bResult = ZEventBase::PostLoad(stream);

        if (!stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
        {
            return bResult;
        }

        for (int32_t i = 0; i < m_iNrOfRadioUsers; ++i)
        {
            m_aRadioUsers[i].LoadSave(stream);
        }

        return bResult;
    }

    void ZActorCommunication::PostSave(ISerializerStream& stream)
    {
        if (!stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
        {
            return;
        }

        for (int32_t i = 0; i < m_iNrOfRadioUsers; ++i)
        {
            m_aRadioUsers[i].LoadSave(stream);
        }
    }

    RTP::ZPropertyInfo& ZActorCommunication::GetProperties() const
    {
        return ZActorCommunication::Info;
    }

    void ZActorCommunication::Init()
    {
        static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_rActorCommunication = GetRef();
    }

    void ZActorCommunication::Init2()
    {
        m_pActorList = ZLIST::m_TrackLinkObjectsInstance;
    }

    void ZActorCommunication::CopyData(const ZEventBase* Source)
    {
        // Empty in every build: the compiler folds it onto the shared no-op vtable slot.
        (void)Source;
    }

    void ZActorCommunication::RegisterRadioUser(ZREF rActor, uint32_t iChannel)
    {
        if (m_iNrOfRadioUsers >= 100)
        {
            ZWARN1("Couldn't register any more radioUsers, in ZActorCommunication");
            return;
        }

        m_aRadioUsers[m_iNrOfRadioUsers].rUser = rActor;
        m_aRadioUsers[m_iNrOfRadioUsers].iChannel = static_cast<uint8_t>(iChannel);
        ++m_iNrOfRadioUsers;

        ZGEOM* pGeom = ZGEOM::RefToPtr(rActor);
        if (!pGeom || !pGeom->IsDerivedFrom<Hitman::ZHM3Actor>())
            ZWARN2("non actor registered as radio user, this may cause unexpected behaviors");
    }

    bool ZActorCommunication::IsReceiverDead(ZGEOM* pGeom) const
    {
        if (!pGeom)
        {
            return true;
        }

        auto* pActor = geom_cast<Hitman::ZHM3Actor>(pGeom);
        return pActor && pActor->IsDead();
    }

    void ZActorCommunication::CalculateDistances(ZREF rActor, int iChannel, float* pOrigin, float* pDistances)
    {
        for (int32_t i = 0; i < m_iNrOfRadioUsers; ++i)
        {
            pDistances[i] = -1.0f;

            if (iChannel != static_cast<int8_t>(m_aRadioUsers[i].iChannel) || rActor == m_aRadioUsers[i].rUser)
            {
                continue;
            }

            ZGEOM* pReceiver = ZGEOM::RefToPtr(m_aRadioUsers[i].rUser);
            if (!pReceiver || IsReceiverDead(pReceiver))
            {
                continue;
            }

            ZVector3 vReceiverPos;
            vreset(vReceiverPos);
            pReceiver->GetRootPoint(vReceiverPos);

            pDistances[i] = vdist(pOrigin, vReceiverPos);
        }
    }

    void ZActorCommunication::SendRadioMessage(ZREF rActor, int iChannel, uint16_t message, void* pData)
    {
        for (int32_t i = 0; i < m_iNrOfRadioUsers; ++i)
        {
            if (iChannel != static_cast<int8_t>(m_aRadioUsers[i].iChannel) || rActor == m_aRadioUsers[i].rUser)
            {
                continue;
            }

            ZGEOM* pReceiver = ZGEOM::RefToPtr(m_aRadioUsers[i].rUser);
            if (pReceiver && !IsReceiverDead(pReceiver))
            {
                pReceiver->SendCommand(message, pData, nullptr);
            }
        }
    }

    void ZActorCommunication::SendRadioMessageToClosestN(ZREF rActor, int iChannel, int iNrOfReceivers, uint16_t message, void* pData)
    {
        ZGEOM* pSender = ZGEOM::RefToPtr(rActor);
        if (!pSender)
        {
            return;
        }

        ZVector3 vSenderPos;
        vreset(vSenderPos);
        pSender->GetRootPoint(vSenderPos);

        float aDistances[100];
        CalculateDistances(rActor, iChannel, vSenderPos, aDistances);

        if (iNrOfReceivers <= 0)
        {
            return;
        }

        int32_t iSent = 0;
        do
        {
            bool bFound = false;
            int32_t iClosest = 0;
            float fClosestDistance = 1.0e20f;

            for (int32_t i = 0; i < m_iNrOfRadioUsers; ++i)
            {
                if (aDistances[i] != -1.0f && fClosestDistance > aDistances[i])
                {
                    bFound = true;
                    fClosestDistance = aDistances[i];
                    iClosest = i;
                }
            }

            if (!bFound)
            {
                break;
            }

            const ZREF rReceiver = m_aRadioUsers[iClosest].rUser;
            aDistances[iClosest] = -1.0f;

            ZGEOM* pReceiver = ZGEOM::RefToPtr(rReceiver);
            if (pReceiver)
            {
                pReceiver->SendCommand(message, pData, nullptr);
            }

            ++iSent;
        } while (iSent < iNrOfReceivers);
    }

    float ZActorCommunication::SendRadioMessageToNeededForce(ZREF rActor, int iChannel, float fForce, uint16_t message, void* pData)
    {
        ZGEOM* pSender = ZGEOM::RefToPtr(rActor);
        if (!pSender)
        {
            return 0.0f;
        }

        ZVector3 vSenderPos;
        vreset(vSenderPos);
        pSender->GetRootPoint(vSenderPos);

        float aDistances[100];
        CalculateDistances(rActor, iChannel, vSenderPos, aDistances);

        float fTotalForce = 0.0f;
        if (!(fForce > 0.0f))
        {
            return fTotalForce;
        }

        bool bFound = true;
        while (bFound)
        {
            bFound = false;
            int32_t iClosest = 0;
            float fClosestDistance = 1.0e20f;

            for (int32_t i = 0; i < m_iNrOfRadioUsers; ++i)
            {
                if (aDistances[i] != -1.0f && fClosestDistance > aDistances[i])
                {
                    bFound = true;
                    fClosestDistance = aDistances[i];
                    iClosest = i;
                }
            }

            if (bFound)
            {
                const ZREF rReceiver = m_aRadioUsers[iClosest].rUser;
                aDistances[iClosest] = -1.0f;

                ZGEOM* pReceiver = ZGEOM::RefToPtr(rReceiver);
                if (pReceiver->IsDerivedFrom<Hitman::ZHM3Actor>())
                {
                    // PC 0x654C90 filters HM3 actors before the inherited +0x544 combat-strength slot.
                    const float fStrength = static_cast<Hitman::ZHM3Actor*>(pReceiver)->GetCombatStrength();
                    if (fStrength != 0.0f)
                    {
                        pReceiver->SendCommand(message, pData, nullptr);
                        fTotalForce += fStrength;
                    }
                }
            }

            if (fTotalForce >= fForce)
            {
                break;
            }
        }

        return fTotalForce;
    }

    void ZActorCommunication::SendRangedMessage(ZREF rActor, float fRange, uint16_t message, void* pData)
    {
        ZGEOM* pSender = ZGEOM::RefToPtr(rActor);
        if (!pSender)
        {
            return;
        }

        ZVector3 vSenderPos;
        vreset(vSenderPos);
        pSender->GetRootPoint(vSenderPos);

        if (!m_pActorList || !m_pActorList->m_pZList)
        {
            return;
        }

        REFTAB* pActors = m_pActorList->m_pZList;
        RefRun run;
        pActors->RunInitNxtRef(&run);
        for (uint32_t rActorRef = pActors->RunNxtRef(&run); run; rActorRef = pActors->RunNxtRef(&run))
        {
            ZGEOM* pReceiver = ZGEOM::RefToPtr(rActorRef);
            if (!pReceiver || rActorRef == rActor || IsReceiverDead(pReceiver))
            {
                continue;
            }

            ZVector3 vReceiverPos;
            vreset(vReceiverPos);
            pReceiver->GetRootPoint(vReceiverPos);

            if (vdist(vSenderPos, vReceiverPos) < fRange)
            {
                pReceiver->SendCommand(message, pData, nullptr);
            }
        }
    }

    void ZActorCommunication::SendGlobalEvent(ZREF rActor, uint16_t message, void* pData)
    {
        for (int32_t i = 0; i < m_iNrOfRadioUsers; ++i)
        {
            if (rActor == m_aRadioUsers[i].rUser)
            {
                continue;
            }

            ZGEOM* pReceiver = ZGEOM::RefToPtr(m_aRadioUsers[i].rUser);
            if (pReceiver && !IsReceiverDead(pReceiver))
            {
                pReceiver->SendCommand(message, pData, nullptr);
            }
        }
    }

    void ZActorCommunication::SendEventToActorsInBox(ZREF rActor, uint16_t message, void* pData)
    {
        ZGEOM* pBox = ZGEOM::RefToPtr(rActor);
        if (!pBox || !pBox->IsDerivedFrom<ZBoxPrimitive>())
        {
            return;
        }

        pBox->CalcCenSize();

        const ZVector3 vSize = pBox->Size();
        const float fRadius = vlen(vSize);

        ZVector3 vWorldPos;
        vreset(vWorldPos);
        pBox->GetWorldPosition(vWorldPos);

        PF4::ZLocation kLocation;
        g_pEngineData->m_pPathfinder4Data->MapLocation(vWorldPos, kLocation);

        ZEntityTracker* pTracker = g_pEngineData->m_pEntityTracker;
        const int32_t iActorType = pTracker->m_ActorTypeId;
        const int32_t iHeroType = pTracker->m_HeroTypeId;

        PF4::ZInterface::ZResult aResults[1000];
        const int32_t iCount = pTracker->GetClosest(kLocation, aResults, 1000, fRadius, -1);

        for (int32_t i = 0; i < iCount; ++i)
        {
            PF4::ZMetaNode* pNode = aResults[i].pNode;
            if (!pNode || (pNode->m_Type != iActorType && pNode->m_Type != iHeroType))
            {
                continue;
            }

            ZGEOM* pTarget = static_cast<ZGEOM*>(pNode->m_Data);
            if (!pTarget)
            {
                continue;
            }

            ZVector3 vTargetPos;
            vreset(vTargetPos);
            pTarget->GetRootPoint(vTargetPos);
            pBox->GetLocalPoint(vTargetPos);

            if (pBox->CheckPointInside(vTargetPos, 0.0f))
            {
                pTarget->SendCommand(message, pData, nullptr);
            }
        }
    }

    void ZActorCommunication::SendEventToActorsInBox2(ZREF rActor, uint16_t message, void* pData)
    {
        ZGEOM* pBox = ZGEOM::RefToPtr(rActor);
        if (!pBox || !pBox->IsDerivedFrom<ZBoxPrimitive>())
        {
            return;
        }

        ZLIST* pList = g_pGameData->m_pTrackLinkObjectList;
        if (!pList || !pList->m_pZList)
        {
            return;
        }

        REFTAB* pObjects = pList->m_pZList;
        RefRun run;
        pObjects->RunInitNxtRef(&run);
        for (uint32_t rObject = pObjects->RunNxtRef(&run); run; rObject = pObjects->RunNxtRef(&run))
        {
            ZGEOM* pTarget = ZGEOM::RefToPtr(rObject);
            if (!pTarget)
            {
                continue;
            }

            ZVector3 vTargetPos;
            vreset(vTargetPos);
            pTarget->GetRootPoint(vTargetPos);
            pBox->GetLocalPoint(vTargetPos);

            if (pBox->CheckPointInside(vTargetPos, 0.0f))
            {
                pTarget->SendCommand(message, pData, nullptr);
            }
        }
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZDataProperty<int> RadioUserCount
        {
            .m_Node = {
                .m_Next = nullptr,
                .m_Name = nullptr,
                .m_Filter = 2
            },
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZActorCommunication, m_iNrOfRadioUsers)
        };
    }

    // PC Info bypasses the attached geometry's property chain.
    DEFINE_ROUT_CLASS_NAMED(ZActorCommunication, ZBoxPrimitive, ActorCommunication, 0, 0,
        0x00814A70, cProperties::RadioUserCount, ZEventBase, nullptr);
#   pragma endregion
}
