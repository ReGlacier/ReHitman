#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Debug/ZSimpleDebugMenu.h>
#include <cstdint>


namespace Glacier
{
    // fwds
    struct MYSTR;
    class ZCAMERA;

    /**
     * @brief Camera-location store/jump debug menu (PS2
     * engine/drawing/drawdebug/locationmenu.cpp).
     *
     * Registered as "Location" by Init (called from ZDrawDebugText::Init).
     * Stores up to 16 camera locations plus an optional player start location
     * in a per-level "<level>.cam" file under debugdata/ (PS2: host0:debugdata/).
     */
    class ZLocationMenu : public ZSimpleDebugMenu
    {
    public:
        // types
        struct SStoredLocation
        {
            // members
            float m_fTM[9];  // camera-to-root matrix
            float m_vPos[3]; // world position
        };

        // constants
        static constexpr uint32_t MAX_STORED_LOCATIONS = 16;

        // vtbl
        void Init() override;
        void BeginEdit() override;

        // methods
        ZLocationMenu();
        void Left(bool bRepeat);
        void Right(bool bRepeat);
        void LoadPositions();
        void GetLastPosition(float (&fTM)[9], float (&fPos)[3]);
        void SavePositions();
        void GetStoreFilename(MYSTR& strFilename) const;
        ZCAMERA* GetCamera();
        void GetPosition(float (&fTM)[9], float (&fPos)[3]);
        void SetPosition(const float* fTM, const float* fPos);
        uint32_t GetIndex();
        void StorePosition();
        void StoreStartPosition();
        void ResetStartPosition();
        bool GetStartLocation(float (&fTM)[9], float (&fPos)[3]);

        // members
        SStoredLocation m_Locations[MAX_STORED_LOCATIONS]; // +0x118
        SStoredLocation m_StartLocation;                   // +0x418
        uint32_t m_lIndex;                                 // +0x448
        uint32_t m_lViewIndex;                             // +0x44C
        uint32_t m_lCount;                                 // +0x450
        bool m_bStartLocation;                             // +0x454
    };
    RE_VERIFY_SIZE(ZLocationMenu, 0x458);

    // Menu-table callbacks (PS2 locationmenu.cpp free functions).
    void Flip(ZSimpleDebugMenu* pMenu);
    void Store(ZSimpleDebugMenu* pMenu);
    void StoreStart(ZSimpleDebugMenu* pMenu);
    void ResetStart(ZSimpleDebugMenu* pMenu);
    void LocationMenuEnter(ZSimpleDebugMenu* pMenu);
    void LocationMenuLeave(ZSimpleDebugMenu* pMenu);
    void LocationMenuMoveLeftCallback(ZSimpleDebugMenu* pMenu, bool bRepeat);
    void LocationMenuMoveRightCallback(ZSimpleDebugMenu* pMenu, bool bRepeat);
    void EnableLocationMenu(const void* pData, bool bActive);

    extern ZLocationMenu g_LocationMenu;
    extern ZLocationMenu* g_pLocationMenu;
}
