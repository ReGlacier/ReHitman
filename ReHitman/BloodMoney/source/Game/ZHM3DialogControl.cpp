#include <BloodMoney/Game/ZHM3DialogControl.h>

#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <cstdio>
#include <cstring>

#ifdef PlaySound
#   undef PlaySound
#endif

namespace Hitman
{
    namespace
    {
        Glacier::ZMSGID s_msgReady;
        Glacier::ZMessageResolver s_msgSoundStopped{"MSG_SOUNDNOTIFYSTOPPED"};

        ZHM3GameData& GameData()
        {
            return *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        }

        bool IncludesHitman(Glacier::ZLNKWHANDS* first, Glacier::ZLNKWHANDS* second)
        {
            return first->IsDerivedFrom<ZHitman3>() || second->IsDerivedFrom<ZHitman3>();
        }

        void ClearLookAt(Glacier::ZLNKWHANDS* actor)
        {
            if (actor)
            {
                if (auto* model = actor->Model())
                {
                    auto& target = model->m_Targets[0];
                    target.m_Pos2.Reset();
                    target.m_Weight2 = 0.0f;
                    target.m_LookAt2.m_Mode = 34;
                    target.m_LookAt2.m_Speed = 0.0f;
                }
            }
        }
    }

    ZHM3DialogControl::ZHM3DialogControl()
        : m_pFirstActor(nullptr), m_pSecondActor(nullptr), m_pCurrentSpeaker(nullptr),
          m_iNextLine(0), m_fAdvanceDelay(0.0f), m_rDialogSound(0),
          m_lDialogFlags(AnimateFirst | AnimateSecond | Skippable | CameraSetupPending),
          m_vHMPositionBeforeDialog(0.0f, 0.0f, 0.0f), m_rEndNotifyTarget(0)
    {
        // PC 0x6453B0 initializes all 200 entries, independently of the active count.
        for (auto& entry : m_SpeechHistory.m_Array)
            entry = {0, 0};
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        m_msgDialogPlaying = engine->RegisterZMsg("MSG_DIALOGPLAYING", 0, __FILE__, __LINE__);
        s_msgReady = engine->RegisterZMsg("Ready", 0, __FILE__, __LINE__);
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3DialogControl::GetProperties() const
    {
        return Info;
    }

    void ZHM3DialogControl::Init()
    {
        GameData().m_DialogControl = this;
        m_SpeechHistory.Clear();
    }

    void ZHM3DialogControl::PostSave(Glacier::ISerializerStream& stream)
    {
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            stream.Exchange("Vars", m_lDialogFlags);
    }

    bool ZHM3DialogControl::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = ZBaseConRout::PostLoad(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            stream.Exchange("Vars", m_lDialogFlags);
        return result;
    }

    void ZHM3DialogControl::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        // PC 0x645020 includes the count and the entire fixed-capacity history.
        stream.ExchangeRaw("LastTimeOfSpeech", &m_SpeechHistory, sizeof(m_SpeechHistory));
    }

    void ZHM3DialogControl::SetLookAt(Glacier::ZLNKWHANDS* first, Glacier::ZLNKWHANDS* second)
    {
        if (!first || !second)
            return;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        second->GetBoneMatPos(&matrix, &position, 7);
        second->GetRootPoint(position);
        if (auto* model = first->Model())
        {
            auto& target = model->m_Targets[0];
            target.m_Pos2 = position;
            target.m_Weight2 = 1.0f;
            target.m_LookAt2.m_Mode = 34;
            target.m_LookAt2.m_Speed = 2.0f;
        }
    }

