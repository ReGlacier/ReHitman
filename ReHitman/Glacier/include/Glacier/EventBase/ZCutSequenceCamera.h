#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZFadeFullScreen;

    struct SCutSequenceCameraKey
    {
        uint32_t m_Frame;
        ZVector3 m_Position;
        ZMat3x3 m_Matrix;
        float m_FOV;
    };
    RE_VERIFY_SIZE(SCutSequenceCameraKey, 0x38);
    RE_VERIFY_OFFSET(SCutSequenceCameraKey, m_Matrix, 0x10);
    RE_VERIFY_OFFSET(SCutSequenceCameraKey, m_FOV, 0x34);

    struct SCutSequenceCameraScene
    {
        uint32_t m_KeyCount;
        uint32_t m_FadeIn;
        uint32_t m_FadeOut;
        uint32_t m_FadeInColor;
        uint32_t m_FadeOutColor;
        uint32_t m_BackColor;
        uint32_t m_Reserved;
        float m_Near;
        float m_Far;
        float m_FogNear;
        float m_FogFar;
        bool m_FogEnabled;
        bool m_DisableGates;
        RE_ADD_PADDING(2);
        SCutSequenceCameraKey* m_Keys;
    };
    RE_VERIFY_SIZE(SCutSequenceCameraScene, 0x34);
    RE_VERIFY_OFFSET(SCutSequenceCameraScene, m_BackColor, 0x14);
    RE_VERIFY_OFFSET(SCutSequenceCameraScene, m_Near, 0x1C);
    RE_VERIFY_OFFSET(SCutSequenceCameraScene, m_FogEnabled, 0x2C);
    RE_VERIFY_OFFSET(SCutSequenceCameraScene, m_Keys, 0x30);

    struct SCutSequenceCameraChunk
    {
        uint32_t m_Version;
        uint32_t m_SceneCount;
    };
    RE_VERIFY_SIZE(SCutSequenceCameraChunk, 0x8);

    class ZCutSequenceCamera : public CBaseEvent<ZCAMERA>
    {
    public:
        DECLARE_ROUT_CLASS(ZCutSequenceCamera, ZCAMERA, CutSequenceCamera, 0x30, 0);
        STATIC_CLASS_VAR(ZCutSequenceCamera, int32_t, m_NoCutSeqCamera);

        ZCutSequenceCamera();
        ~ZCutSequenceCamera() override = default;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        void ActivateCamera();
        void DeactivateCamera();
        void ApplyScene();
        void StartFade(const SCutSequenceCameraScene& scene);
        static void InterpolateMatrix(ZMat3x3& result, const ZMat3x3& from, const ZMat3x3& to, float blend);

        ZMSGID m_msgActivate;
        ZMSGID m_msgDeactivate;
        ZMSGID m_msgStartScene;
        ZMSGID m_msgCutEnd;
        uint32_t m_SceneCount;
        uint32_t m_SceneIndex;
        uint32_t m_KeyIndex;
        uint32_t m_NextKeyIndex;
        bool m_Playing;
        RE_ADD_PADDING(1);
        bool m_PushedCameraMode;
        RE_ADD_PADDING(1);
        SCutSequenceCameraScene* m_Scenes;
        float m_StartFrame;
        ZMat3x3 m_BaseMatrix;
        ZVector3 m_BasePosition;
        ZGEOM* m_Caller;
        REFTAB m_OldCameras;
        int32_t m_SkipState;
        ZGEOM* m_OldPlayerListener;
        ZFadeFullScreen* m_Fade;
        bool m_NoSkip;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZCutSequenceCamera, 0xB4);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_msgActivate, 0x30);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_SceneCount, 0x38);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_Playing, 0x48);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_Scenes, 0x4C);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_StartFrame, 0x50);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_BaseMatrix, 0x54);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_BasePosition, 0x78);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_Caller, 0x84);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_OldCameras, 0x88);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_SkipState, 0xA4);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_OldPlayerListener, 0xA8);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_Fade, 0xAC);
    RE_VERIFY_OFFSET(ZCutSequenceCamera, m_NoSkip, 0xB0);
}
