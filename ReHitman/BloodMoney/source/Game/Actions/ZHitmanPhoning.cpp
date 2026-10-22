#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraDialog.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    // PC 0x60C9A0, 0x3C. The original action is intentionally M04-specific.
    ZHitmanPhoning::ZHitmanPhoning(uint32_t id)
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pPhone(nullptr), m_pRestoreLeft(nullptr), m_pRestoreRight(nullptr),
          m_Dialog{"/M04/Dialogue/HMReportsIn/M04_HMRI_01HM", "/M04/Dialogue/HMReportsIn/M04_HMRI_02Diana",
              "/M04/Dialogue/HMReportsIn/M04_HMRI_03Diana", "/M04/Dialogue/HMReportsIn/M04_HMRI_04Diana", "/M04/Dialogue/HMReportsIn/M04_HMRI_05HM"},
          m_iDialog(0) {}
    const char* ZHitmanPhoning::Name() const { return "ZHitmanPhoning"; }
    bool ZHitmanPhoning::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }
    // PC 0x60CA10.
    bool ZHitmanPhoning::Execute()
    {
        m_pHitman->SetCutSequence(true);
        m_pRestoreLeft = m_pHitman->GetLHandItem(); m_pRestoreRight = m_pHitman->GetRHandItem();
        if (m_pRestoreLeft) { m_pHitman->DetachItemFromLeftHand(m_pRestoreLeft); m_pRestoreLeft->SetState(Glacier::IS_HIDE, nullptr); }
        if (m_pRestoreRight) { m_pHitman->DetachItemFromRightHand(m_pRestoreRight); m_pRestoreRight->SetState(Glacier::IS_HIDE, nullptr); }
        m_pHitman->AttachItemToLeftHand(m_pPhone); m_pPhone->SetState(Glacier::IS_SHOW, nullptr);
        m_pHitman->DisableControls(false); m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        Glacier::ZMat3x3 boneMatrix; Glacier::ZVector3 target;
        m_pHitman->GetBoneMatPos(&boneMatrix, &target, 7); m_pHitman->GetRootPoint(target);
        Glacier::ZVector3 position(80.0f, 200.0f, 80.0f); m_pHitman->GetRootPoint(position);
        auto* canonical = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* dialog = m_pHitman->m_pCameraControl->m_pCameraDialog;
        // PC 0x5DEEF0 positional dialog setup, without introducing camera virtual slots.
        dialog->m_fBlend1 = dialog->m_fBlend2 = dialog->m_fBlend3 = dialog->m_fBlend4 = 0.0f;
        dialog->m_vPos = position;
        auto direction = target - position; Glacier::vnorm(direction); Glacier::createmat(dialog->m_mMat, direction, nullptr);
        canonical->m_pCameraControl->PushCameraMode(eCameraMode_Dialog);
        m_fEndTime = 0.0f;
        return true;
    }
    // PC 0x613F60.
    bool ZHitmanPhoning::Update()
    {
        if (m_pHitman->IsSpeechPlaying()) return true;
        if (StartDialog(m_iDialog)) { ++m_iDialog; return true; }
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->StopAllAnims(false);
        return false;
    }
    // PC 0x60CC10. The first five entries are locale-resource speech, then a two-second tail.
    bool ZHitmanPhoning::StartDialog(int32_t index)
    {
        if (index < 5)
        {
            if (Glacier::g_pSysInterface->m_pSoundDll)
            {
                Glacier::Resource resource;
                Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResource(m_Dialog[index], &resource);
                const auto soundId = resource.GetSoundResourceId();
                if (soundId)
                {
                    const auto reference = m_pHitman->PlaySpeechResource(soundId, 0);
                    static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->SetSubtitle(m_Dialog[index], 0.0f);
                    if (reference)
                        if (auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(reference))
                        { sound->AddNotifyTarget(m_pHitman->GetRef()); sound->m_lSoundFlags &= ~4u; }
                }
            }
        }
        else
        {
            if (m_fEndTime == 0.0f) m_fEndTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
            if (Glacier::g_pSysInterface->FrameTime.secs > static_cast<int32_t>((m_fEndTime + 2.0f) * 1024.0f))
            { static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->StopAllAnims(false); return false; }
        }
        return true;
    }
    // PC 0x60CB60.
    void ZHitmanPhoning::Terminate()
    {
        m_pHitman->EnableControls(); m_pHitman->DetachItemFromLeftHand(m_pPhone); m_pPhone->SetState(Glacier::IS_HIDE, nullptr);
        if (m_pRestoreLeft) { m_pHitman->AttachItemToLeftHand(m_pRestoreLeft); m_pRestoreLeft->SetState(Glacier::IS_SHOW, nullptr); }
        if (m_pRestoreRight) { m_pHitman->AttachItemToRightHand(m_pRestoreRight); m_pRestoreRight->SetState(Glacier::IS_SHOW, nullptr); }
        auto* canonical = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        canonical->StopSpeech(true); canonical->m_pCameraControl->PopCameraMode(eCameraMode_None);
        m_pHitman->SetCutSequence(false);
    }
}
