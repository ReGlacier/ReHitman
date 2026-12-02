#include <Glacier/Render/Debug/ZLocationMenu.h>
#include <Glacier/Render/Debug/ZDrawDebugText.h>
#include <Glacier/Render/Debug/Globals.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

#include <direct.h>
#include <cstdio>
#include <cstring>


namespace Glacier
{
    namespace
    {
        // Item label buffers, PS2 .data strings (0x9DE970..).
        char s_FlipText[] = " < Flip through locations > ";
        char s_StoreText[] = "   Store current location   ";
        char s_StoreStartText[] = "   Store current location as start ";
        char s_ResetStartText[] = "    Reset start location   ";

        ZSimpleMenuItem s_LocationItems[] = {
            { s_FlipText,       &Glacier::Flip       },
            { s_StoreText,      &Glacier::Store      },
            { s_StoreStartText, &Glacier::StoreStart },
            { s_ResetStartText, &Glacier::ResetStart },
            { nullptr,          nullptr              },
        };

        ZSimpleMenu s_LocationMenu = {
            &Glacier::LocationMenuEnter,
            &Glacier::LocationMenuLeave,
            &Glacier::LocationMenuMoveLeftCallback,
            &Glacier::LocationMenuMoveRightCallback,
            s_LocationItems,
        };
    }

    ZLocationMenu g_LocationMenu;
    ZLocationMenu* g_pLocationMenu = &g_LocationMenu;

    ZLocationMenu::ZLocationMenu()
    {
        m_lIndex = 0;
        m_lViewIndex = 0;
        m_bStartLocation = false;
        // PS2 leaves m_lCount and the position blocks untouched here; the
        // global object is zero-initialized and LoadPositions() fills them.
    }

    void ZLocationMenu::Init()
    {
        std::memset(m_Locations, 0, sizeof(m_Locations));
        std::memset(&m_StartLocation, 0, sizeof(m_StartLocation));

        if (g_pDrawDebugText)
            g_pDrawDebugText->AddMenu("Location", EnableLocationMenu, this);
    }

    // PS2 0x459948. Inlines the base BeginEdit minus FreezeScene: the scene
    // keeps running while you jump between locations.
    void ZLocationMenu::BeginEdit()
    {
        m_pCurrentMenu = &s_LocationMenu;
        LoadPositions();
        g_pDrawDebugText->Lock();
        m_bEditEnabled = true;
        m_lSelectedMenuItem = 0;
        CountMenuItems();
    }

    void ZLocationMenu::Left(bool bRepeat)
    {
        if (bRepeat || m_lCount == 0)
            return;

        --m_lViewIndex;
        m_lViewIndex += m_lCount;
        ZASSERT(m_lCount);
        m_lViewIndex %= m_lCount;

        printf("Jumping to location %d\n", m_lViewIndex);

        const float* pLocation = &m_Locations[m_lViewIndex].m_fTM[0];
        SetPosition(pLocation, pLocation + 9);
        SavePositions();
    }

    void ZLocationMenu::Right(bool bRepeat)
    {
        if (bRepeat || m_lCount == 0)
            return;

        ++m_lViewIndex;
        ZASSERT(m_lCount);
        m_lViewIndex %= m_lCount;

        printf("Jumping to location %d\n", m_lViewIndex);

        const float* pLocation = &m_Locations[m_lViewIndex].m_fTM[0];
        SetPosition(pLocation, pLocation + 9);
        SavePositions();
    }

