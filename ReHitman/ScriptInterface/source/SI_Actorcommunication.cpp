#include <SI/SI_Actorcommunication.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZActorCommunication.h>


namespace Glacier
{
    namespace
    {
        ZActorCommunication* ResolveActorCommunication()
        {
            auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
            return static_cast<ZActorCommunication*>(
                ZEventBuffer::Instance().ConvEventRefToPtr(pGameData->m_rActorCommunication));
        }
    }
    void Actorcommunication__Registerradiouser(ZREF rActor, int iChannel)
    {
        if (auto* pCommunication = ResolveActorCommunication())
            pCommunication->RegisterRadioUser(rActor, iChannel);
    }

    void Actorcommunication__Sendradiomessage(ZREF rActor, int iChannel, ZSC_EVENT event)
    {
        if (auto* pCommunication = ResolveActorCommunication())
            pCommunication->SendRadioMessage(rActor, iChannel, event.zmsg, event.pData);
    }

    void Actorcommunication__Sendradiomessagetoclosestn(ZREF rActor, int iChannel, int n, ZSC_EVENT event)
    {
        if (auto* pCommunication = ResolveActorCommunication())
            pCommunication->SendRadioMessageToClosestN(rActor, iChannel, n, event.zmsg, event.pData);
    }

    void Actorcommunication__Sendradiomessagetoneedeforce(ZREF rActor, int iChannel, float force, ZSC_EVENT event)
    {
        if (auto* pCommunication = ResolveActorCommunication())
            pCommunication->SendRadioMessageToNeededForce(rActor, iChannel, force, event.zmsg, event.pData);
    }

    void Actorcommunication__Sendrangedmessage(ZREF rActor, float range, ZSC_EVENT event)
    {
        if (auto* pCommunication = ResolveActorCommunication())
            pCommunication->SendRangedMessage(rActor, range, event.zmsg, event.pData);
    }

    void Actorcommunication__Sendglobalevent(ZREF rActor, ZSC_EVENT event)
    {
        if (auto* pCommunication = ResolveActorCommunication())
            pCommunication->SendGlobalEvent(rActor, event.zmsg, event.pData);
    }

    void Actorcommunication__Sendeventtoactorsinbox(ZREF rActor, ZSC_EVENT event)
    {
        if (ResolveActorCommunication() && rActor)
            ZActorCommunication::SendEventToActorsInBox(rActor, event.zmsg, event.pData);
    }

    void Actorcommunication__Sendeventtoactorsinbox2(ZREF rActor, ZSC_EVENT event)
    {
        if (ResolveActorCommunication() && rActor)
            ZActorCommunication::SendEventToActorsInBox2(rActor, event.zmsg, event.pData);
    }
}