    void ZHM3DialogControl::TurnActor(Glacier::ZLNKWHANDS* first, Glacier::ZLNKWHANDS* second)
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        first->GetRootTM(matrix, position);
        second->GetWorldPosition(position);
        first->ForceFacing(position);
        SetLookAt(first, second);
    }

    void ZHM3DialogControl::StartDialog(Glacier::ZLNKWHANDS* first, Glacier::ZLNKWHANDS* second,
        const char* baseName, const char* firstRoleSuffix, const char* secondRoleSuffix,
        int firstLine, bool turnFirst, bool turnSecond, bool animateFirst, bool animateSecond)
    {
        m_lDialogFlags &= ~WaitingForReady;
        ZASSERT(first && second);
        m_pFirstActor = first;
        m_pSecondActor = second;
        auto& game = GameData();
        auto* hitman = game.m_Hitman3;
        if (IncludesHitman(first, second))
        {
            hitman->CancelSuitcasePackUnpack();
            if (m_lDialogFlags & HMPositionSpecified)
            {
                hitman->SetMovePoolWeight(0.0f);
                Glacier::ZMat3x3 matrix;
                Glacier::ZVector3 position;
                hitman->GetRootTM(matrix, position);
                hitman->SetRootTM(matrix, m_vHMPositionBeforeDialog);
            }
        }
        m_DialogBaseName = baseName;
        m_FirstRoleSuffix = firstRoleSuffix;
        m_SecondRoleSuffix = secondRoleSuffix;
        m_lDialogFlags = (m_lDialogFlags & ~(AnimateFirst | AnimateSecond))
            | (animateFirst ? AnimateFirst : 0) | (animateSecond ? AnimateSecond : 0);
        first->SetDialog(true);
        second->SetDialog(true);
        if (turnFirst)
            TurnActor(first, second);
        if (turnSecond)
            TurnActor(second, first);
        m_lDialogFlags = (m_lDialogFlags & ~(OneLiner | TrackFirstLookAt | TrackSecondLookAt))
            | Playing | AdvancePending | CameraSetupPending
            | (firstLine == -1 ? OneLiner : 0)
            | (turnFirst ? TrackFirstLookAt : 0) | (turnSecond ? TrackSecondLookAt : 0);
        m_pCurrentSpeaker = nullptr;
        m_iNextLine = firstLine;
        m_fAdvanceDelay = 0.0f;
        hitman->ClearLinkedActions();
        hitman->StopAllAnims(false);
        hitman->DisableControls(false);
        if (hitman->m_CurrentStatus & 0x800)
            hitman->DisableT1();
        game.m_LevelControl->Command(m_msgDialogPlaying, reinterpret_cast<Glacier::ZDATA>(1));
        FrameUpdate();
    }

    void ZHM3DialogControl::FrameUpdate()
    {
        if ((m_lDialogFlags & WaitingForReady) || !(m_lDialogFlags & Playing))
            return;
        auto* gui = GameData().m_Gui;
        const bool skip = gui->m_bSkipDialog;
        gui->m_bSkipDialog = false;
        if (skip && (m_lDialogFlags & Skippable))
        {
            StopDialog();
            return;
        }
        if (m_lDialogFlags & TrackFirstLookAt)
            SetLookAt(m_pFirstActor, m_pSecondActor);
        if (m_lDialogFlags & TrackSecondLookAt)
            SetLookAt(m_pSecondActor, m_pFirstActor);
        m_fAdvanceDelay = static_cast<float>(m_fAdvanceDelay - Glacier::g_pSysInterface->DeltaFrameTime);
        if (m_fAdvanceDelay <= 0.0f && (m_lDialogFlags & AdvancePending))
        {
            m_lDialogFlags &= ~AdvancePending;
            Next();
        }
    }

    int ZHM3DialogControl::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        ZASSERT(s_msgSoundStopped.m_MessageID);
        if (command == s_msgSoundStopped.m_MessageID)
            m_lDialogFlags |= AdvancePending;
        else if (command == s_msgReady)
            DoStopDialog();
        return 0;
    }

    bool ZHM3DialogControl::Next()
    {
        if ((m_lDialogFlags & OneLiner) && m_iNextLine == 0)
        {
            StopDialog();
            return false;
        }
        auto* oldSpeaker = m_pCurrentSpeaker;
        auto* speaker = oldSpeaker == m_pFirstActor ? m_pSecondActor : m_pFirstActor;
        char key[256]{};
        const char* preferredSuffix = oldSpeaker == m_pFirstActor
            ? m_SecondRoleSuffix.c_str() : m_FirstRoleSuffix.c_str();
        const char* fallbackSuffix = oldSpeaker == m_pFirstActor
            ? m_FirstRoleSuffix.c_str() : m_SecondRoleSuffix.c_str();
        if (m_lDialogFlags & OneLiner)
            std::strcpy(key, m_DialogBaseName.c_str());
        else
            std::sprintf(key, "%s%.2d%s", m_DialogBaseName.c_str(), m_iNextLine, preferredSuffix);
        auto* resources = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        if (!resources->HasResource(key))
        {
            speaker = oldSpeaker == m_pFirstActor ? m_pFirstActor : m_pSecondActor;
            std::sprintf(key, "%s%.2d%s", m_DialogBaseName.c_str(), m_iNextLine, fallbackSuffix);
            if (!resources->HasResource(key))
            {
                StopDialog();
                return false;
            }
        }
        m_pCurrentSpeaker = speaker;
        auto& game = GameData();
        auto* hitman = game.m_Hitman3;
        auto* listener = speaker == m_pFirstActor ? m_pSecondActor : m_pFirstActor;
        if (speaker != oldSpeaker)
        {
            if (m_lDialogFlags & CameraSetupPending)
            {
                if (game.m_Gui->m_bMapOpen)
                    game.m_OSD->ShowMap(false);
                hitman->m_pCameraControl->SetupDialogCamera(listener->GetRef(), speaker->GetRef());
                hitman->m_pCameraControl->PushCameraMode(eCameraMode_Dialog);
                if (!m_rDialogSound)
                {
                    auto* sound = game.GetAudioEffectsInterface().PlaySound(2);
                    m_rDialogSound = Glacier::g_pSysInterface->m_pEngineData->SPtrToRef(sound);
                }
                m_lDialogFlags &= ~CameraSetupPending;
            }
            else
                hitman->m_pCameraControl->SwapDialogCameraActors();
        }
        if (Glacier::g_pSysInterface->m_pSoundDll)
        {
            Glacier::Resource resource;
            resources->GetResource(key, &resource);
            const uint32_t soundId = resource.GetSoundResourceId();
            if (speaker && soundId)
            {
                const auto ref = speaker->PlaySpeechResource(soundId, 0);
                if (ref)
                {
                    if (auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(ref))
                    {
                        ZASSERT(m_pBaseGeom);
                        sound->AddNotifyTarget(m_pBaseGeom->GetRef());
                        sound->m_lSoundFlags &= ~4u;
                        game.m_OSD->m_bSubtitleAutoClear = false;
                    }
                }
            }
        }
        if (speaker && !speaker->IsSpeechPlaying())
        {
            m_lDialogFlags |= AdvancePending;
            m_fAdvanceDelay = 5.0f;
        }
        else
            m_fAdvanceDelay = 2.0f;
        game.m_OSD->SetSubtitle(key, 0.0f);
        ++m_iNextLine;
        const int variant = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) >= 0.5f;
        if (m_lDialogFlags & (speaker == m_pFirstActor ? AnimateFirst : AnimateSecond))
            speaker->DialogTalk(variant);
        if (m_lDialogFlags & (speaker == m_pFirstActor ? AnimateSecond : AnimateFirst))
            listener->DialogListen(variant);
        hitman->PlayAnimSegment(hitman->m_pStandDoNothing, 5, 0.0f, -1.0f, 1.0f);
        speaker->SendCommand(2158, nullptr, nullptr);
        return true;
    }

    void ZHM3DialogControl::StopDialog()
    {
        if (!m_rEndNotifyTarget || !m_msgEndNotify)
        {
            DoStopDialog();
            return;
        }
        auto* target = Glacier::ZGEOM::RefToPtr(m_rEndNotifyTarget);
        if (!target)
            return;
        target->SendCommand(m_msgEndNotify, nullptr, nullptr);
        ZASSERT(m_pBaseGeom);
        Glacier::ZREF reply = m_pBaseGeom->GetRef();
        const auto ready = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "ReplyWhenReady", 0, __FILE__, __LINE__);
        target->SendCommand(ready, &reply, nullptr);
        if (reply)
            DoStopDialog();
        else
        {
            m_lDialogFlags |= WaitingForReady;
            m_rEndNotifyTarget = 0;
            m_msgEndNotify = 0;
        }
    }

    void ZHM3DialogControl::DoStopDialog()
    {
        m_lDialogFlags &= ~WaitingForReady;
        auto& game = GameData();
        auto* hitman = game.m_Hitman3;
        game.m_LevelControl->Command(m_msgDialogPlaying, nullptr);
        if (m_pFirstActor)
            m_pFirstActor->StopAllAnims(false);
        if (m_pSecondActor)
            m_pSecondActor->StopAllAnims(false);
        if (m_pFirstActor)
            m_pFirstActor->StopSpeech(true);
        if (m_pSecondActor)
            m_pSecondActor->StopSpeech(true);
        hitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        game.m_OSD->ClearSubtitle();
        hitman->EnableControls();
        if (m_pFirstActor)
            m_pFirstActor->SetDialog(false);
        if (m_pSecondActor)
            m_pSecondActor->SetDialog(false);
        ClearLookAt(m_pFirstActor);
        ClearLookAt(m_pSecondActor);
        m_lDialogFlags = (m_lDialogFlags & ~(Playing | Skippable)) | Skippable;
        if ((m_lDialogFlags & HMPositionSpecified) && IncludesHitman(m_pFirstActor, m_pSecondActor))
            hitman->SetMovePoolWeight(1.0f);
        m_pCurrentSpeaker = nullptr;
        m_pSecondActor = nullptr;
        m_pFirstActor = nullptr;
        m_lDialogFlags &= ~HMPositionSpecified;
        m_vHMPositionBeforeDialog.Reset();
        m_lDialogFlags |= AnimateFirst | AnimateSecond;
        auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(m_rDialogSound);
        m_rDialogSound = 0;
        if (sound)
            sound->Stop();
    }

    void ZHM3DialogControl::SetDialogSkipable(bool value)
    {
        m_lDialogFlags = (m_lDialogFlags & ~Skippable) | (value ? Skippable : 0);
    }

    bool ZHM3DialogControl::IsPlaying() const
    {
        return (m_lDialogFlags & Playing) != 0;
    }

    uint32_t ZHM3DialogControl::GetDialogFlags() const
    {
        return m_lDialogFlags;
    }

    void ZHM3DialogControl::NotifyOnEnd(Glacier::ZREF target, Glacier::ZMSGID event)
    {
        m_rEndNotifyTarget = target;
        m_msgEndNotify = event;
    }

    void ZHM3DialogControl::SetHMPositionBeforeDialog(const Glacier::ZVector3& position)
    {
        m_vHMPositionBeforeDialog = position;
        m_lDialogFlags |= HMPositionSpecified;
    }

    int32_t ZHM3DialogControl::GetLastTimeOfSpeech(uint32_t originalSound) const
    {
        for (uint32_t i = 0; i < m_SpeechHistory.Count(); ++i)
        {
            const auto& entry = m_SpeechHistory.m_Array[i];
            if (entry.m_lOriginalSound == originalSound)
                return entry.m_lLastPlayedTicks;
        }
        return 0;
    }

    void ZHM3DialogControl::SetLastTimeOfSpeech(uint32_t originalSound, int32_t ticks)
    {
        for (uint32_t i = 0; i < m_SpeechHistory.Count(); ++i)
        {
            auto& entry = m_SpeechHistory.m_Array[i];
            if (entry.m_lOriginalSound == originalSound)
            {
                entry.m_lLastPlayedTicks = ticks;
                return;
            }
        }
        if (m_SpeechHistory.Count() < m_SpeechHistory.TotalNrEntries())
            m_SpeechHistory.Push({originalSound, ticks});
    }

    namespace DialogProperties
    {
        using namespace Glacier;

        static ZGEOM*& ActorStorage(RTP::ZDataProperty<ZGEOM*>* property, ZSerializableBase& object)
        {
            return *reinterpret_cast<ZGEOM**>(reinterpret_cast<uint8_t*>(&object)
                + reinterpret_cast<uintptr_t>(property->m_Offset));
        }

        static void LoadActor(RTP::ZDataProperty<ZGEOM*>* property, ISerializerStream& stream,
                              ZSerializableBase& object)
        {
            ZREF ref = 0;
            if (stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
                stream.Exchange(property->m_Node.m_Name, ref);
            else
            {
                const char* name = nullptr;
                stream.Exchange(property->m_Node.m_Name, name);
                ref = g_pSysInterface->m_pEngineData->GetREFByName(name);
            }
            ActorStorage(property, object) = ZGEOM::RefToPtr(ref);
        }

        static void SaveActor(RTP::ZDataProperty<ZGEOM*>* property, ISerializerStream& stream,
                              ZSerializableBase& object)
        {
            ZASSERT(stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame));
            auto* actor = ActorStorage(property, object);
            ZREF ref = actor ? actor->GetRef() : 0;
            stream.Exchange(property->m_Node.m_Name, ref);
        }

        static RTP::tVirtualTable<RTP::ZDataProperty<ZGEOM*>> ActorTable{LoadActor, SaveActor};

        static RTP::ZDataProperty<float[3]> Position{
            .m_Node = {nullptr, nullptr, 2}, .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZHM3DialogControl, m_vHMPositionBeforeDialog))};
        static RTP::ZDataProperty<uint32_t> Sound{
            .m_Node = {Position, nullptr, 2}, .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3DialogControl, m_rDialogSound)};
        static RTP::ZDataProperty<float> Delay{
            .m_Node = {Sound, nullptr, 2}, .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3DialogControl, m_fAdvanceDelay)};
        static RTP::ZDataProperty<int> NextLine{
            .m_Node = {Delay, nullptr, 2}, .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3DialogControl, m_iNextLine)};
        static RTP::ZDataProperty<ZRTString> BaseName{
            .m_Node = {NextLine, nullptr, 2}, .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZHM3DialogControl, m_DialogBaseName)};
        static RTP::ZDataProperty<ZRTString> SecondSuffix{
            .m_Node = {BaseName, nullptr, 2}, .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZHM3DialogControl, m_SecondRoleSuffix)};
        static RTP::ZDataProperty<ZRTString> FirstSuffix{
            .m_Node = {SecondSuffix, nullptr, 2}, .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZHM3DialogControl, m_FirstRoleSuffix)};
        static RTP::ZDataProperty<ZGEOM*> Speaker{
            .m_Node = {FirstSuffix, nullptr, 2}, .m_VirtualTable = &ActorTable,
            .m_Offset = reinterpret_cast<ZGEOM**>(CLASS_PROPERTY(ZHM3DialogControl, m_pCurrentSpeaker))};
        static RTP::ZDataProperty<ZGEOM*> SecondActor{
            .m_Node = {Speaker, nullptr, 2}, .m_VirtualTable = &ActorTable,
            .m_Offset = reinterpret_cast<ZGEOM**>(CLASS_PROPERTY(ZHM3DialogControl, m_pSecondActor))};
        static RTP::ZDataProperty<ZGEOM*> FirstActor{
            .m_Node = {SecondActor, nullptr, 2}, .m_VirtualTable = &ActorTable,
            .m_Offset = reinterpret_cast<ZGEOM**>(CLASS_PROPERTY(ZHM3DialogControl, m_pFirstActor))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZHM3DialogControl, ZGEOM, DialogControl, 48, 0, 0x0080FF10,
        DialogProperties::FirstActor, Glacier::ZEventBase, nullptr);
}
