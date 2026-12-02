#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackRifle.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraPositional.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        const auto ActionCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(
            &Glacier::ZIKLNKOBJ::CallBackLnkActionBone);

        // PC 0x428BB0.
        void Orthonormalize(Glacier::ZMat3x3& matrix)
        {
            Glacier::vcross(matrix.XAxis(), matrix.ZAxis(), matrix.YAxis());
            Glacier::vnorm(matrix.XAxis());
            Glacier::vcross(matrix.ZAxis(), matrix.YAxis(), matrix.XAxis());
            Glacier::vnorm(matrix.ZAxis());
            Glacier::vcross(matrix.YAxis(), matrix.XAxis(), matrix.ZAxis());
            Glacier::vnorm(matrix.YAxis());
        }
    }

    // PC 0x60DBC0.
    ZHitmanActionPackUnpackRifle::ZHitmanActionPackUnpackRifle(uint32_t actionId)
        : ZHitmanAction(actionId), m_pPackHitman(m_pHitman), m_pSuitcase(nullptr),
          m_pRifle(nullptr), m_bPack(false), m_pActionAnim(nullptr), m_lReserved(0),
          m_bRunning(false), m_iStep(0), m_pScene(nullptr), m_pCamera1(nullptr),
          m_pCamera2(nullptr), m_pTarget1(nullptr), m_pTarget2(nullptr)
    {
    }

    const char* ZHitmanActionPackUnpackRifle::Name() const
    {
        return "ZHitmanActionPackUnpackRifle";
    }

    // PC 0x60DF40; this action keeps its animation at +0x24, not the base +0x08.
    bool ZHitmanActionPackUnpackRifle::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        return animation == m_pActionAnim;
    }

    // PC 0x614650.
    bool ZHitmanActionPackUnpackRifle::Execute()
    {
        m_pPackHitman->DisableControls(false);
        const float last = static_cast<float>(m_pAnimation->m_Frames - 1) * (m_bRunning ? 0.85000002f : 1.0f);
        ZASSERT(m_pHitman);
        const float firstCallback = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            m_pAnimation->m_MetaDataOffset, 16, nullptr));
        ZASSERT(m_pHitman);
        const float secondCallback = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            m_pAnimation->m_MetaDataOffset, 17, nullptr));
        m_pActionAnim = m_pPackHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f, last, 1.0f);
        m_pActionAnim->AddCallBack(firstCallback, ActionCallback, 0, 0, 0);
        m_pActionAnim->AddCallBack(secondCallback, ActionCallback, 0, 0, 0);
        if (m_bPack)
            PositionSuitcase();
        auto* ground = m_pSuitcase->m_pGround;
        ground->ActivateAnim(ground->GetAnimHeaderFromHandleName(
            m_bPack ? "/Movement/Pack_Flightcaase" : "/Movement/Unpack_Flightcase"), 1);
        if (m_bPack)
        {
            if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
            {
                osd->ActionPutItem(m_pRifle);
                osd->SetCrosshairVisible(false);
            }
        }
        else if (!m_pPackHitman->GetLHandItem() && m_bPack)
            m_pPackHitman->AttachLHandItem(m_pSuitcase->GetRef());

        FindCameras();
        auto* camera = m_pPackHitman->m_pCameraControl;
        camera->m_pCameraPositional->m_pGeom = m_bPack ? m_pCamera2 : m_pCamera1;
        camera->PushCameraMode(eCameraMode_Positional);
        camera->m_pCameraPositional->m_pLookAtGeom = m_bPack ? m_pTarget2 : m_pTarget1;
        ActivateScene();
        return true;
    }

    // PC 0x60DC30. Unlike the sniper suitcase, the second callback does not advance the counter.
    bool ZHitmanActionPackUnpackRifle::CallBack()
    {
        if (m_bPack)
        {
            if (!m_iStep)
            {
                m_pPackHitman->DetachItemFromRightHand(m_pRifle);
                m_pSuitcase->InsertItem(m_pRifle->GetRef(), false);
                m_pRifle->SetState(Glacier::IS_HIDE, nullptr);
                ++m_iStep;
            }
            else
                m_pPackHitman->AttachItemToLeftHand(m_pSuitcase);
        }
        else if (m_iStep)
        {
            m_pSuitcase->RemoveItem(m_pRifle->GetRef());
            m_pRifle->SetState(Glacier::eIS_NORMAL, nullptr);
            m_pPackHitman->AttachItemToRightHand(m_pRifle);
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->ActionGetItem(m_pRifle);
        }
        else
        {
            m_pPackHitman->DetachItemFromLeftHand(m_pSuitcase);
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            m_pSuitcase->GetRootTM(matrix, position);
            matrix.XAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
            Glacier::vcross(matrix.ZAxis(), matrix.YAxis(), matrix.XAxis());
            Orthonormalize(matrix);
            m_pSuitcase->SetRootTM(matrix, position);
            ++m_iStep;
            auto* camera = m_pPackHitman->m_pCameraControl->m_pCameraPositional;
            camera->m_pGeom = m_pCamera2;
            camera->m_pLookAtGeom = m_pTarget2;
        }
        return true;
    }

    // PC 0x60DDC0.
    bool ZHitmanActionPackUnpackRifle::Update()
    {
        if (m_pSuitcase)
            m_pSuitcase->m_pGround->BaseGeom()->SetControl(4096, 0);
        return true;
    }

    // PC 0x60DDE0.
    void ZHitmanActionPackUnpackRifle::Terminate()
    {
        m_pPackHitman->EnableControls();
        if (m_pScene)
            m_pScene->MakeInactive();
        m_pPackHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        if (m_bRunning)
            m_pPackHitman->m_CurrentStatusExtended |= 0x800u;
        if (!m_bPack)
        {
            if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
                level->OnHitmanUnpackSniper();
        }
    }

    // PC 0x60DE50.
    void ZHitmanActionPackUnpackRifle::PositionSuitcase()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        Glacier::ZVector3 position(0.0f, 0.0f, -75.0f);
        Glacier::ZVector3 hitmanPosition(0.0f);
        m_pPackHitman->GetRootPoint(position);
        m_pPackHitman->GetRootPoint(hitmanPosition);
        Glacier::vsub(matrix.YAxis(), hitmanPosition, position);
        Glacier::vnorm(matrix.YAxis());
        matrix.XAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
        Glacier::vcross(matrix.ZAxis(), matrix.YAxis(), matrix.XAxis());
        Orthonormalize(matrix);
        position = Glacier::ZVector3(0.0f, 10.0f, -75.0f);
        m_pPackHitman->GetRootPoint(position);
        m_pSuitcase->SetRootTM(matrix, position);
    }

    // PC 0x60DF60.
    void ZHitmanActionPackUnpackRifle::FindCameras()
    {
        ZASSERT(m_pScene);
        m_pCamera1 = m_pScene->FindGeom("Cam01_Start", nullptr);
        m_pCamera2 = m_pScene->FindGeom("Cam02_Start", nullptr);
        m_pTarget1 = m_pScene->FindGeom("Cam01_Target_Start", nullptr);
        m_pTarget2 = m_pScene->FindGeom("Cam02_Target_Start", nullptr);
    }

    // PC 0x60DFD0.
    void ZHitmanActionPackUnpackRifle::ActivateScene()
    {
        if (!m_pScene)
            return;
        Glacier::ZVector3 position(0.0f);
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        auto* marker = m_pScene->FindGeom("Pos_Hitman_Retrieve", nullptr);
        if (!marker)
            marker = m_pScene->FindGeom("Pos_Hitman_Retrieve", nullptr);
        if (marker)
            marker->GetMatPos(matrix, position);
        m_pScene->MakeActive();
        m_pPackHitman->BaseGeom()->GetOwnerRoom();
        position.x = -position.x;
        position.y = -position.y;
        position.z = -position.z;
        Glacier::ZMat3x3 inverse;
        Glacier::tmat(inverse, matrix);
        m_pPackHitman->GetRootMatPos(inverse, position);
        m_pScene->SetRootTM(inverse, position);
        const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "Activate", 0, __FILE__, __LINE__);
        m_pScene->SendCommandRecursive(message, nullptr, nullptr);
    }
}