    // PS2 0x459C48 (sceOpen/sceRead). File layout:
    // [m_lCount u32][m_lIndex u32][m_lViewIndex u32][m_Locations 768]
    // [m_bStartLocation u8][m_StartLocation 48 if set]
    void ZLocationMenu::LoadPositions()
    {
        MYSTR strFilename;
        GetStoreFilename(strFilename);

        FILE* pFile = fopen(strFilename, "rb");
        if (!pFile)
        {
            printf("Can't load camera position\n");
            return;
        }

        size_t lRead = fread(&m_lCount, 1, sizeof(m_lCount), pFile);
        if (lRead != sizeof(m_lCount))
            printf("Couldn't read num stored: %d\n", static_cast<int>(lRead));

        lRead = fread(&m_lIndex, 1, sizeof(m_lIndex), pFile);
        if (lRead != sizeof(m_lIndex))
            printf("Couldn't read index: %d\n", static_cast<int>(lRead));

        lRead = fread(&m_lViewIndex, 1, sizeof(m_lViewIndex), pFile);
        if (lRead != sizeof(m_lViewIndex))
            printf("Couldn't read view index: %d\n", static_cast<int>(lRead));

        lRead = fread(m_Locations, 1, sizeof(m_Locations), pFile);
        if (lRead != sizeof(m_Locations))
            printf("Couldn't read location data: %d\n", static_cast<int>(lRead));

        lRead = fread(&m_bStartLocation, 1, 1, pFile);
        if (lRead != 1)
            printf("Couldn't read start stored\n");

        if (m_bStartLocation)
        {
            lRead = fread(&m_StartLocation, 1, sizeof(m_StartLocation), pFile);
            if (lRead != sizeof(m_StartLocation))
                printf("Couldn't read startlocation\n");
        }

        fclose(pFile);
        printf("Location data loaded\n");
    }

    // PS2 0x45A16C (sceMkdir/sceOpen/sceWrite), same layout as LoadPositions.
    void ZLocationMenu::SavePositions()
    {
        MYSTR strFilename;
        GetStoreFilename(strFilename);

        _mkdir("debugdata");

        FILE* pFile = fopen(strFilename, "wb");
        if (!pFile)
        {
            printf("Can't store camera position\n");
            return;
        }

        size_t lWritten = fwrite(&m_lCount, 1, sizeof(m_lCount), pFile);
        if (lWritten != sizeof(m_lCount))
            printf("Couldn't write num stored: %d\n", static_cast<int>(lWritten));

        lWritten = fwrite(&m_lIndex, 1, sizeof(m_lIndex), pFile);
        if (lWritten != sizeof(m_lIndex))
            printf("Couldn't write index: %d\n", static_cast<int>(lWritten));

        lWritten = fwrite(&m_lViewIndex, 1, sizeof(m_lViewIndex), pFile);
        if (lWritten != sizeof(m_lViewIndex))
            printf("Couldn't write view index: %d\n", static_cast<int>(lWritten));

        lWritten = fwrite(m_Locations, 1, sizeof(m_Locations), pFile);
        if (lWritten != sizeof(m_Locations))
            printf("Couldn't write location data: %d\n", static_cast<int>(lWritten));

        lWritten = fwrite(&m_bStartLocation, 1, 1, pFile);
        if (lWritten != 1)
            printf("Couldn't write start stored\n");

        if (m_bStartLocation)
        {
            lWritten = fwrite(&m_StartLocation, 1, sizeof(m_StartLocation), pFile);
            if (lWritten != sizeof(m_StartLocation))
                printf("Couldn't write startlocation\n");
        }

        fclose(pFile);
    }

    // PS2 0x45A5BC: "host0:debugdata/" + ZSysInterface::m_sDefaultScene + ".cam",
    // with ':' and '\' in the appended part replaced by '_'. The PC port drops
    // the "host0:" device prefix and keeps the debugdata/ folder.
    void ZLocationMenu::GetStoreFilename(MYSTR& strFilename) const
    {
        MYSTR strName(g_pSysInterface->m_sDefaultScene);

        MYSTR strResult("debugdata/");
        strResult += strName;
        strResult += MYSTR(".cam");

        constexpr int lPrefixLength = 10; // strlen("debugdata/")
        for (int i = lPrefixLength; i < strResult.Length(); ++i)
        {
            if (strResult.String[i] == ':' || strResult.String[i] == '\\')
                strResult.String[i] = '_';
        }

        strFilename = strResult;
    }

    // PS2 0x45A7E8: IDraw::Instance() view 0 -> ZOldViewBase::GetMainCamera.
    // The PC port takes the first view and its first (main) camera.
    ZCAMERA* ZLocationMenu::GetCamera()
    {
        IView* pView = IDraw::Instance()->GetViewByIndex(0);
        if (!pView)
        {
            printf("Can't get view\n");
            return nullptr;
        }

        ZCAMERA* pCamera = pView->GetCamera(0);
        if (!pCamera)
            printf("Can't get main camera\n");

        return pCamera;
    }

