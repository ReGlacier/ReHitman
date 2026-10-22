#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZContainerMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/ZCheatMenu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3CameraClass.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    ZOSD::ZOSD(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom)
    {
        m_fHealthBarScaleX = m_fHealthBarScaleY = 0.0f;
        m_fPixelScaleX = m_fPixelScaleY = 0.0f;
        m_fDrawBufferWidth = m_fDrawBufferHeight = 0.0f;
        m_vProjectionOrigin = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
        m_fTopOffset = 0.0f;
        m_bInitProjection = true;
        m_bDrawOSD = true;
        m_bNonWeaponItemEquipped = false;
        m_bEventsInitialized = false;
        m_bHideCompass = false;
        m_bShowWeaponDisplay = true;
        m_bDrawingLocked = false;
        m_vSubtitlePosition = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
        m_iWeaponSprite = 18;
        m_fSubtitleFade = m_fSubtitleStartTime = m_fSubtitleDuration = 0.0f;
        m_bSubtitlesActive = false;
        m_bSubtitleFadingIn = true;
        m_bCrosshairVisible = false;
        m_aReservedVisibility[1] = 0;
        m_bDrawPickupMenu = false;
        m_bDrawCheatMenu = false;
        m_bDrawStatus = true;
        m_bDrawActionMenu = m_bDrawContainerMenu = false;
        m_bForceHideCrosshair = false;
        m_fCurrentHitpointsFactor = 1.0f;
        m_fDisplayedTension = m_fTargetTension = m_fLastTensionDecreaseTime = 0.0f;
        m_fCompassTextureOffset = 0.0f;
        m_fTargetDisguise = m_fDisplayedDisguise = 0.0f;
        m_fTargetVisibility = m_fDisplayedVisibility = 0.0f;
        m_bSubtitleAutoClear = true;
        m_bForcedBriefingIsOver = false;
        m_bRefreshActionPrompts = false;
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        game->m_OSD = this;
        game->SetAudioOSDInterface(&m_SoundDef);
        m_pSpriteResources = nullptr;
    }

    ZOSD::~ZOSD() = default; // PC 0x660140 releases no sprite resources (scene-owned).

    const Glacier::RTP::ZPropertyInfo& ZOSD::GetProperties() const { return Info; }
    uint32_t ZOSD::GetObjectId() const { return m_Id; }
    void ZOSD::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    Glacier::ZGEOMCLASSINFO* ZOSD::GetOldClassInfo() const { return m_OldClassInfo; }
    bool ZOSD::WantDrawBufferControl() const { return true; } // PC slot 53: shared 0x580400.

    void ZOSD::ClassInit()
    {
        Glacier::ZSTDOBJ::ClassInit();
        SetSecOverlay(-1.0f, 0.0f, 0.0f, 0.0f);
    }

    void ZOSD::ClassInit2()
    {
        Glacier::ZGEOM::ClassInit2();
        Glacier::g_pSysInterface->WindowFirst->SetEditCursor(0);
        m_iTutorialHighlightType = NONE;
        m_bTutorialBlinkOn = true;
        m_fTutorialBlinkTime = 0.0f;
        m_bClearTutorialHint = false;
        LoadInit();
        LoadInit2();
        LoadInit3();
        CreateSprites();
        if (m_pOSDCamera)
            m_pOSDCamera->AddAlwaysDrawGeom(m_baseGeom);
    }

    void ZOSD::LoadInit()
    {
        m_pSubtitles = static_cast<Glacier::ZLINEOBJ*>(Glacier::ZGEOM::RefToPtr(m_rSubtitles));
        ZASSERT(m_pSubtitles);
        m_pSubtitleOutline = static_cast<Glacier::ZLINEOBJ*>(Glacier::ZGEOM::RefToPtr(m_rSubtitleOutline));
        ZASSERT(m_pSubtitleOutline);
        auto* healthFrame = Glacier::ZGEOM::RefToPtr(m_rHealthFrame);
        ZASSERT(healthFrame && healthFrame->IsDerivedFrom<Glacier::ZWINPIC>());
        m_pHealthFrame = static_cast<Glacier::ZWINPIC*>(healthFrame);
        m_pHealthFrame->SetAlpha(254);
        m_pCompassFrame = static_cast<Glacier::ZWINPIC*>(Glacier::ZGEOM::RefToPtr(m_rCompassFrame));
        // The scene's second/third cardinal references are exchanged before the final rotation.
        constexpr int referenceOrder[8] = {0, 2, 1, 3, 4, 6, 5, 7};
        for (int index = 0; index < 4; ++index)
        {
            m_apCompassLabels[index] = static_cast<Glacier::ZLINEOBJ*>(
                Glacier::ZGEOM::RefToPtr(m_arCompassLabels[referenceOrder[index]]));
            m_apCompassOutlines[index] = static_cast<Glacier::ZLINEOBJ*>(
                Glacier::ZGEOM::RefToPtr(m_arCompassLabels[referenceOrder[index + 4]]));
        }
        EnableClassCall(0x10u);
    }

    void ZOSD::LoadInit2()
    {
        auto* render = Glacier::g_pSysInterface->WindowFirst;
        m_fScreenWidth = static_cast<float>(render->GetSizeX());
        m_fScreenHeight = static_cast<float>(render->GetSizeY());
        Glacier::ZMat3x3 transform;
        Glacier::mreset(transform.data);
        SetRootTM(transform, Glacier::ZVector3(0.0f, 0.0f, 0.0f));
        InitElementPositions();
        const int cameraCount = render->GetCameraList()->Count();
        for (int index = 0; index < cameraCount; ++index)
        {
            auto* camera = Glacier::ZGEOM::RefToPtr(render->GetCamera(index));
            if (camera->IsDerivedFrom<ZHM3CameraClass>())
                m_pCompassCamera = camera;
        }
        auto* view = render->FindView(666);
        int cameraRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("OsdCamera", &cameraRef);
        m_pOSDCamera = static_cast<Glacier::ZCAMERA*>(Glacier::ZGEOM::RefToPtr(cameraRef));
        if (m_pOSDCamera)
        {
            auto* cameraRoot = m_pOSDCamera->m_baseGeom->ParentGroup();
            cameraRoot->m_baseGeom->ParentGroup()->Hide(true);
            cameraRoot->m_lGroupCon |= 0x400u;
            m_pOSDCamera->SetCameraRoot(cameraRoot->GetRef());
            m_pOSDCamera->CameraCon |= 0x298000u;
            m_pOSDCamera->CameraType = 0;
            view->AddCamera(m_pOSDCamera);
        }
    }

    void ZOSD::LoadInit3()
    {
        const auto findEvent = [](Glacier::ZREF reference, const char* name)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(reference);
            ZASSERT(geom);
            return geom->FindEvent(name);
        };
        m_pInfoDisplay = static_cast<ZInfoDisplay*>(findEvent(m_rInfoDisplay, "InfoDisplay"));
        m_pWeaponDisplay = static_cast<ZWeaponDisplay*>(findEvent(m_rWeaponDisplay, "WeaponDisplay"));
        m_pPickupMenu = static_cast<ZActionMenuBase*>(findEvent(m_rPickupMenu, "PickupMenu"));
        m_pActionMenu = static_cast<ZActionMenu*>(findEvent(m_rActionMenu, "ActionMenu"));
        m_pCheatsMenu = static_cast<ZCheatMenu*>(findEvent(m_rCheatsMenu, "CheatMenu"));
        m_pContainerMenu = static_cast<ZContainerMenu*>(findEvent(m_rContainerMenu, "ContainerMenu"));
        m_pDropDisplay = static_cast<ZDropDisplay*>(findEvent(m_rDropDisplay, "DropDisplay"));
        m_bEventsInitialized = true;
    }

    void ZOSD::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        Glacier::ZGEOM::LoadSave(stream, saving);
        auto* weapon = Glacier::ZGEOM::RefToPtr(m_rWeaponDisplay);
        ZASSERT(weapon);
        stream.Exchange("pGeom", *weapon);
        auto* info = Glacier::ZGEOM::RefToPtr(m_rInfoDisplay);
        ZASSERT(info);
        stream.Exchange("pGeom", *info);
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.LoadSave(stream, saving);
        constexpr const char* tensionNames[6] = {
            "m_aActorTensionLevels0", "m_aActorTensionLevels1", "m_aActorTensionLevels2",
            "m_aActorTensionLevels3", "m_aActorTensionLevels4", "m_aActorTensionLevels5"};
        for (int index = 0; index < 6; ++index)
            stream.Exchange(tensionNames[index], m_aActorTensionLevels[index]);
        const auto exchangeDisabled = [&stream](const char* name, ZActionMenuFade* menu)
        {
            bool disabled = menu->m_bDisabled;
            stream.Exchange(name, disabled);
            // Native Enable/Disable names are inverted relative to m_bDisabled.
            if (disabled)
                menu->Enable();
            else
                menu->Disable();
        };
        exchangeDisabled("pickupMenuDisabled", m_pPickupMenu);
        exchangeDisabled("actionMenuDisabled", m_pActionMenu);
        exchangeDisabled("dropDisplayDisabled", m_pDropDisplay);
        stream.Exchange("m_bDrawActionMenu", m_bDrawActionMenu);
        stream.Exchange("m_bForcedBriefingIsOver", m_bForcedBriefingIsOver);
    }
}
