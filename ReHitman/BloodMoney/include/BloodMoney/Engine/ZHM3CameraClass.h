#pragma once

#include <Glacier/Runtime/Macro.h>
#include <BloodMoney/Engine/ZHM3CameraClassBase.h>

namespace Hitman
{
    class ZHM3Camera;

    /// The generic HM3 game camera (PC ZHM3CameraClass, hm3camera.cpp).
    ///
    /// Instances whose factory name differs from "HM3EventCamera" are the main game camera:
    /// the constructor flags them in CameraCon (0x4000000) and registers them as the engine
    /// main camera (PC g_pGameData+0x6978). Adds one own virtual slot:
    /// - 152 InitializeView : builds view 0 + the HUD view 666 and attaches the cameras.
    class ZHM3CameraClass : public ZHM3CameraClassBase
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZHM3CameraClass, 0x400424u);

        // vtbl
        ~ZHM3CameraClass() override;

        // RTP::cBase
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

        // ZGEOM
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CopyData(const Glacier::ZGEOM* Source) override;
        void ClassInit2() override; // PC slot 83 (0x5E1BB0): base data + InitializeView

        // vtbl (new slot 152)
        virtual void InitializeView(); // PC 0x5E1990

        // methods
        ZHM3CameraClass(const char* psName, Glacier::ZBaseGeom* pBaseGeom);

        // data (total size is 0x1AC, ZHM3CameraClassBase size is 0x1A8)
        ZHM3Camera* m_pCameraControl; //0x1A8 (its m_pSecondaryCamera @0xC0 joins view 0 in InitializeView)
    };

    RE_VERIFY_SIZE(ZHM3CameraClass, 0x1AC);
    RE_VERIFY_OFFSET(ZHM3CameraClass, m_pCameraControl, 0x1A8);
}
