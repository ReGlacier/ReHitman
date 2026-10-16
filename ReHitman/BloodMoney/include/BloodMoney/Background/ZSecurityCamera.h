#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZSecurityCamera : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        enum ECameraState : uint32_t
        {
            CS_OFFLINE = 0,
            CS_TURNING = 1,
            CS_WAIT = 2,
        };

        struct SBodyInfo
        {
            Glacier::ZGEOM* pBody;
            int16_t oldPos[3];
            bool bNude;

            void LoadSave(Glacier::ISerializerStream& stream);
        };

        DECLARE_ROUT_CLASS(ZSecurityCamera);

        ZSecurityCamera();
        ~ZSecurityCamera() override = default;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        virtual Glacier::ZREF GetFuseBox(); // PC vtable +0x90

        int GetRadioChannel() const;
        void GetFootPoint(Glacier::ZVector3& point) const;
        void SetFootPoint();
        void CheckSoundState();
        void SendSoundMessage();
        void OnObjectVisible(Glacier::ZMSGID command, uint32_t* data);
        void RegisterDeadBody(Glacier::ZREF body);
        uint32_t GetDeadBodyFlags(ZHM3Actor* body);
        void SetupPictureInPicture();

        Glacier::ZMSGID m_msgActivate;                  // 0x30
        Glacier::ZMSGID m_msgDeactivate;                // 0x32
        Glacier::ZMSGID m_msgProjectileHit;             // 0x34
        Glacier::ZMSGID m_msgObjectVisible;             // 0x36
        Glacier::ZMSGID m_msgObjectNotVisible;          // 0x38
        Glacier::ZMSGID m_msgObjectVisibleUpdate;       // 0x3A
        Glacier::ZMat3x3 m_mHead;                       // 0x3C
        Glacier::ZVector3 m_vHeadPosition;              // 0x60
        Glacier::ZVector3 m_vFootPoint;                 // 0x6C
        ECameraState m_eLastSoundState;                 // 0x78
        float m_fTurnRange;                            // 0x7C
        float m_fTurnTime;                             // 0x80
        float m_fWaitTime;                             // 0x84
        float m_fStartDelay;                           // 0x88
        float m_fRange;                                // 0x8C
        float m_fFOV;                                  // 0x90
        float m_fTiltAngle;                            // 0x94
        float m_fHeadingAngle;                         // 0x98
        int m_iRadioChannel;                           // 0x9C
        Glacier::ZREF m_rHeadObject;                    // 0xA0
        Glacier::ZREF m_rLightObject;                   // 0xA4
        Glacier::ZREF m_rFuseBox;                       // 0xA8
        Glacier::ZREF m_rSound;                         // 0xAC
        Glacier::ZREF m_rSoundPIP;                      // 0xB0
        ECameraState m_eSoundState;                     // 0xB4
        float m_fCamAngle;                             // 0xB8
        float m_fWaitStartTime;                        // 0xBC
        float m_fCamDir;                               // 0xC0
        Glacier::ZGEOM* m_pHeadGeom;                    // 0xC4
        Glacier::ZGEOM* m_pLightGeom;                   // 0xC8
        Glacier::ZREF m_rSecurityControl;               // 0xCC
        SBodyInfo m_BodyArray[10];                      // 0xD0; PC 0x5BBF70 ring limit
        // No accesses observed in PC to the remainder of the 0x168-byte history area.
        RE_ADD_PADDING(0xF0);                           // 0x148..0x237
        uint32_t m_iMaxBody;                            // 0x238
        uint32_t m_iStoreBody;                          // 0x23C
        int32_t m_iPictureInPictureId;                  // 0x240
        float m_ttLastPictureInPictureActivateTime;    // 0x244
    };

    RE_VERIFY_SIZE(ZSecurityCamera::SBodyInfo, 0xC);
    RE_VERIFY_OFFSET(ZSecurityCamera::SBodyInfo, oldPos, 0x4);
    RE_VERIFY_OFFSET(ZSecurityCamera::SBodyInfo, bNude, 0xA);
    RE_VERIFY_SIZE(ZSecurityCamera, 0x248);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_msgActivate, 0x30);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_mHead, 0x3C);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_vHeadPosition, 0x60);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_vFootPoint, 0x6C);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_eLastSoundState, 0x78);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fTurnRange, 0x7C);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fTurnTime, 0x80);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fWaitTime, 0x84);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fStartDelay, 0x88);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fRange, 0x8C);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fFOV, 0x90);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fTiltAngle, 0x94);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fHeadingAngle, 0x98);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_iRadioChannel, 0x9C);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_rHeadObject, 0xA0);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_rLightObject, 0xA4);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_rFuseBox, 0xA8);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_rSound, 0xAC);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_rSoundPIP, 0xB0);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_eSoundState, 0xB4);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fCamAngle, 0xB8);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fWaitStartTime, 0xBC);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_fCamDir, 0xC0);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_pHeadGeom, 0xC4);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_pLightGeom, 0xC8);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_rSecurityControl, 0xCC);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_BodyArray, 0xD0);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_iMaxBody, 0x238);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_iStoreBody, 0x23C);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_iPictureInPictureId, 0x240);
    RE_VERIFY_OFFSET(ZSecurityCamera, m_ttLastPictureInPictureActivateTime, 0x244);
}