    void ZLocationMenu::GetPosition(float (&fTM)[9], float (&fPos)[3])
    {
        ZCAMERA* pCamera = GetCamera();
        if (!pCamera)
            return;

        ZMat3x3 sMat;
        ZVector3 vPos;
        mreset(sMat.data);
        vreset(vPos);
        pCamera->GetRootMatPos(sMat, vPos);

        mcpy(fTM, sMat.data);
        vcpy(fPos, &vPos.x);
    }

    void ZLocationMenu::SetPosition(const float* fTM, const float* fPos)
    {
        ZCAMERA* pCamera = GetCamera();
        if (!pCamera)
            return;

        printf("Setting camera position to %.2f, %.2f, %.2f\n", fPos[0], fPos[1], fPos[2]);
        pCamera->SetRootTM(ZMat3x3(fTM), ZVector3(fPos[0], fPos[1], fPos[2]));
    }

    uint32_t ZLocationMenu::GetIndex()
    {
        const uint32_t lIndex = m_lIndex;
        ++m_lIndex;
        m_lIndex &= 0xFu;
        return lIndex;
    }

    void ZLocationMenu::StorePosition()
    {
        const uint32_t lIndex = GetIndex();

        GetPosition(m_Locations[lIndex].m_fTM, m_Locations[lIndex].m_vPos);

        if (lIndex >= m_lCount)
            m_lCount = lIndex + 1;

        SavePositions();
    }

    void ZLocationMenu::StoreStartPosition()
    {
        m_bStartLocation = true;

        mreset(m_StartLocation.m_fTM);
        vreset(m_StartLocation.m_vPos);

        ZPlayer* pPlayer = g_pGameData ? g_pGameData->GetPlayer(0) : nullptr;
        if (pPlayer)
        {
            ZMat3x3 mPlayer;
            ZVector3 vPlayer;
            pPlayer->GetRootMatPos(mPlayer, vPlayer);
            mcpy(m_StartLocation.m_fTM, mPlayer.data);
            vcpy(m_StartLocation.m_vPos, vPlayer.Get());
        }

        printf("Storing player startlocation\n");
        SavePositions();
    }

    void ZLocationMenu::ResetStartPosition()
    {
        m_bStartLocation = false;

        printf("Resetting player startlocation\n");
        SavePositions();
    }

    bool ZLocationMenu::GetStartLocation(float (&fTM)[9], float (&fPos)[3])
    {
        LoadPositions();

        if (!m_bStartLocation)
            return false;

        mcpy(fTM, m_StartLocation.m_fTM);
        vcpy(fPos, m_StartLocation.m_vPos);
        return true;
    }

    void ZLocationMenu::GetLastPosition(float (&fTM)[9], float (&fPos)[3])
    {
        LoadPositions();

        if (m_lCount == 0)
            return;

        mcpy(fTM, m_Locations[m_lViewIndex].m_fTM);
        vcpy(fPos, m_Locations[m_lViewIndex].m_vPos);
    }

    // PS2 0x45964C: the select callback of the "Flip" item is a no-op in this
    // build -- Left()/Right() do the actual flipping.
    void Flip(ZSimpleDebugMenu* /*pMenu*/)
    {
    }

    void Store(ZSimpleDebugMenu* /*pMenu*/)
    {
        g_LocationMenu.StorePosition();
    }

    void StoreStart(ZSimpleDebugMenu* /*pMenu*/)
    {
        g_LocationMenu.StoreStartPosition();
    }

    void ResetStart(ZSimpleDebugMenu* /*pMenu*/)
    {
        g_LocationMenu.ResetStartPosition();
    }

    void LocationMenuEnter(ZSimpleDebugMenu* /*pMenu*/)
    {
        g_LocationMenu.LoadPositions();
    }

    void LocationMenuLeave(ZSimpleDebugMenu* /*pMenu*/)
    {
        g_LocationMenu.SavePositions();
    }

    void LocationMenuMoveLeftCallback(ZSimpleDebugMenu* /*pMenu*/, bool bRepeat)
    {
        g_LocationMenu.Left(bRepeat);
    }

    void LocationMenuMoveRightCallback(ZSimpleDebugMenu* /*pMenu*/, bool bRepeat)
    {
        g_LocationMenu.Right(bRepeat);
    }

    void EnableLocationMenu(const void* /*pData*/, bool bActive)
    {
        if (bActive)
            g_LocationMenu.BeginEdit();
        else
            g_LocationMenu.Update();
    }
}
