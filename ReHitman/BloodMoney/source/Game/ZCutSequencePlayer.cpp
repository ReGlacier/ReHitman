#include <BloodMoney/Game/ZCutSequencePlayer.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    using namespace Glacier;

    namespace CutSequencePlayerProperties
    {
        RTP::ZDataProperty<uint32_t> Sound{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZCutSequencePlayer, m_sound)};
        RTP::ZDataProperty<bool> AutoStart{
            .m_Node = {.m_Next = Sound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZCutSequencePlayer, field_6D)};
    }

    ZCutSequencePlayer::ZCutSequencePlayer()
        : field_48(nullptr), field_4C(nullptr), field_50(nullptr), field_60(0),
          m_isWaitingForReady(0), m_activeSound(0), field_6C(false)
    {
        m_MSG_CutSequence_StartScene = g_pEngineData->RegisterZMsg(
            "CutSequence_StartScene", 0, __FILE__, __LINE__);
    }

    ZCutSequencePlayer::~ZCutSequencePlayer()
    {
        if (field_48)
            ZUniMemory::Free(field_48);
    }

    const RTP::ZPropertyInfo& ZCutSequencePlayer::GetProperties() const { return Info; }

    void ZCutSequencePlayer::Init()
    {
        m_MSG_CutEnd = g_pEngineData->RegisterZMsg("CutEnd", 0, __FILE__, __LINE__);
        m_MSG_CutSequence_Start = g_pEngineData->RegisterZMsg("CutSequence_Start", 0, __FILE__, __LINE__);
        m_MSG_CutSequence_StartScene = g_pEngineData->RegisterZMsg("CutSequence_StartScene", 0, __FILE__, __LINE__);
        m_MSG_ReplyWhenReady = g_pEngineData->RegisterZMsg("ReplyWhenReady", 0, __FILE__, __LINE__);
        field_5C = 0;
        auto* list = static_cast<ZLIST*>(GetGeom());
        if (list->m_pZList->Count())
            list->m_pZList->Count();
        if (list->m_pZList)
        {
            RefRun run;
            list->m_pZList->RunInitNxtRef(&run);
            for (ZREF ref = list->m_pZList->RunNxtRef(&run); run; ref = list->m_pZList->RunNxtRef(&run))
                ZGEOM::RefToPtr(ref);
        }
        m_isPlaying = false;
    }

    void ZCutSequencePlayer::PlayCutScene()
    {
        auto* list = static_cast<ZLIST*>(GetGeom());
        if (g_pSysInterface->m_pSoundDll && m_sound && !m_activeSound)
        {
            m_activeSound = list->m_baseGeom->ParentGroup()->AddSound2d(m_sound);
            if (Glacier::ZSoundObject* sound = g_pEngineData->SRefToPtr(m_activeSound))
            {
                sound->SetPriority(9);
                field_6C = true;
                return;
            }
        }
        if (m_isWaitingForReady)
        {
            list->SendCommand(m_isWaitingForReady,
                g_pEngineData->RegisterZMsg("Ready", 0, __FILE__, __LINE__), nullptr);
            m_isWaitingForReady = 0;
        }
        m_isPlaying = true;
        if (field_5C <= list->m_pZList->Count() - 2)
        {
            ZGEOM* scene = ZGEOM::RefToPtr(list->m_pZList->GetRefNr(field_5C++));
            ZGEOM* camera = ZGEOM::RefToPtr(list->m_pZList->GetRefNr(field_5C++));
            if (scene && camera && (scene->GetObjectId() & ZLIST::m_Mask) == ZLIST::m_Id
                && (camera->GetObjectId() & ZCAMERA::m_Mask) == ZCAMERA::m_Id)
            {
                list->SendCommand(scene, m_MSG_CutSequence_Start, list);
                list->SendCommand(camera, m_MSG_CutSequence_StartScene, list);
            }
        }
    }

    void ZCutSequencePlayer::FrameUpdate()
    {
        if (field_6C && m_activeSound)
        {
            Glacier::ZSoundObject* sound = g_pEngineData->SRefToPtr(m_activeSound);
            if (!sound || sound->m_fLatency != 0.0f)
            {
                PlayCutScene();
                field_6C = false;
            }
        }
        if (field_6D)
        {
            field_6D = false;
            PlayCutScene();
        }
    }

    int ZCutSequencePlayer::Command(ZMSGID command, ZDATA data)
    {
        auto* game = static_cast<ZHM3GameData*>(g_pGameData);
        if (command == m_MSG_CutEnd)
        {
            Glacier::ZSoundObject* sound = g_pEngineData->SRefToPtr(m_activeSound);
            m_activeSound = 0;
            if (sound)
                sound->Stop();
            if (game->m_OSD)
                game->m_OSD->ClearSubtitle();
            m_isPlaying = false;
            auto* list = static_cast<ZLIST*>(GetGeom());
            if (field_5C <= list->m_pZList->Count() - 2)
                PlayCutScene();
            else
            {
                field_5C = 0;
                if (field_60)
                {
                    ZREF ref = list->GetRef();
                    list->SendCommand(field_60, m_MSG_CutEnd, reinterpret_cast<void*>(ref));
                    field_60 = 0;
                }
            }
        }
        else if (command == m_MSG_CutSequence_StartScene)
        {
            int disabled = 0;
            g_pEngineData->GetSceneCom()->GetVal("HitmanDisabled", &disabled);
            if (disabled || (game->m_Hitman3 && game->m_Hitman3->m_bDeathSequenceActive)
                || g_pSysInterface->WindowFirst->m_lInCutSequence)
            {
                ZREF ref = GetGeom()->GetRef();
                int queueAddress = 0;
                g_pEngineData->GetSceneCom()->GetVal("16_9_Queue", &queueAddress);
                auto* queue = reinterpret_cast<REFTAB*>(queueAddress);
                if (queue && !queue->Find(ref))
                {
                    auto* entry = reinterpret_cast<SCutSequencePlayerQueueEntry*>(queue->Add(ref));
                    entry->m_Caller = field_60;
                    entry->m_Message = m_MSG_CutSequence_StartScene;
                }
            }
            else
            {
                field_60 = data ? *static_cast<ZREF*>(data) : 0;
                PlayCutScene();
            }
        }
        else if (command == m_MSG_ReplyWhenReady && data)
        {
            auto& ref = *static_cast<ZREF*>(data);
            m_isWaitingForReady = ref;
            ref = 0;
        }
        return 0;
    }

    DEFINE_ROUT_CLASS_NAMED(ZCutSequencePlayer, ZLIST, CutSequencePlayer, 0x30, 0,
        0x80E778, CutSequencePlayerProperties::AutoStart, ZEventBase, nullptr);
}
