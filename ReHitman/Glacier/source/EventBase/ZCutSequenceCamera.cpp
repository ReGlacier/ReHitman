#include <Glacier/EventBase/ZCutSequenceCamera.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZFadeFullScreen.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/CHUNKFILE.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <cmath>
#include <cstring>

namespace Glacier
{
    namespace
    {
        Action::ZHandle g_DropCutSequence11("DropCutSequence11");
        Action::ZHandle g_DropCutSequence22("DropCutSequence22");

        RTP::ZDataProperty<bool> NoSkip{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZCutSequenceCamera, m_NoSkip)};

        void PullDirection(float* result, const float* from, const float* to, float blend)
        {
            // PC 0x437DF0: rotate in the from/to plane, interpolating length separately.
            ZVector3 start(from);
            float startLength = std::sqrt(vdot(start, start));
            if (startLength < 0.00001f)
            {
                start = ZVector3(1.0f, 0.0f, 0.0f);
                startLength = 1.0f;
            }
            const float endLength = std::sqrt(vdot(to, to));
            ZMat3x3 plane;
            vnorm(&plane.data[6], to);
            ZVector3 direction;
            vnorm(direction, start);
            vcross(&plane.data[3], direction, &plane.data[6]);
            if (std::sqrt(vdot(&plane.data[3], &plane.data[3])) < 0.001f)
            {
                ZVector3 axis(0.0f, 1.0f, 0.0f);
                if (plane.data[7] < 0.1f)
                    axis = ZVector3(1.0f, 0.0f, 0.0f);
                vcross(&plane.data[3], axis, &plane.data[6]);
            }
            vcross(plane.data, &plane.data[3], &plane.data[6]);
            vnorm(&plane.data[3]);
            vnorm(plane.data);
            ZVector3 local;
            vmtmul(local, direction, plane);
            float angle = GetAngle(local.x, local.z);
            if (angle < 0.0f)
                angle += 6.2831855f;
            if (angle > 3.1415927f)
                angle -= 6.2831855f;
            ZVector3 rotation(0.0f, angle * blend, 0.0f);
            vrot(local, rotation);
            vmmul(result, local, plane);
            const float length = (endLength - startLength) * blend + startLength;
            for (int i = 0; i < 3; ++i)
                result[i] *= length;
        }

