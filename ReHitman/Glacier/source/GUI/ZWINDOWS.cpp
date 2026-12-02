#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/Control/ZCONTROL.h>
#include <Glacier/GUI/ZSlider.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/ZWinGfxHandler.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <algorithm>
#include <cstring>


namespace Glacier
{
    STATIC_GLOBAL_VAR(int, g_lShow2D, 0x007FD8E8, -1);

    ZWINDOWS::ZWINDOWS(const char* psName, ZBaseGeom* pBaseGeom)
        : ZWINGROUP(psName, pBaseGeom)
        , m_fBgScale(1.0f)
        , m_Subscribers(32, 4)
        , m_WindowStack(8, 0)
        , m_rtFreeSpriteArrays()
        , m_Cameras(4, 0)
        , m_pGfxHandler(nullptr)
        , m_iInputQuePos(0)
        , m_bLeftMouseDown(false)
        , m_bUpdateMouseFocus(false)
        , m_pExternalMouseColiGroup(nullptr)
        , m_bShow2d(true)
        , m_bFadeEnabled(true)
        , m_fFade(0.0f)
        , m_winInput()
        , m_iAlphaBackupCount(0)
        , m_aAlphaBackup{}
    {
        m_winInput.SetWindowsPtr(this);
        g_pEngineData->GetSceneCom()->SetVal("rWindows", GetRef(), CCOM_TYPE_REF);
    }

    ZWINDOWS::~ZWINDOWS()
    {
        g_pEngineData->GetSceneCom()->SetVal("rWindows", 0u, CCOM_TYPE_REF);
    }

    const RTP::ZPropertyInfo& ZWINDOWS::GetProperties() const
    {
        return ZWINDOWS::Info;
    }

    uint32_t ZWINDOWS::GetObjectId() const
    {
        return ZWINDOWS::m_Id;
    }

