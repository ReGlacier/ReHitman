#pragma once

#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class IView;
}

namespace Hitman
{
    class ZHitman3;
    /// Base class of the two HM3 game cameras (PC ZHM3CameraClassBase, hm3camera.cpp).
    ///
    /// Adds the render-view link and the game-data link on top of Glacier::ZCAMERA:
    /// - 0x18C m_lGameDataLink  : copy of the engine game-data camera link (PC g_pGameData+0xA40),
    ///                            also the RTP int property of this class;
    /// - 0x190 m_vViewPort[4]   : float view rect written by SetViewPort (0x19C is the RTP float property);
    /// - 0x1A0 m_fFovBackup     : FOV snapshot taken in ClassInit2 (PC copies ZCAMERA+0x40 = FOV);
    /// - 0x1A4 m_pView          : IView created by ZHM3CameraClass::InitializeView (view id 0).
    class ZHM3CameraClassBase : public Glacier::ZCAMERA
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZHM3CameraClassBase, 0x400460u);

        // vtbl
        ~ZHM3CameraClassBase() override;

        // RTP::cBase
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

        // ZGEOM
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CopyData(const Glacier::ZGEOM* Source) override;
        void ClassInit2() override; // PC slot 83 (0x5E1B10)

        // methods
        ZHM3CameraClassBase(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        void SetViewPort(float fX, float fY, float fWidth, float fHeight); // PC 0x5E1720 (non-virtual)

        // data (total size is 0x1A8, ZCAMERA size is 0x18C)
        union
        {
            int32_t m_lGameDataLink;   //0x18C
            ZHitman3* m_pHitmanGameData;
        };
        union
        {
            uint32_t m_vViewPort[4];      //0x190 {x, y, w, h}
            struct
            {
                float m_fViewPortXProperty;
                float m_fViewPortYProperty;
                float m_fViewPortWidthProperty;
                float m_fViewPortHeightProperty;
            };
        };
        float m_fFovBackup;        //0x1A0
        Glacier::IView* m_pView;   //0x1A4
    };

    RE_VERIFY_SIZE(ZHM3CameraClassBase, 0x1A8);
    RE_VERIFY_OFFSET(ZHM3CameraClassBase, m_lGameDataLink, 0x18C);
    RE_VERIFY_OFFSET(ZHM3CameraClassBase, m_vViewPort, 0x190);
    RE_VERIFY_OFFSET(ZHM3CameraClassBase, m_fFovBackup, 0x1A0);
    RE_VERIFY_OFFSET(ZHM3CameraClassBase, m_pView, 0x1A4);
}
