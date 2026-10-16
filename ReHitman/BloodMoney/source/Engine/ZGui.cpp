#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZContainerMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>

#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <cstring>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Render/ZRenderBaseDll.h>

#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>

#ifdef PlaySound
#undef PlaySound
#endif

namespace Hitman
{
    namespace
    {
        ZHM3GameData& GameData()
        {
            return *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        }

        double ActualTime()
        {
            return static_cast<double>(Glacier::g_pSysInterface->m_fActualTime.secs) * 0.0009765625;
        }

        float FrameTime()
        {
            return static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625);
        }

        bool ActualTimePassed(float deadline)
        {
            // PC 0x4421E0: truncate the float deadline to ticks before comparing.
            return static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(deadline) * 1024.0)) <
                Glacier::g_pSysInterface->m_fActualTime.secs;
        }

        bool FrameTimePassed(float deadline)
        {
            return Glacier::g_pSysInterface->FrameTime.secs >
                static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(deadline) * 1024.0));
        }

        void PauseMenuSound(bool paused)
        {
            if (Glacier::g_pSysInterface->m_pSoundDll)
            {
                static_cast<Glacier::ZSoundDllBase*>(Glacier::g_pSysInterface->m_pSoundDll)->Pause(paused, true);
            }
        }

        ZActionMenu& ActionMenu(ZOSD* osd)
        {
            return *static_cast<ZActionMenu*>(osd->m_pActionMenu);
        }
    }

    ZGui::ZGui(const char* name, Glacier::ZBaseGeom* baseGeom)
        : ZGuiInputControl(), ZSTDOBJ(name, baseGeom)
    {
        m_msgGetInventoryListPtr = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_GETINVENTORYLISTPTR", 0, __FILE__, __LINE__);
        m_bInputBlocked = false;
        m_bBlockedLinkAction = false;
        m_bDisabled = false;
        m_bCameraModeTransition = false;
        m_bMapDisabled = false;
        m_bPostMenuInputSuppressed = false;
        m_fPostMenuInputTime = 0.0f;
        m_fEnableTime = 0.0f;
        m_fContainerOpenTime = 0.0f;
        m_fContainerCloseTime = 0.0f;
        m_fDisabledInputTime = 0.0f;
        m_fPostFilterBlend = 0.0f;
        m_fPostFilterFadeDirection = 0.0f;
        // The PC constructor only clears the other six bits; map/briefing are scene state.
        m_MenuOpenFlags &= 0x28u;
        GameData().m_Gui = this;
    }

    ZGui::~ZGui() = default;

    const Glacier::RTP::ZPropertyInfo& ZGui::GetProperties() const { return Info; }
    uint32_t ZGui::GetObjectId() const { return m_Id; }
    void ZGui::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZGui::GetOldClassInfo() const { return m_OldClassInfo; }

    void ZGui::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        Glacier::ZGEOM::LoadSave(stream, saving);
        stream.Exchange("m_bDisabled", m_bDisabled);
    }

    void ZGui::ClassInit()
    {
        EnableClassCall(0x110);
        m_pInventoryMenu = static_cast<ZHM3InventoryMenu*>(
            Glacier::g_pGameData->m_pMenuElements->GetGUIElement("InventoryMenu"));
    }

    void ZGui::ClassInit2()
    {
        SetupPostFilterEvents();
    }

    void ZGui::Disable(bool bKeepSecondaryActionMenu)
    {
        // PC 0x671560.
        m_bDisabled = true;

        ZOSD* pOSD = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD;
        pOSD->m_pPickupMenu->Enable();
        if (!bKeepSecondaryActionMenu)
        {
            pOSD->m_pActionMenu->Enable();
        }
        pOSD->m_pDropDisplay->Enable();
    }

    void ZGui::Enable()
    {
        // PC 0x671580.
        m_bDisabled = false;
        Glacier::SysInput::instance->SetActiveController(0);
        m_fEnableTime = static_cast<float>(
            static_cast<double>(Glacier::g_pSysInterface->m_fActualTime.secs) * 0.0009765625);

        ZOSD* pOSD = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD;
        pOSD->m_pPickupMenu->Disable();
        pOSD->m_pActionMenu->Disable();
        pOSD->m_pDropDisplay->Disable();
    }

    bool ZGui::CanProcessGameplayInput() const
    {
        // Briefing (bit 5) alone does not block gameplay input in this predicate.
        if ((m_MenuOpenFlags & 0xDFu) != 0 || (m_TutorialMenuFlags & 1u) != 0)
        {
            return false;
        }
        return Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->m_iNumOfWindows == 0;
    }

    bool ZGui::IsMovementGuiAllowed()
    {
        ZHitman3* pHitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        switch (pHitman->GetActiveMovementType())
        {
        case Glacier::HM3MC_CLIMBONTO:
        case Glacier::HM3MC_PASSOBSTACLE:
        case Glacier::HM3MC_CLIMBWINDOW:
        case Glacier::HM3MC_PULLUPONTOWALL:
        case Glacier::HM3MC_DEAD:
        case Glacier::HM3MC_JUMPBALCONY:
            return false;
        default:
            return true;
        }
    }

    bool ZGui::HasSelectableInventoryItem()
    {
        Glacier::REFTAB* pInventory =
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pInventory;
        if (!pInventory || pInventory->Count() == 0)
        {
            return false;
        }

        Glacier::RefRun cursor{};
        pInventory->RunInitNxtRef(&cursor);
        Glacier::ZREF itemRef = pInventory->RunNxtRef(&cursor);
        while (cursor)
        {
            Glacier::ZGEOM* pItem = Glacier::ZGEOM::RefToPtr(itemRef);
            if (pItem && (pItem->GetObjectId() & Glacier::ZItemAmmo::m_Mask) != Glacier::ZItemAmmo::m_Id)
            {
                return true;
            }
            itemRef = pInventory->RunNxtRef(&cursor);
        }
        return false;
    }

    void ZGui::SetupPostFilterEvents()
    {
        if (!Glacier::g_pGameData->IsFrontEnd() && Glacier::g_pRenderDll->m_fPostFilterLOD == 0.0f)
        {
            return;
        }

        Glacier::CCom* pSceneCom = Glacier::g_pSysInterface->m_pEngineData->GetSceneCom();
        int collectionRef = 0;
        pSceneCom->GetVal("InventoryPFCollection", &collectionRef);
        ZASSERT(collectionRef != 0);
        Glacier::ZGEOM* pCollectionGeom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(collectionRef));
        m_pPostFilterCollection = static_cast<Glacier::ZPostFilterCollectionEvent*>(
            pCollectionGeom->FindEvent("PostFilterCollection"));
        ZASSERT(m_pPostFilterCollection);

        ZHitman3* pHitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        m_pCameraPostFilter = static_cast<Glacier::ZPostFilterEvent*>(
            pHitman->m_pCameraControl->m_pBaseGeom->FindEvent("PostFilter"));

        int setRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("InventoryPFSet", &setRef);
        ZASSERT(setRef != 0);
        Glacier::ZGEOM* pSetGeom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(setRef));
        m_pMenuPostFilter = static_cast<Glacier::ZPostFilterSetEvent*>(pSetGeom->FindEvent("PostFilterSet"));
        if (m_pMenuPostFilter)
        {
            m_pMenuPostFilter->SetiPrim(0);
            m_pMenuPostFilter->SetPriority(Glacier::CAMERA);
        }
        m_fPostFilterBlend = 0.0f;
    }

    void ZGui::ResetMenuPostFilter()
    {
        if (m_pMenuPostFilter)
        {
            m_pMenuPostFilter->SetiPrim(0);
            m_fPostFilterFadeDirection = 0.0f;
        }
    }

    void ZGui::BeginMenuPostFilter(bool bUseFirstFilter)
    {
        if (m_pMenuPostFilter)
        {
            m_pMenuPostFilter->GetiPrim(m_iSavedPostFilterPrim);
            const int32_t menuPrim = static_cast<int32_t>(
                m_pPostFilterCollection->GetPostfilterIndex(bUseFirstFilter ? 0 : 1));
            m_pMenuPostFilter->SetiPrim(menuPrim);
        }
        m_fPostFilterFadeDirection = m_iSavedPostFilterPrim ? 0.0f : 1.0f;
    }

    void ZGui::RestoreMenuPostFilter()
    {
        if (m_pMenuPostFilter)
        {
            m_pMenuPostFilter->SetiPrim(m_iSavedPostFilterPrim);
        }
        m_fPostFilterFadeDirection = m_iSavedPostFilterPrim ? 0.0f : -1.0f;
    }

    void ZGui::UpdateMenuPostFilter()
    {
        if (!m_pCameraPostFilter || !m_pMenuPostFilter || m_fPostFilterFadeDirection == 0.0f)
        {
            return;
        }

        const double blendStep = static_cast<double>(Glacier::g_pSysInterface->m_fActualTimeDelta) * 5.0;
        if (m_fPostFilterFadeDirection > 0.0f)
        {
            const double blend = static_cast<double>(m_fPostFilterBlend) + blendStep;
            m_fPostFilterBlend = static_cast<float>(blend);
            if (blend >= 1.0)
            {
                m_fPostFilterBlend = 1.0f;
                m_fPostFilterFadeDirection = 0.0f;
            }
        }
        else
        {
            const double blend = static_cast<double>(m_fPostFilterBlend) - blendStep;
            m_fPostFilterBlend = static_cast<float>(blend);
            if (blend <= 0.0)
            {
                m_fPostFilterBlend = 0.0f;
                m_fPostFilterFadeDirection = 0.0f;
            }
        }
        m_pMenuPostFilter->SetfPriorityBlend(m_fPostFilterBlend);
        if (Glacier::g_pSysInterface->m_pEngineData->m_bPause)
        {
            m_pCameraPostFilter->FrameUpdate();
        }
    }

    void ZGui::ResetInputAfterMenu()
    {
        if (Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->m_bUnpauseGame)
        {
            m_fEnableTime = static_cast<float>(ActualTime());
            m_fDisabledInputTime = static_cast<float>(ActualTime());
            Glacier::SysInput::instance->ResetTables(0);
        }
    }

    void ZGui::BeginBriefing()
    {
        auto& game = GameData();
        game.m_OSD->DrawOSD(false, false, false);
        game.m_pEventCamera->HideEventCamera();
        const char* level = game.m_LevelLinking.GetCurrentLevelName();
        if (level && std::strcmp(level, "M00") != 0)
        {
            game.m_BriefingControl.PlaySpeech(false);
        }
        BeginMenuPostFilter(false);
    }

    void ZGui::EndBriefing()
    {
        auto& game = GameData();
        game.m_OSD->DrawOSD(true, false, false);
        game.m_OSD->EnableOSDElement(6);
        game.m_BriefingControl.StopSpeech();
        game.m_BriefingControl.m_iCurrentHint = 0;
        game.m_pEventCamera->ShowEventCamera();
        RestoreMenuPostFilter();
    }

    void ZGui::MenuOpened(bool opened, EHM3Menu menu)
    {
        auto& game = GameData();
        bool pauseSound = true;
        switch (menu)
        {
        case InGameMenu:
            m_MenuOpenFlags = (m_MenuOpenFlags & ~0x04u) | (opened ? 0x04u : 0);
            if (opened)
            {
                if (m_fPostFilterBlend == 0.0f) BeginMenuPostFilter(false);
                game.m_pEventCamera->HideEventCamera();
                game.m_OSD->DrawOSD(false, false, false);
            }
            else
            {
                game.m_OSD->DrawOSD(true, false, false);
                game.m_pEventCamera->ShowEventCamera();
                RestoreMenuPostFilter();
            }
            break;
        case UnknownDemoMapWindow:
            pauseSound = false;
            m_MenuOpenFlags = (m_MenuOpenFlags & ~0x10u) | (opened ? 0x10u : 0);
            if (!opened) game.m_OSD->ShowCheatsMenu(false);
            break;
        case Map:
            pauseSound = false;
            m_MenuOpenFlags = (m_MenuOpenFlags & ~0x08u) | (opened ? 0x08u : 0);
            if (opened) game.m_Hitman3->OnMapOpened();
            else
            {
                game.m_OSD->DrawOSD(true, false, false);
                game.m_Hitman3->OnMapClosed();
            }
            break;
        case TutorialMenu:
            m_TutorialMenuFlags = (m_TutorialMenuFlags & ~1u) | (opened ? 1u : 0);
            break;
        case InventoryMenu:
            m_MenuOpenFlags = (m_MenuOpenFlags & ~1u) | (opened ? 1u : 0);
            if (opened)
            {
                BeginMenuPostFilter(false);
                game.m_pEventCamera->HideEventCamera();
                game.m_OSD->DrawOSD(false, false, false);
            }
            else
            {
                RestoreMenuPostFilter();
                game.m_OSD->DrawOSD(true, false, false);
                game.m_pEventCamera->ShowEventCamera();
                if (game.m_LevelControl) game.m_LevelControl->OnHitmanCloseInventory();
            }
            break;
        case LoadResultMenu:
            if (opened)
            {
                BeginMenuPostFilter(false);
                m_fPostFilterBlend = m_fPostFilterFadeDirection;
                game.m_pEventCamera->HideEventCamera();
                game.m_OSD->DrawOSD(false, false, false);
            }
            else
            {
                game.m_OSD->DrawOSD(true, false, false);
                game.m_pEventCamera->ShowEventCamera();
                RestoreMenuPostFilter();
                if (game.m_bLoadErrorM00) game.m_bForceBriefingM00 = true;
            }
            break;
        default:
            break;
        }
        if (!opened) ResetInputAfterMenu();
        if (menu == Briefing)
        {
            m_MenuOpenFlags = (m_MenuOpenFlags & ~0x20u) | (opened ? 0x20u : 0);
            if (opened) BeginBriefing();
            else EndBriefing();
        }
        if (pauseSound) PauseMenuSound(opened);
    }

    void ZGui::OpenBriefing(bool activateBeforeEffects)
    {
        int briefingRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("BriefingMenu", &briefingRef);
        if (!briefingRef) return;

        auto& game = GameData();
        auto* xml = game.m_pMenuElements->m_pXMLGUISystem;
        const auto activate = [&]()
        {
            const char* level = game.m_LevelLinking.GetCurrentLevelName();
            if (level && std::strcmp(level, "M00") == 0)
            {
                xml->ActivateMenu("TrainingBriefing", true);
                game.m_BriefingControl.m_iCurrentHint = 0;
            }
            else xml->ActivateMenu("MissionBriefing", true);
        };
        Glacier::g_pSysInterface->m_pEngineData->m_bPause = true;
        if (activateBeforeEffects) activate();
        m_MenuOpenFlags |= 0x20u;
        BeginBriefing();
        PauseMenuSound(true);
        if (!activateBeforeEffects) activate();
    }

    void ZGui::CloseBriefing(bool disabled)
    {
        auto* xml = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        const char* windowName = xml->GetTopWindow()->GetName();
        if (std::strcmp(windowName, "MissionBriefing") != 0 &&
            (disabled || std::strcmp(windowName, "TrainingBriefing") != 0))
        {
            ResetInputAfterMenu();
            m_MenuOpenFlags &= ~0x20u;
            EndBriefing();
            PauseMenuSound(false);
        }
        xml->CloseWindow(true);
        Glacier::g_pSysInterface->m_pEngineData->m_bPause = false;
    }

    void ZGui::CloseIngameMenu()
    {
        Glacier::zstring keyName(Glacier::Action::instance->GetKeyName("IngameMenu"));
        if (std::strcmp(keyName.c_str(), "esc") != 0)
        {
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->CloseWindow(true);
            Glacier::g_pSysInterface->m_pEngineData->m_bPause = false;
        }
    }

    void ZGui::ExecuteAction(const ZActionMenuBase::sActionEntry& entry, bool combine)
    {
        ZHitman3* hitman = GameData().m_Hitman3;
        ZASSERT(hitman);
        auto& control = static_cast<ZHM3ActionControl&>(*hitman);
        control.m_eCurrentAction = entry.m_eActionType;
        if (combine && (entry.m_eActionType == ePlace || entry.m_eActionType == eRetrieve))
        {
            control.m_pCurrentZAction = nullptr;
            control.m_pCurrentActionObject = nullptr;
            control.m_pItemContainer = static_cast<Glacier::ZItemContainer*>(entry.pActionObject);
            control.m_pPlaceRetrieveItem = entry.pExtra;
            control.ActOnCurrentAction();
        }
        else
        {
            control.m_pCurrentZAction = entry.pAction;
            control.m_pCurrentActionObject = entry.pActionObject;
            if (!control.ActOnCurrentAction() && control.m_pCurrentZAction)
            {
                hitman->OperateObject(control.m_pCurrentZAction);
            }
        }
    }

    bool ZGui::OpenContainerMenu(ZOSD* osd, const ZActionMenuBase::sActionEntry& entry)
    {
        if (!osd->ShowContainerMenu(true, entry.m_eActionType != eRetrieveItem,
                    static_cast<Glacier::ZItemContainer*>(entry.pActionObject)))
        {
            m_MenuOpenFlags &= ~0x80u;
            ActionMenu(osd).m_pSelectedAction = nullptr;
            return false;
        }
        ActionMenu(osd).m_pSelectedAction = entry.pAction;
        m_MenuOpenFlags |= 0x80u;
        m_fContainerOpenTime = FrameTime();
        return true;
    }

    void ZGui::CancelContainerMenu(ZOSD* osd)
    {
        m_fContainerOpenTime = 0.0f;
        m_MenuOpenFlags &= ~0x80u;
        m_fContainerCloseTime = FrameTime();
        osd->ShowContainerMenu(false, true, nullptr);
        ActionMenu(osd).m_pSelectedAction = nullptr;
        if ((m_MenuOpenFlags & 0x40u) != 0)
        {
            m_MenuOpenFlags &= ~0x40u;
            osd->ShowActionMenu(false);
        }
        ActionMenu(osd).m_bSelectionCancelled = false;
    }

    void ZGui::UpdateDisabledMenus(ZOSD* osd)
    {
        ZHitman3* hitman = GameData().m_Hitman3;
        auto* xml = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        if ((m_MenuOpenFlags & 0x08u) != 0)
        {
            const bool closeMap = m_bMapClose;
            m_bMapClose = false;
            if (closeMap)
            {
                osd->ShowMap(false);
                return;
            }
        }
        if ((hitman->m_CurrentStatusExtended & 0x40000u) == 0 && !hitman->IsKeyholeCamera()) return;

        if (CanProcessGameplayInput())
        {
            UpdateMenusClosedActions();
            if (m_bIngameMenu)
            {
                Glacier::g_pSysInterface->m_pEngineData->m_bPause = true;
                MenuOpened(true, InGameMenu);
                xml->ActivateMenu("IngameMenu", true);
            }
            else if (m_bBriefing) OpenBriefing(true);
            else if (m_bMapOpen && !hitman->IsKeyholeCamera() && !m_bMapDisabled)
            {
                osd->ShowMap(true);
                osd->DrawOSD(false, false, false);
            }
            else if (m_bActionMenuOpen)
            {
                if (osd->ShowActionMenu(true)) m_MenuOpenFlags |= 0x40u;
            }
            else if (m_bActionMenuFast)
            {
                const auto entry = ActionMenu(osd).GetFastFocused();
                if (entry.m_eActionType == eExitCloset || entry.m_eActionType == eExitKeyhole)
                    ExecuteAction(entry, false);
            }
        }
        else
        {
            UpdateMenusOpenActions();
            if ((m_MenuOpenFlags & 0x20u) != 0 && m_bBriefing) CloseBriefing(true);
            if ((m_MenuOpenFlags & 0x40u) != 0)
            {
                if (m_bActionMenuClose)
                {
                    const auto entry = ActionMenu(osd).GetFocused(false);
                    if (entry.m_eActionType == eExitCloset || entry.m_eActionType == eExitKeyhole)
                        ExecuteAction(entry, false);
                    m_MenuOpenFlags &= ~0x40u;
                    osd->ShowActionMenu(false);
                }
                else if (m_bMenuDown) ActionMenu(osd).FocusDown();
                else if (m_bMenuUp) ActionMenu(osd).FocusUp();
            }
            if ((m_MenuOpenFlags & 0x04u) != 0 && m_bIngameMenu) CloseIngameMenu();
        }
        m_bPostMenuInputSuppressed = true;
        m_fEnableTime = static_cast<float>(ActualTime());
        m_fPostMenuInputTime = static_cast<float>(ActualTime());
    }

    void ZGui::UpdateClosedMenus(ZOSD* osd)
    {
        auto* hitman = GameData().m_Hitman3;
        auto* xml = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        UpdateMenusClosedActions();
        if (m_bPostMenuInputSuppressed)
        {
            UpdateMapAndSanityCheck();
            if (!m_bIMOSanityCheck && !ActualTimePassed(m_fPostMenuInputTime + 0.5f)) return;
            m_bPostMenuInputSuppressed = false;
        }
        if (m_bHolster && !m_bCameraModeTransition)
        {
            m_pInventoryMenu->ToggleHolster();
            return;
        }
        if (m_bInventoryMenuOpen && !m_bCameraModeTransition && !hitman->IsDoingLinkActions())
        {
            if (HasSelectableInventoryItem())
            {
                m_MenuOpenFlags |= 1u;
                BeginMenuPostFilter(false);
                GameData().m_pEventCamera->HideEventCamera();
                GameData().m_OSD->DrawOSD(false, false, false);
                PauseMenuSound(true);
                xml->ActivateMenu("InventoryMenu", true);
            }
            return;
        }
        if (m_bPickupFast && !hitman->IsDoingLinkActions())
        {
            if (auto* action = osd->m_pPickupMenu->GetFastPickup()) hitman->OperateObject(action);
            return;
        }
        if (m_bActionMenuFast && !hitman->IsDoingLinkActions() && FrameTimePassed(m_fContainerCloseTime + 0.5f))
        {
            m_fContainerCloseTime = 0.0f;
            const auto entry = ActionMenu(osd).GetFastFocused();
            if (entry.m_eActionType == eCancel) return;
            if (entry.m_eActionType == ePlaceItem || entry.m_eActionType == eRetrieveItem)
                OpenContainerMenu(osd, entry);
            else ExecuteAction(entry, true);
            return;
        }
        if (m_bPickupMenuOpen && !hitman->IsDoingLinkActions())
        {
            if (osd->ShowPickupMenu(true)) m_MenuOpenFlags |= 2u;
            return;
        }
        if (m_bMapOpen && hitman->IsIngameMenusAllowed() && !m_bMapDisabled)
        {
            osd->ShowMap(true);
            osd->DrawOSD(false, false, false);
        }
        else if (m_bBriefing) OpenBriefing(false);
        else if (m_bIngameMenu)
        {
            Glacier::g_pSysInterface->m_pEngineData->m_bPause = true;
            MenuOpened(true, InGameMenu);
            xml->ActivateMenu("IngameMenu", true);
        }
        else if (m_bCheatsMenu) osd->ShowCheatsMenu(true);
        else if (m_bActionMenuOpen && !hitman->IsDoingLinkActions() && FrameTimePassed(m_fContainerCloseTime + 0.5f))
        {
            if (osd->ShowActionMenu(true)) m_MenuOpenFlags |= 0x40u;
        }
        else
        {
            const int category = GetCycleCategory();
            if (category != 7 && !hitman->IsDoingLinkActions() &&
                !hitman->IsWeaponSelectionBlocked() && !hitman->IsInScopeMode())
                m_pInventoryMenu->CycleItem(category);
        }
    }

    void ZGui::UpdateOpenMenus(ZOSD* osd, bool trcOpen)
    {
        auto* hitman = GameData().m_Hitman3;
        auto* xml = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        UpdateMenusOpenActions();
        if ((m_MenuOpenFlags & 1u) != 0)
        {
            if (trcOpen) m_pInventoryMenu->m_bCloseRequested = true;
            else if (m_bInventoryMenuClose || m_pInventoryMenu->m_bCloseRequested) xml->CloseWindow(true);
            return;
        }
        if ((m_MenuOpenFlags & 2u) != 0 && !trcOpen)
        {
            if (m_bPickupMenuClose)
            {
                const auto entry = osd->m_pPickupMenu->GetFocused(false);
                if (entry.pAction) hitman->OperateObject(entry.pAction);
                osd->ShowPickupMenu(false);
                m_MenuOpenFlags &= ~2u;
            }
            else if (m_bMenuDown) osd->m_pPickupMenu->FocusDown();
            else if (m_bMenuUp) osd->m_pPickupMenu->FocusUp();
            return;
        }
        if ((m_MenuOpenFlags & 8u) != 0 && !trcOpen)
        {
            if (m_bMapOpen) osd->ShowMap(false);
            return;
        }
        if ((m_MenuOpenFlags & 0x20u) != 0 && m_bBriefing && !trcOpen)
        {
            CloseBriefing(false);
            return;
        }
        if ((m_MenuOpenFlags & 4u) != 0 && m_bIngameMenu && !trcOpen)
        {
            CloseIngameMenu();
            return;
        }
        if ((m_MenuOpenFlags & 0x10u) != 0 && !trcOpen)
        {
            osd->UserInputCheats(GetSingleUserInput());
            return;
        }
        if ((m_MenuOpenFlags & 0x40u) != 0 && (m_MenuOpenFlags & 0x80u) == 0)
        {
            if (!m_bActionMenuClose && !trcOpen)
            {
                if (m_bMenuDown) ActionMenu(osd).FocusDown();
                else if (m_bMenuUp) ActionMenu(osd).FocusUp();
                return;
            }
            if (m_bActionMenuClose && !trcOpen)
            {
                const auto entry = ActionMenu(osd).GetFocused(false);
                switch (entry.m_eActionType)
                {
                case eCancel:
                    Glacier::g_pGameData->GetAudioOSDInterface().StopCurrentSound();
                    Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(12);
                    break;
                case ePlaceItem:
                case eRetrieveItem:
                    if (!OpenContainerMenu(osd, entry)) return;
                    break;
                default:
                    ExecuteAction(entry, true);
                    break;
                }
            }
            m_MenuOpenFlags &= ~0x40u;
            osd->ShowActionMenu(false);
            return;
        }
        if ((m_MenuOpenFlags & 0x80u) == 0) return;
        if (trcOpen)
        {
            CancelContainerMenu(osd);
            return;
        }
        if (m_bPickupFast)
        {
            if (auto* action = osd->m_pPickupMenu->GetFastPickup())
            {
                ActionMenu(osd).m_bSelectionCancelled = true;
                hitman->OperateObject(action);
            }
        }
        if (!m_bContainerMenuClose || !FrameTimePassed(m_fContainerOpenTime + 0.5f))
        {
            if (ActionMenu(osd).m_bSelectionCancelled) CancelContainerMenu(osd);
            else if (m_bMenuDown) osd->m_pContainerMenu->FocusDown();
            else if (m_bMenuUp) osd->m_pContainerMenu->FocusUp();
            return;
        }
        const auto entry = osd->m_pContainerMenu->GetFocused();
        if (entry.m_eActionType != eCancel)
        {
            auto& control = static_cast<ZHM3ActionControl&>(*hitman);
            control.m_eCurrentAction = entry.m_eActionType;
            control.m_pCurrentZAction = nullptr;
            control.m_pCurrentActionObject = nullptr;
            control.m_pItemContainer = entry.m_pContainer;
            control.m_pPlaceRetrieveItem = entry.m_pItem;
            control.ActOnCurrentAction();
        }
        m_fContainerOpenTime = 0.0f;
        m_MenuOpenFlags &= ~0x80u;
        m_fContainerCloseTime = FrameTime();
        osd->ShowContainerMenu(false, true, nullptr);
        ActionMenu(osd).m_pSelectedAction = nullptr;
        if ((m_MenuOpenFlags & 0x40u) != 0)
        {
            m_MenuOpenFlags &= ~0x40u;
            osd->ShowActionMenu(false);
        }
    }

    void ZGui::ClassFrameUpdate()
    {
        auto* osd = GameData().m_OSD;
        if (!osd) return;
        UpdateBackSkip();
        ActionMenu(osd).ForceUpdateEntryList();
        UpdateMenuPostFilter();
        ZHitman3* hitman = GameData().m_Hitman3;
        if (hitman->IsInCutsequence() || (hitman->IsDoingLinkActions() && !hitman->IsIngameMenusAllowed()))
        {
            if (hitman->HasBlockedMovementAction() && CanProcessGameplayInput())
            {
                UpdateMenusClosedActions();
                if (m_bActionMenuFast)
                {
                    const auto entry = ActionMenu(osd).GetFastFocused();
                    if (entry.m_eActionType == eOpenDoor || entry.m_eActionType == eCloseDoor)
                    {
                        auto& control = static_cast<ZHM3ActionControl&>(*hitman);
                        control.m_eCurrentAction = entry.m_eActionType;
                        control.m_pCurrentZAction = entry.pAction;
                        control.m_pCurrentActionObject = entry.pActionObject;
                        control.ActOnCurrentAction();
                    }
                }
            }
            m_bBlockedLinkAction = true;
            return;
        }
        if (m_bBlockedLinkAction)
        {
            m_bBlockedLinkAction = false;
            m_fEnableTime = static_cast<float>(ActualTime());
            m_fDisabledInputTime = static_cast<float>(ActualTime());
        }
        if (!IsMovementGuiAllowed()) return;
        if (m_bDisabled)
        {
            if (m_fDisabledInputTime != 0.0f && ActualTimePassed(m_fDisabledInputTime + 0.4f))
                m_fDisabledInputTime = 0.0f;
            if (m_fDisabledInputTime == 0.0f) UpdateDisabledMenus(osd);
            return;
        }
        if (m_fEnableTime != 0.0f && ActualTimePassed(m_fEnableTime + 0.4f)) m_fEnableTime = 0.0f;
        if (m_fEnableTime != 0.0f || m_bInputBlocked) return;
        auto* xml = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        const bool trcOpen = xml->m_iNumOfWindows > 0 && xml->m_eCurrentLayer == Glacier::ZXMLGUISystem::ETRC;
        if (CanProcessGameplayInput()) UpdateClosedMenus(osd);
        else UpdateOpenMenus(osd, trcOpen);
    }

    STATIC_CLASS_VAR_IMPL(ZGui, const char*, FactoryName, 0x7A1C60, "ZGui");
    STATIC_CLASS_VAR_IMPL(ZGui, Glacier::RTP::ZPropertyInfo, Info, 0x80A974, (Glacier::RTP::ZPropertyInfo {
        .First = nullptr,
        .Super = &Glacier::ZSTDOBJ::Info,
        .Name = nullptr
    }));
    DECLARE_ID_AND_MASK_IMPL(ZGui, 0x9B3538, 0x9B353C);
    REGISTER_GLACIER_GEOM_CLASS(ZGui, ZSTDOBJ, 0x200430u, 0x9B3588);
}