    void ZWINDOWS::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZWINDOWS::m_Id;
        mask = ZWINDOWS::m_Mask;
    }

    ZGEOMCLASSINFO* ZWINDOWS::GetOldClassInfo() const
    {
        return ZWINDOWS::m_OldClassInfo;
    }

    void ZWINDOWS::LoadInit()
    {
        // VERIFIED WITH PC AT 0x5525D0
        m_lGroupCon |= 0x400u;
        SetUseZBuffer(m_bUseZBuffer);
        m_bLeftMouseDownLastFrame = false;
        m_v2MousePos = {};
        m_v2glMouse = {};
        m_v2MouseDelta = {};
        m_rLastHit = 0;
        m_rLastPushed = 0;
        m_pControlInFocus = nullptr;
        m_v2Pos = {};
    }

    void ZWINDOWS::ClassInit()
    {
        LoadInit();
        ZWINGROUP::ClassInit();
        EnableClassCall(0x110);

        ZASSERT(m_pMainCamera);
        ZASSERT(m_pMainCamera->IsDerivedFrom<ZCAMERA>());
        m_pMainCamera->SetCameraRoot(GetRef());
        m_pMainCamera->CameraCon |= 0x210000u;

        g_pSysInterface->GetConfiguration();
        SetMouseSpeed(CConfiguration::m_fMouseSpeed);
        SetShowMouse(CConfiguration::m_bUseMouse);
    }

    ZGEOM* ZWINDOWS::Duplicate(ZGROUP* pDestGroup, const char* psName, bool bRecursive)
    {
        return ZGROUP::Duplicate(pDestGroup, psName, bRecursive);
    }

    void ZWINDOWS::CopyData(const ZGEOM* pSource)
    {
        ZWINGROUP::CopyData(pSource);
    }

    bool ZWINDOWS::Notify(ZWM_MESSAGE eMessage, int evData1, int evData2, ZWINGROUP* pGroup)
    {
        ZWMEVENT event{0, eMessage, evData1, evData2, false};
        const bool bHandled = NotifySubscribers(&event);
        return bHandled || (pGroup && eMessage < ZWN_FIRSTNOTIFY && Notify(&event, pGroup));
    }

    bool ZWINDOWS::Notify(ZWMEVENT* pEvent, ZWINGROUP* pGroup)
    {
        if (!pGroup)
            return false;

        pEvent->Return = false;
        pEvent->Target = pGroup->GetRef();
        while (!pEvent->Return && pGroup)
        {
            // PC 0x552F00 calls the virtual SendCommand (vtable slot 74), not
            // ClassCommand directly: SendCommand also runs CallEvents, which
            // forwards the ZWMEVENT to events attached to the group (e.g. the
            // ZXMLGUISystem attached to the base ZWINDOW -> OnCommand/OnKeyPress).
            SendCommand(pGroup, 0x8000, pEvent);
            ZGROUP* pParent = pGroup->Parent();
            pGroup = pParent && pParent->IsDerivedFrom<ZWINGROUP>()
                ? static_cast<ZWINGROUP*>(pParent) : nullptr;
        }
        return pEvent->Return;
    }

    bool ZWINDOWS::NotifySubscribers(ZWMEVENT* pEvent)
    {
        ZWMSUBSCRIPTION subscriptions[64];
        int count = 0;
        RefRun run;
        m_Subscribers.RunInitNxtRef(&run);
        for (uint32_t* pRef = m_Subscribers.RunNxtRefPtr(&run); pRef; pRef = m_Subscribers.RunNxtRefPtr(&run))
        {
            auto* pSubscription = reinterpret_cast<ZWMSUBSCRIPTION*>(pRef + 1);
            if ((pSubscription->dwMessages & pEvent->Message) != 0 &&
                (!pSubscription->bCompareParam || pSubscription->Param1._int == pEvent->Param1))
            {
                subscriptions[count++] = *pSubscription;
                ZASSERT(count < 64);
            }
        }

        for (int i = 0; i < count; ++i)
        {
            SendCommand(subscriptions[i].rSubscriber, 0x8000, pEvent);
            if (pEvent->Return)
                return true;
        }
        return false;
    }

    void ZWINDOWS::CheckCommands()
    {
        if (g_lShow2D == -1)
            return;

        if (g_lShow2D)
        {
            m_bShow2d = true;
            if (m_pMainCamera)
                m_pMainCamera->ActivateCam();
        }
        else
        {
            if (m_pMainCamera)
                m_pMainCamera->DeactivateCam();
            m_bShow2d = false;
        }
        g_lShow2D = -1;
    }

    void ZWINDOWS::SetFocusedControl(ZWINGROUP* pGroup)
    {
        if (m_pControlInFocus == pGroup)
            return;

        const ZREF rOld = m_pControlInFocus ? m_pControlInFocus->GetRef() : 0;
        const ZREF rNew = pGroup ? pGroup->GetRef() : 0;
        m_fFade = 1.0f;
        RestoreAlpha(m_pControlInFocus);
        Notify(ZWM_FOCUSLOST, static_cast<int>(rNew), 0, m_pControlInFocus);
        Notify(ZWM_FOCUSRECEIVED, static_cast<int>(rOld), 0, pGroup);
        m_pControlInFocus = pGroup;
        BackupAlpha(pGroup);
        Notify(ZWN_FOCUSCHANGED, static_cast<int>(rOld), static_cast<int>(rNew), nullptr);
    }

    ZWINGROUP* ZWINDOWS::GetFocusedControl()
    {
        return m_pControlInFocus;
    }

    void ZWINDOWS::ReleaseFocusedControl(ZWINGROUP* pGroup, bool bFocusParent)
    {
        if (m_pControlInFocus != pGroup)
            return;

        if (bFocusParent && pGroup && pGroup->IsDerivedFrom<ZCONTROL>())
        {
            if (ZCONTROL* pNext = static_cast<ZCONTROL*>(pGroup)->GetNextFocus(Whatever))
            {
                SetFocusedControl(pNext);
                return;
            }
        }
        Notify(ZWM_FOCUSLOST, 0, 0, m_pControlInFocus);
        m_pControlInFocus = nullptr;
        Notify(ZWN_FOCUSCHANGED, 0, 0, nullptr);
    }

    void ZWINDOWS::PushWindow(uint32_t id)
    {
        ZGEOM* pGeom = ZGEOM::RefToPtr(id);
        ZASSERT(pGeom && pGeom->IsDerivedFrom<ZWINDOW>());
        PushWindow(static_cast<ZWINDOW*>(pGeom));
    }

    void ZWINDOWS::PushWindow(ZWINDOW* pWindow)
    {
        ZWINDOW* pPrevious = nullptr;
        RefRun run;
        m_WindowStack.RunInitPrevRef(&run);
        for (uint32_t* pRef = m_WindowStack.RunPrevRefPtr(&run); pRef; pRef = m_WindowStack.RunPrevRefPtr(&run))
        {
            ZGEOM* pGeom = ZGEOM::RefToPtr(*pRef);
            if (pGeom)
            {
                pPrevious = static_cast<ZWINDOW*>(pGeom);
                break;
            }
            m_WindowStack.RunDelRef(&run);
        }
        if (pPrevious)
            Notify(ZWM_WINDOWCLOSE, static_cast<int>(pWindow->GetRef()), 0, pPrevious);
        m_WindowStack.Add(pWindow->GetRef());
        Notify(ZWM_WINDOWOPEN, static_cast<int>(pPrevious ? pPrevious->GetRef() : 0u), 1, pWindow);
        m_bUpdateMouseFocus = true;
    }

    void ZWINDOWS::PopWindow()
    {
        ZWINDOW* pTop = nullptr;
        ZWINDOW* pNext = nullptr;
        RefRun run;
        m_WindowStack.RunInitPrevRef(&run);
        for (uint32_t* pRef = m_WindowStack.RunPrevRefPtr(&run); pRef; pRef = m_WindowStack.RunPrevRefPtr(&run))
        {
            ZGEOM* pGeom = ZGEOM::RefToPtr(*pRef);
            if (!pGeom)
            {
                m_WindowStack.RunDelRef(&run);
                continue;
            }
            if (!pTop)
            {
                pTop = static_cast<ZWINDOW*>(pGeom);
                m_WindowStack.RunDelRef(&run);
            }
            else
            {
                pNext = static_cast<ZWINDOW*>(pGeom);
                break;
            }
        }
        if (pTop)
            Notify(ZWM_WINDOWCLOSE, static_cast<int>(pNext ? pNext->GetRef() : 0u), 1, pTop);
        if (pNext)
            Notify(ZWM_WINDOWOPEN, static_cast<int>(pTop ? pTop->GetRef() : 0u), 0, pNext);
        m_bUpdateMouseFocus = true;
    }

    ZREF ZWINDOWS::SetMousePos(const ZVector2& vPos)
    {
        // VERIFIED WITH PC AT 0x5527C0
        const float fScreenWidth = static_cast<float>(g_pSysInterface->m_lResolution[0]);
        const float fScreenHeight = static_cast<float>(g_pSysInterface->m_lResolution[1]);
        m_v2MousePos = vPos;
        if (m_v2MousePos.x > fScreenWidth)
            m_v2MousePos.x = fScreenWidth;
        if (m_v2MousePos.y > fScreenHeight)
            m_v2MousePos.y = fScreenHeight;
        if (m_v2MousePos.x < 0.0f)
            m_v2MousePos.x = 0.0f;
        if (m_v2MousePos.y < 0.0f)
            m_v2MousePos.y = 0.0f;

        ZVector2 mousePos = m_v2MousePos;
        ZGEOM* pMouse = ZGEOM::RefToPtr(m_rMouse);
        if (mousePos.x != m_v2Pos.x || mousePos.y != m_v2Pos.y)
        {
            m_v2Pos = mousePos;

            ZVector3 cursorPos{
                static_cast<float>(mousePos.x + 0.5),
                static_cast<float>(mousePos.y + 0.5),
                1.0f};
            ZVector3 mouseSize{};
            if (pMouse)
                pMouse->GetSize(mouseSize);

            if (cursorPos.x > static_cast<double>(fScreenWidth) - 4.0)
                cursorPos.x = static_cast<float>(static_cast<double>(fScreenWidth) - 4.0);
            if (cursorPos.y > static_cast<double>(fScreenHeight) - 4.0)
                cursorPos.y = static_cast<float>(static_cast<double>(fScreenHeight) - 4.0);
            cursorPos.x = static_cast<float>(std::floor(static_cast<double>(cursorPos.x)));
            cursorPos.y = static_cast<float>(std::floor(static_cast<double>(cursorPos.y)));
            if (pMouse)
                pMouse->SetPos(cursorPos);

            mousePos = m_v2Pos;
        }

        if (!pMouse)
            return 0;

        ZREF rResult = 0;
        RefRun run;
        m_Cameras.RunInitPrevRef(&run);
        for (ZREF cameraRef = m_Cameras.RunPrevRef(&run);
             run;
             cameraRef = m_Cameras.RunPrevRef(&run))
        {
            auto* pCamera = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(cameraRef));
            ZVector4 viewport{};
            pCamera->GetViewport(&viewport);

            const double viewportWidth = g_pSysInterface->m_lResolution[0];
            const float storedViewportWidth = static_cast<float>(viewportWidth);
            if (!(viewportWidth * viewport.x <= mousePos.x &&
                  (static_cast<double>(viewport.z) + viewport.x) * storedViewportWidth >= mousePos.x))
                continue;

            const double viewportTop = 1.0 - viewport.y;
            const double viewportHeight = g_pSysInterface->m_lResolution[1];
            if (!(viewportHeight * viewportTop >= mousePos.y &&
                  mousePos.y >= (viewportTop - viewport.w) * viewportHeight))
                continue;

            const ZVector2 centeredMouse{
                static_cast<float>(mousePos.x - static_cast<double>(storedViewportWidth) * viewport.z * 0.5),
                static_cast<float>(mousePos.y - static_cast<double>(g_pSysInterface->m_lResolution[1]) * viewport.w * 0.5)};

            SMouseColi coli{};
            coli.vColi.z = 9.9999997e37f;
            coli.pCamera = pCamera;

            ZGEOM* pCameraRoot = pCamera->GetCameraRoot();
            ZMat3x3 cameraMat;
            ZVector3 cameraPos;
            pCamera->GetRootTM(cameraMat, cameraPos);
            pCameraRoot->GetLocalMatPos(cameraMat, cameraPos);
            cameraPos.x = -cameraPos.x;
            cameraPos.y = -cameraPos.y;
            cameraPos.z = -cameraPos.z;
            cameraPos.x -= centeredMouse.x;
            cameraPos.y -= centeredMouse.y;

            ZMat3x3 identity;
            mreset(identity.data);
            ZWINGROUP* pCollisionGroup = m_pExternalMouseColiGroup
                ? m_pExternalMouseColiGroup
                : static_cast<ZWINGROUP*>(pCameraRoot);
            pCollisionGroup->GetMouseColi(coli, cameraPos, identity);
            if (coli.rGeom)
                rResult = coli.rGeom;
        }

        return rResult;
    }

    void ZWINDOWS::GetMousePos(ZVector2& vPos)
    {
        // VERIFIED WITH PC AT 0x5527A0
        vPos = m_v2MousePos;
    }

    void ZWINDOWS::SetShowMouse(bool bShowMouse)
    {
        // VERIFIED WITH PC AT 0x552740
        const bool bMouseActive = g_pSysInterface->m_bUseGameController ? false : bShowMouse;
        if (ZGEOM* pMouse = ZGEOM::RefToPtr(m_rMouse))
        {
            m_bMouseActive = bMouseActive;
            pMouse->Hide(!m_bMouseActive);
        }
    }

    ZREF ZWINDOWS::UpdateMouse()
    {
        // VERIFIED WITH PC AT 0x552BD0
        m_v2MouseDelta.x *= m_fMouseSpeed;
        m_v2MouseDelta.y *= m_fMouseSpeed;
        ZVector2 pos;
        GetMousePos(pos);
        pos.x += m_v2MouseDelta.x;
        pos.y += m_v2MouseDelta.y;
        const double distance = std::sqrt(
            static_cast<double>(m_v2MouseDelta.x) * m_v2MouseDelta.x +
            static_cast<double>(m_v2MouseDelta.y) * m_v2MouseDelta.y);
        m_v2MouseDelta = {};
        if (distance == 0.0f && !m_bUpdateMouseFocus)
            return m_rHitGeom;

        m_bUpdateMouseFocus = false;
        return SetMousePos(pos);
    }

    void ZWINDOWS::SetMouseSpeed(float fSpeed)
    {
        m_fMouseSpeed = fSpeed;
    }

    void ZWINDOWS::SetMousePosition(const ZVector2& vDt)
    {
        // VERIFIED WITH PC AT 0x552790
        SetMousePos(vDt);
    }

    void ZWINDOWS::SetMouseDeltaPos(const ZVector2& vDt)
    {
        // VERIFIED WITH PC AT 0x552CE0
        m_v2MouseDelta = vDt;
    }

    ZREF ZWINDOWS::GetMouseGeom()
    {
        return m_rMouse;
    }

    void ZWINDOWS::ForceUpdateMouse()
    {
        m_bUpdateMouseFocus = true;
    }

    void ZWINDOWS::AddCamera(ZCAMERA* pCam)
    {
        const ZREF ref = pCam->GetRef();
        if (!m_Cameras.Exists(ref))
            m_Cameras.AddSort(ref, -static_cast<float>(pCam->CameraListPri), 0);
    }

    void ZWINDOWS::RemoveCamera(ZCAMERA* pCam)
    {
        m_Cameras.RemoveIfExists(pCam->GetRef());
    }

    void ZWINDOWS::SetUseZBuffer(bool bValue)
    {
        if (!m_pMainCamera)
            return;
        m_pMainCamera->CameraType = m_bClearScreen ? 0 : 5;
        if (bValue && !m_bClearScreen)
            m_pMainCamera->CameraCon |= 0x8000;
        else
            m_pMainCamera->CameraCon &= ~0x8000;
    }

    bool ZWINDOWS::SetClearScreen(bool bValue)
    {
        const bool bPrevious = m_bClearScreen;
        m_bClearScreen = bValue;
        SetUseZBuffer(m_bUseZBuffer);
        return bPrevious;
    }

    void ZWINDOWS::SetBackColor(int lColor)
    {
        if (m_pMainCamera)
            m_pMainCamera->SetBackColor(lColor);
    }

    void ZWINDOWS::SetBackColor(int r, int g, int b)
    {
        SetBackColor(b | ((g | (r << 8)) << 8));
    }

    void ZWINDOWS::SetGfxHandler(ZWinGfxHandler* pGfx)
    {
        if (m_pGfxHandler)
            m_pGfxHandler->Delete();
        m_pGfxHandler = pGfx;
    }

    ZWinGfxHandler* ZWINDOWS::GetGfxHandler()
    {
        return m_pGfxHandler;
    }

    void ZWINDOWS::AddSubscriber(uint32_t id, int eventId, ZWINGROUP* pGroup, float fPriority, bool flag0C)
    {
        const ZREF ref = pGroup->GetRef();
        RemoveSubscriber(id, eventId, pGroup);
        auto* pSubscription = reinterpret_cast<ZWMSUBSCRIPTION*>(m_Subscribers.AddSort(id, fPriority, 0));
        pSubscription->rSubscriber = ref;
        pSubscription->dwMessages = id;
        pSubscription->Param1._int = eventId;
        pSubscription->bCompareParam = flag0C;
    }

    void ZWINDOWS::RemoveSubscriber(uint32_t id, int eventId, ZWINGROUP* pGroup)
    {
        const ZREF ref = pGroup->GetRef();
        RefRun run;
        m_Subscribers.RunInitNxtRef(&run);
        for (uint32_t* pRef = m_Subscribers.RunNxtRefPtr(&run); pRef; pRef = m_Subscribers.RunNxtRefPtr(&run))
        {
            auto* pSubscription = reinterpret_cast<ZWMSUBSCRIPTION*>(pRef + 1);
            if (pSubscription->rSubscriber == ref &&
                (!pSubscription->bCompareParam || pSubscription->Param1._int == eventId))
            {
                const uint32_t oldMessages = pSubscription->dwMessages;
                pSubscription->dwMessages &= ~id;
                if ((oldMessages & ~id) == 0)
                    m_Subscribers.RunDelRef(&run);
            }
        }
    }

    int ZWINDOWS::GetActivateBy(int iKey)
    {
        return m_winInput.GetActivatedBy(iKey);
    }

    void ZWINDOWS::InvalidateView()
    {
        for (ZBaseGeom* pBaseGeom = BaseGeom(); pBaseGeom; RecurGetNext(&pBaseGeom))
        {
            if (ZWINOBJ* pWinObj = geom_cast<ZWINOBJ>(pBaseGeom->GetGeom()))
                pWinObj->SetModified(true);
        }
    }

    void ZWINDOWS::FadeGroup(uint8_t lAlpha, ZWINGROUP* pGroup)
    {
        if (!pGroup || (!pGroup->IsDerivedFrom<ZBUTTON>() && !pGroup->IsDerivedFrom<ZSlider>()))
            return;
        for (ZBaseGeom* pBaseGeom = pGroup->BaseGeom(); pBaseGeom; pGroup->RecurGetNext(&pBaseGeom))
        {
            if (ZWINOBJ* pWinObj = geom_cast<ZWINOBJ>(pBaseGeom->GetGeom()); pWinObj && pWinObj->m_bAnimateAlpha)
                pWinObj->SetAlpha(lAlpha);
        }
    }

    void ZWINDOWS::EnableFade(bool bEnable)
    {
        if (m_bFadeEnabled == bEnable)
            return;
        m_bFadeEnabled = bEnable;
        if (bEnable)
            m_fFade = 1.0f;
        else
            FadeGroup(0xFE, m_pControlInFocus);
    }

    void ZWINDOWS::BackupAlpha(ZWINGROUP* pGroup)
    {
        if (!pGroup)
            return;
        m_iAlphaBackupCount = 0;
        for (ZBaseGeom* pBaseGeom = pGroup->BaseGeom(); pBaseGeom && m_iAlphaBackupCount < 8; pGroup->RecurGetNext(&pBaseGeom))
        {
            if (ZWINOBJ* pWinObj = geom_cast<ZWINOBJ>(pBaseGeom->GetGeom()); pWinObj && pWinObj->m_bAnimateAlpha)
                m_aAlphaBackup[m_iAlphaBackupCount++] = pWinObj->m_dwAmount;
        }
    }

    void ZWINDOWS::RestoreAlpha(ZWINGROUP* pGroup)
    {
        if (!pGroup)
            return;
        uint32_t index = 0;
        for (ZBaseGeom* pBaseGeom = pGroup->BaseGeom(); pBaseGeom && index < m_iAlphaBackupCount; pGroup->RecurGetNext(&pBaseGeom))
        {
            if (ZWINOBJ* pWinObj = geom_cast<ZWINOBJ>(pBaseGeom->GetGeom()); pWinObj && pWinObj->m_bAnimateAlpha)
                pWinObj->SetAlpha(m_aAlphaBackup[index++]);
        }
    }

    void ZWINDOWS::GetMainCamera(ZGEOMREF&)
    {
        ZASSERT(false);
    }

    void ZWINDOWS::SetMainCamera(const ZGEOMREF& rCamera)
    {
        m_pMainCamera = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(rCamera.m_Value));
        ZASSERT(m_pMainCamera);
        AddCamera(m_pMainCamera);
    }

    void ZWINDOWS::GetGfxHandlerRef(ZGEOMREF&)
    {
        ZASSERT(false);
    }

    void ZWINDOWS::SetGfxHandlerRef(const ZGEOMREF& rHandler)
    {
        m_pGfxHandler = static_cast<ZWinGfxHandler*>(ZGEOM::RefToPtr(rHandler.m_Value));
    }

    void ZWINDOWS::ClassFrameUpdate()
    {
        // VERIFIED WITH PC AT 0x553970
        CheckCommands();
        m_winInput.Update();
        for (int i = 0; i < m_iInputQuePos; ++i)
        {
            const int input = m_aiInputQue[i];
            Notify((input & 0x2000000) ? ZWM_KEYDOWN : ZWM_KEYUP,
                input & 0xFFFF, 0, m_pControlInFocus);
        }
        m_iInputQuePos = 0;

        if (m_bMouseActive)
        {
            auto* pPushedControl = static_cast<ZCONTROL*>(ZGEOM::RefToPtr(m_rLastPushed));
            auto* pPreviousHitControl = static_cast<ZCONTROL*>(ZGEOM::RefToPtr(m_rLastHit));

            int mouseX = 0;
            int mouseY = 0;
            std::memcpy(&mouseX, &m_v2MousePos.x, sizeof(mouseX));
            std::memcpy(&mouseY, &m_v2MousePos.y, sizeof(mouseY));
            if (pPushedControl)
                Notify(ZWM_MOUSEMOVE, mouseX, mouseY, pPushedControl);

            const ZREF rHit = UpdateMouse();
            ZGEOM* pHitGeom = ZGEOM::RefToPtr(rHit);
            ZCONTROL* pHitControl = nullptr;
            m_rHitGeom = 0;
            if (pHitGeom && pHitGeom->Parent())
            {
                ZGEOM* pParentGeom = pHitGeom;
                do
                {
                    ZGROUP* pParent = pParentGeom->Parent();
                    if (pParent->IsDerivedFrom<ZCONTROL>())
                    {
                        pHitControl = static_cast<ZCONTROL*>(pParent);
                        m_rHitGeom = rHit;
                    }
                    pParentGeom = pParent;
                }
                while (pParentGeom->Parent() && !m_rHitGeom);
            }

            if (m_bLeftMouseDown)
            {
                if (pHitControl)
                {
                    if (pPushedControl || m_bLeftMouseDownLastFrame)
                    {
                        if (pPushedControl == pHitControl)
                            pHitControl->Push(false);
                        if (pPreviousHitControl != pPushedControl && pPushedControl)
                            pPushedControl->MouseLeave();
                    }
                    else
                    {
                        pHitControl->Push(true);
                        m_rLastPushed = pHitControl->GetRef();
                    }
                }
                else
                {
                    if (pPushedControl)
                        pPushedControl->MouseLeave();
                    m_rLastHit = 0;
                }
            }
            else
            {
                if (pHitControl)
                {
                    if (pHitControl != pPreviousHitControl)
                    {
                        pHitControl->MouseEnter(false);
                        if (pPreviousHitControl)
                            pPreviousHitControl->MouseLeave();
                    }
                    else if (pHitControl == pPushedControl)
                    {
                        pHitControl->Release();
                        pHitControl->MouseEnter(true);
                        m_rLastPushed = 0;
                        pPushedControl = nullptr;

                        const ZREF rControl = pHitControl->GetRef();
                        std::memcpy(&mouseX, &m_v2MousePos.x, sizeof(mouseX));
                        std::memcpy(&mouseY, &m_v2MousePos.y, sizeof(mouseY));
                        Notify(ZWM_CLICK, mouseX, mouseY, pHitControl);
                        pHitControl = static_cast<ZCONTROL*>(ZGEOM::RefToPtr(rControl));
                    }

                    m_rLastHit = pHitControl ? pHitControl->GetRef() : 0;
                }
                else if (pPreviousHitControl)
                {
                    pPreviousHitControl->MouseLeave();
                    m_rLastHit = 0;
                }

                if (pPushedControl)
                    pPushedControl->MouseLeave();
                m_rLastPushed = 0;
            }

            m_bLeftMouseDownLastFrame = m_bLeftMouseDown;
        }

        if (m_bFadeEnabled)
        {
            const float timeDelta = g_pSysInterface->m_fActualTimeDelta + g_pSysInterface->m_fActualTimeDelta;
            const double fadeDelta = static_cast<double>(timeDelta) / g_pSysInterface->GetTimeMultiplier();
            const double nextFade = fadeDelta + m_fFade;
            m_fFade = static_cast<float>(nextFade);
            if (nextFade > 1.0)
                m_fFade = static_cast<float>(nextFade + fadeDelta);
            const double phase = std::fmod(static_cast<double>(m_fFade), 2.0);
            m_fFade = static_cast<float>(phase);
            FadeGroup(static_cast<uint8_t>(std::fabs(phase - 1.0) * 200.0 + 50.0), m_pControlInFocus);
        }
    }