        void CommandAnimations(ZCAMERA* camera, ZMSGID command)
        {
            ZGROUP* group = camera->m_baseGeom->ParentGroup();
            for (ZBaseGeom* base = group->m_baseGeom; base; group->RecurGetNext(&base))
            {
                if (!(base->m_pExtraGeom
                                    ? (base->m_pExtraGeom->GetObjectId() & ZCAMERA::m_Mask) == ZCAMERA::m_Id
                                    : base->IsDerivedFromStdObj(ZCAMERA::m_Id)))
                {
                    ZGEOM* geom = base->m_pExtraGeom;
                    if (geom->FindEvent("MatPosAnim"))
                        geom->SendCommand(command, nullptr, nullptr);
                }
            }
        }
    }

    STATIC_CLASS_VAR_IMPL(ZCutSequenceCamera, int32_t, m_NoCutSeqCamera, 0x9A18F0, 0);

    ZCutSequenceCamera::ZCutSequenceCamera()
        : m_OldCameras(4, 0), m_SkipState(0), m_OldPlayerListener(nullptr)
    {
    }

    const RTP::ZPropertyInfo& ZCutSequenceCamera::GetProperties() const { return Info; }

    void ZCutSequenceCamera::Init()
    {
        m_msgActivate = g_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        m_msgDeactivate = g_pEngineData->RegisterZMsg("Deactivate", 0, __FILE__, __LINE__);
        m_msgStartScene = g_pEngineData->RegisterZMsg("CutSequence_StartScene", 0, __FILE__, __LINE__);
        m_msgCutEnd = g_pEngineData->RegisterZMsg("CutEnd", 0, __FILE__, __LINE__);
        m_SceneCount = 0;
        m_Playing = false;
        auto* camera = static_cast<ZCAMERA*>(GetGeom());
        CHUNKFILE* chunk = camera->GetChunkData(0x43555453);
        if (chunk)
        {
            auto* data = static_cast<SCutSequenceCameraChunk*>(chunk->Data());
            if (data && data->m_Version == 2)
            {
                m_SceneCount = data->m_SceneCount;
                m_Scenes = reinterpret_cast<SCutSequenceCameraScene*>(data + 1);
                auto* keys = reinterpret_cast<SCutSequenceCameraKey*>(m_Scenes + m_SceneCount);
                for (uint32_t i = 0; i < m_SceneCount; ++i)
                {
                    m_Scenes[i].m_Keys = keys;
                    keys += m_Scenes[i].m_KeyCount;
                }
            }
        }
        if (!m_SceneCount)
        {
            DeactivateFrameUpdate();
            return;
        }
        camera->GetRootTM(m_BaseMatrix, m_BasePosition);
        camera->m_baseGeom->ParentGroup()->m_baseGeom->GetLocalMatPos(m_BaseMatrix, m_BasePosition);
        const ZMat3x3& first = m_Scenes[0].m_Keys[0].m_Matrix;
        vmtmul(&m_BaseMatrix.data[6], first);
        vmtmul(&m_BaseMatrix.data[3], first);
        vmtmul(m_BaseMatrix.data, first);
        int ref = 0;
        g_pEngineData->GetSceneCom()->GetVal("rFadeFullScreen", &ref);
        m_Fade = static_cast<ZFadeFullScreen*>(ZGEOM::RefToPtr(ref));
        if (!m_Fade)
        {
            m_Fade = static_cast<ZFadeFullScreen*>(ZROOT->CreateGeom("FadeFullScreen", ZFadeFullScreen::m_TypeId, true));
            ZASSERT(m_Fade);
            m_Fade->DoInit();
        }
    }

    void ZCutSequenceCamera::ApplyScene()
    {
        auto* camera = static_cast<ZCAMERA*>(GetGeom());
        const SCutSequenceCameraScene& scene = m_Scenes[m_SceneIndex];
        camera->CameraCon |= 0x4400000;
        camera->BackCol = scene.m_BackColor;
        if (scene.m_FogEnabled)
            camera->CameraCon &= ~0x80000;
        else
            camera->CameraCon |= 0x80000;
        if (scene.m_DisableGates)
            camera->CameraCon |= 0x10000;
        else
            camera->CameraCon &= ~0x10000;
        camera->m_fFogNear = scene.m_FogNear;
        camera->m_fFogFar = scene.m_FogFar;
        camera->Near = scene.m_Near;
        camera->Far = scene.m_Far;
        auto* filter = static_cast<ZPostFilterEvent*>(camera->FindEvent("PostFilter"));
        auto* collection = static_cast<ZCutSequencePostFilterCollectionEvent*>(
            camera->FindEvent("CutSequencePostFilterCollection"));
        if (filter && collection)
        {
            const uint32_t prim = collection->GetPostfilterIndex(m_SceneIndex);
            filter->SetiPrim(prim);
            filter->FrameUpdate();
        }
    }

    void ZCutSequenceCamera::StartFade(const SCutSequenceCameraScene& scene)
    {
        if (m_Fade)
        {
            static_cast<ZCAMERA*>(GetGeom())->AddAlwaysDrawGeom(m_Fade->m_baseGeom);
            m_Fade->m_StartFrame = static_cast<double>(g_pSysInterface->FrameTime.secs) * 0.0244140625;
            m_Fade->m_Scene = scene;
        }
    }

    void ZCutSequenceCamera::ActivateCamera()
    {
        if (m_NoCutSeqCamera)
            return;
        ZRender* render = g_pSysInterface->WindowFirst;
        REFTAB* cameras = render->GetCameraList();
        if (cameras)
        {
            RefRun run;
            cameras->RunInitNxtRef(&run);
            for (ZREF ref = cameras->RunNxtRef(&run); run; ref = cameras->RunNxtRef(&run))
            {
                auto* camera = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(ref));
                if (camera && (camera->CameraCon & 0x20)
                    && std::strcmp(camera->m_baseGeom->Name(), "OsdCamera") != 0)
                {
                    camera->DeactivateCam();
                    m_OldCameras.Add(ref);
                }
            }
        }
        auto* camera = static_cast<ZCAMERA*>(GetGeom());
        render->AddCamera(camera, 0, 0.0f);
        render->InitCamera(camera);
        camera->ActivateCam();
        m_PushedCameraMode = false;
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        if (game->m_Hitman3 && game->m_Hitman3->m_pCameraControl->m_eActiveMode != Hitman::eCameraMode_HideCloset)
        {
            game->m_Hitman3->m_pCameraControl->PushCameraMode(Hitman::eCameraMode_Console);
            m_PushedCameraMode = true;
        }
        ++render->m_lInCutSequence;
        CommandAnimations(camera, m_msgActivate);
        if (g_pSysInterface->m_pSoundDll)
        {
            auto* sound = static_cast<ZDllSound*>(g_pSysInterface->m_pSoundDll);
            m_OldPlayerListener = sound->GetPlayerListener();
            // PC SetPlayerListener accepts null; the project's reference signature cannot express it.
            sound->m_pPlayerListener = nullptr;
            sound->SetCameraListener(*camera);
        }
    }

    void ZCutSequenceCamera::DeactivateCamera()
    {
        if (m_NoCutSeqCamera)
            return;
        auto* camera = static_cast<ZCAMERA*>(GetGeom());
        camera->DeactivateCam();
        ZRender* render = g_pSysInterface->WindowFirst;
        render->RemoveCamera(camera, 0);
        render->GetCameraList();
        RefRun run;
        m_OldCameras.RunInitNxtRef(&run);
        for (ZREF ref = m_OldCameras.RunNxtRef(&run); run; ref = m_OldCameras.RunNxtRef(&run))
        {
            if (auto* previous = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(ref)))
                previous->ActivateCam();
        }
        --render->m_lInCutSequence;
        ZASSERT(render->m_lInCutSequence != 0xFFFFFFFF);
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        if (game->m_Hitman3 && m_PushedCameraMode)
            game->m_Hitman3->m_pCameraControl->PopCameraMode(Hitman::eCameraMode_None);
        CommandAnimations(camera, m_msgDeactivate);
        if (g_pSysInterface->m_pSoundDll)
        {
            auto* sound = static_cast<ZDllSound*>(g_pSysInterface->m_pSoundDll);
            sound->m_pPlayerListener = m_OldPlayerListener;
            ZGEOM* listener = ZGEOM::RefToPtr(render->GetCamera(0));
            if (listener)
                sound->SetCameraListener(*listener);
            else
                sound->SetDefaultCameraListener();
        }
    }

    void ZCutSequenceCamera::InterpolateMatrix(ZMat3x3& result, const ZMat3x3& from, const ZMat3x3& to, float blend)
    {
        if (blend < 0.00012207031f)
            result = from;
        else if (blend > 0.99987793f)
            result = to;
        else if (vdot(from.data, to.data) <= 0.0f || vdot(&from.data[3], &to.data[3]) <= 0.0f)
        {
            PullDirection(result.data, from.data, to.data, blend);
            if (vnorm(result.data) >= 0.00012207031f)
            {
                vpul(&result.data[3], &from.data[3], &to.data[3], blend);
                if (vnorm(&result.data[3]) >= 0.00012207031f)
                {
                    vcross(&result.data[6], &result.data[3], result.data);
                    if (vnorm(&result.data[6]) >= 0.00012207031f)
                    {
                        vcross(&result.data[3], result.data, &result.data[6]);
                        return;
                    }
                }
            }
            result = from;
        }
        else
        {
            vpul(result.data, from.data, to.data, blend);
            vpul(&result.data[3], &from.data[3], &to.data[3], blend);
            vcross(&result.data[6], &result.data[3], result.data);
            vnorm(&result.data[6]);
            vnorm(&result.data[3]);
            vcross(result.data, &result.data[6], &result.data[3]);
        }
    }

    void ZCutSequenceCamera::FrameUpdate()
    {
        if (!m_Playing)
            return;
        auto* camera = static_cast<ZCAMERA*>(GetGeom());
        if (!m_NoSkip)
        {
            const bool pressed = g_DropCutSequence11.Digital() || g_DropCutSequence22.Digital();
            if (m_SkipState == 1 && !pressed)
            {
                camera->SendCommand(m_msgDeactivate, nullptr, nullptr);
                m_SkipState = 0;
            }
            else if (!m_SkipState && pressed)
                m_SkipState = 1;
        }
        const float frame = static_cast<double>(g_pSysInterface->FrameTime.secs) * 0.0244140625 - m_StartFrame;
        const uint32_t integerFrame = static_cast<uint32_t>(static_cast<uint64_t>(frame));
        while (integerFrame >= m_Scenes[m_SceneIndex].m_Keys[m_NextKeyIndex].m_Frame)
        {
            if (++m_KeyIndex >= m_Scenes[m_SceneIndex].m_KeyCount - 1)
            {
                m_KeyIndex = 0;
                if (++m_SceneIndex >= m_SceneCount)
                {
                    camera->SendCommand(camera, m_msgDeactivate, nullptr);
                    if (ZSysInterface::GetOption("CutsceneEndStopsEngine", nullptr))
                        g_pSysInterface->CloseDown();
                    return;
                }
                StartFade(m_Scenes[m_SceneIndex]);
                ApplyScene();
            }
            m_NextKeyIndex = m_KeyIndex < m_Scenes[m_SceneIndex].m_KeyCount - 1
                ? m_KeyIndex + 1 : m_Scenes[m_SceneIndex].m_KeyCount - 1;
        }
        const SCutSequenceCameraKey& from = m_Scenes[m_SceneIndex].m_Keys[m_KeyIndex];
        const SCutSequenceCameraKey& to = m_Scenes[m_SceneIndex].m_Keys[m_NextKeyIndex];
        float blend = 1.0f;
        const uint32_t interval = to.m_Frame - from.m_Frame;
        if (interval > 0)
        {
            blend = (static_cast<double>(frame) - from.m_Frame) / interval;
            if (blend > 1.0f)
                blend = 1.0f;
        }
        ZVector3 position;
        vpul(position, from.m_Position, to.m_Position, blend);
        ZMat3x3 matrix;
        InterpolateMatrix(matrix, from.m_Matrix, to.m_Matrix, blend);
        ZMat3x3 base = m_BaseMatrix;
        mmmul(base, matrix);
        camera->SetMatPos(base, position);
        camera->SetFOV(((to.m_FOV - from.m_FOV) * blend + from.m_FOV) * 57.29578f);
    }

    int ZCutSequenceCamera::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgStartScene || command == m_msgActivate)
        {
            // The PC tests the registered ID, not which of the two commands matched.
            if (m_msgStartScene)
                m_Caller = static_cast<ZGEOM*>(data);
            m_SceneIndex = 0;
            m_KeyIndex = 0;
            m_NextKeyIndex = 1;
            m_StartFrame = static_cast<double>(g_pSysInterface->FrameTime.secs) * 0.0244140625
                - m_Scenes[0].m_Keys[0].m_Frame;
            StartFade(m_Scenes[0]);
            ApplyScene();
            ActivateCamera();
            m_Playing = true;
        }
        else if (command == m_msgDeactivate)
        {
            if (m_Fade)
                m_Fade->m_Scene.m_KeyCount = 0;
            DeactivateCamera();
            m_Playing = false;
            if (m_Caller)
                GetGeom()->SendCommand(m_Caller, m_msgCutEnd, nullptr);
        }
        return 0;
    }

    DEFINE_ROUT_CLASS_NAMED(ZCutSequenceCamera, ZCAMERA, CutSequenceCamera, 0x30, 0,
        0x80E744, NoSkip, ZEventBase, nullptr);
}