#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZVirtualProperty<ZGEOMREF> GfxHandler
        {
            .m_Node = { .m_Next = nullptr, .m_Name = "GfxHandler", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZWINDOWS::GetGfxHandlerRef,
            .m_Set = &ZWINDOWS::SetGfxHandlerRef
        };
        static RTP::ZVirtualProperty<ZGEOMREF> MainCamera
        {
            .m_Node = { .m_Next = GfxHandler, .m_Name = "MainCamera", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZWINDOWS::GetMainCamera,
            .m_Set = &ZWINDOWS::SetMainCamera
        };
        static RTP::ZDataProperty<bool> ClearScreen
        {
            .m_Node = { .m_Next = MainCamera, .m_Name = "m_bClearScreen", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZWINDOWS, m_bClearScreen)
        };
        static RTP::ZDataProperty<bool> UseZBuffer
        {
            .m_Node = { .m_Next = ClearScreen, .m_Name = "m_bUseZBuffer", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZWINDOWS, m_bUseZBuffer)
        };
        static RTP::ZDataProperty<ZGEOMREF> Mouse
        {
            .m_Node = { .m_Next = UseZBuffer, .m_Name = "m_rMouse", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWINDOWS, m_rMouse))
        };
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZWINDOWS,
        ZWINGROUP,
        0x009A2A30,
        "ZWINDOWS",
        0x0077D768,
        cProperties::Mouse,
        0x00813F44,
        0x009A29E0,
        0x009A29E4
    );
#   pragma endregion
}
