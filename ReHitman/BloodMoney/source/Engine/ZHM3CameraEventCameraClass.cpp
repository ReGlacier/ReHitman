#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Engine/ZHM3OverlayCameraClass.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>

#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZFightController.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/Debug/ZDrawDebugText.h>
#include <Glacier/Render/Debug/Globals.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/Draw/ZDrawSurface.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <algorithm>

#include <cstring>

namespace Hitman
{
    namespace
    {
        constexpr int32_t kEventStackCapacity = 10;
        constexpr int32_t kCameraAnimBoneId = 57;
        constexpr int32_t kNoCameraAnimBoneId = 1023;
        constexpr float kPipAnimDuration = 0.125f;
        constexpr float kPipAnimDelay = 0.25f;
        constexpr float kPipAnimProgressIdle = 0.9f;
        bool g_bEventCameraPushBlocked = false; // PC 0x9B0E18

        ZHM3GameData& GameData()
        {
            ZASSERT(Glacier::g_pGameData != nullptr);
            return *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        }

        bool IsZero(const Glacier::ZVector3& value)
        {
            return value.x == 0.0f && value.y == 0.0f && value.z == 0.0f;
        }

        bool IsIdentity(const Glacier::ZMat3x3& matrix)
        {
            Glacier::ZMat3x3 identity;
            Glacier::mreset(identity.data);
            return std::memcmp(matrix.data, identity.data, sizeof(matrix.data)) == 0;
        }

        Glacier::ZVector3 CenterPoint(Glacier::ZGEOM* pGeom)
        {
            ZASSERT(pGeom != nullptr);
            Glacier::ZVector3 point(pGeom->m_baseGeom->Cen());
            pGeom->GetRootPoint(point);
            return point;
        }
    }

    void ZHM3OverlayCameraClass::SetViewSize(float fX, float fY, float fWidth, float fHeight)
    {
        m_ViewSize[0] = static_cast<uint32_t>(fX);
        m_ViewSize[1] = static_cast<uint32_t>(fY);
        m_ViewSize[2] = static_cast<uint32_t>(fWidth);
        m_ViewSize[3] = static_cast<uint32_t>(fHeight);
        if (m_pBorderTopLeft)
            m_pBorderTopLeft->SetScale({fWidth / m_pBorderTopLeft->m_iOriginalSizeX,
                fHeight / m_pBorderTopLeft->m_iOriginalSizeY}, false);
    }

    void ZHM3OverlayCameraClass::SetOverlaySurfaceHidden(bool bHidden)
    {
        if (m_pBorderTopLeft)
            m_pBorderTopLeft->Hide(bHidden);
    }

    void ZHM3OverlayCameraClass::SetOverlaySurfaceSize(float fWidth, float fHeight)
    {
        if (!m_pBorderTopLeft)
            return;
        m_pBorderTopLeft->SetScale({fWidth / m_pBorderTopLeft->m_iOriginalSizeX,
            fHeight / m_pBorderTopLeft->m_iOriginalSizeY}, false);
        m_pBorderTopLeft->SetModified(true);
    }

    void ZHM3OverlayCameraClass::ActivateOverlay(EOverlayType eOverlay, Glacier::IView* pView)
    {
        m_fOverlayDistance = -1000.0f;
        m_fOverlayBumpDistance = 0.0f;
        m_fOverlayEaseInDistance = 0.0f;
        m_eBorderType = static_cast<EBorderType>(eOverlay);
        switch (eOverlay)
        {
            case eOverlay_Sniper: m_pActiveOverlay = m_pSniperOverlay; break;
            case eOverlay_Binocular: m_pActiveOverlay = m_pBinocularOverlay; break;
            case eOverlay_Keyhole: m_pActiveOverlay = m_pKeyholeOverlay; break;
            case eOverlay_Closet: m_pActiveOverlay = m_pClosetOverlay; break;
            case eOverlay_EventCamera: m_pActiveOverlay = m_pEventCameraOverlay; break;
            default: m_pActiveOverlay = m_pSniperOverlay; break;
        }
        m_bUseEaseIn = false;
        SetCameraRoot(m_pActiveOverlay ? m_pActiveOverlay->GetRef() : 0);
        m_pShutter = m_pActiveOverlay ? static_cast<Glacier::ZGROUP*>(m_pActiveOverlay->FindGeom("shutter", nullptr)) : nullptr;
        if (!m_pShutter && m_pActiveOverlay)
            m_pShutter = static_cast<Glacier::ZGROUP*>(m_pActiveOverlay->FindGeom("frame_shutter", nullptr));
        m_pBorderSeparator = m_pActiveOverlay ? static_cast<Glacier::ZWINPIC*>(m_pActiveOverlay->FindGeom("Border_Seperator", nullptr)) : nullptr;
        m_pBorderTopLeft = m_pActiveOverlay ? static_cast<Glacier::ZWINPIC*>(m_pActiveOverlay->FindGeom("Border_TopLeft", nullptr)) : nullptr;
        m_pBorderBottomRight = m_pActiveOverlay ? static_cast<Glacier::ZWINPIC*>(m_pActiveOverlay->FindGeom("Border_BottomRight", nullptr)) : nullptr;
        if (m_pBorderTopLeft)
            m_pBorderTopLeft->Hide(true);
        if (m_pBorderBottomRight)
            m_pBorderBottomRight->Hide(true);
        if (!pView)
            Glacier::g_pSysInterface->WindowFirst->AddCamera(this, 0, 1000.0f);
    }

    void ZHM3OverlayCameraClass::DeactivateOverlay(Glacier::IView* pView)
    {
        m_pDistanceDigitsGroup = nullptr;
        m_pZoomDigitsGroup = nullptr;
        if (!pView && Glacier::g_pSysInterface->WindowFirst)
            Glacier::g_pSysInterface->WindowFirst->RemoveCamera(this, 0);
        m_pActiveOverlay = nullptr;
        m_SubWindow = nullptr;
    }

    ZHM3CameraEventCameraClass::ZHM3CameraEventCameraClass(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZHM3CameraClass(psName, pBaseGeom)
        , ZHM3CameraBaseFunc()
    {
        m_lPipAnimStartTime = 0;
        m_lEventDeactivateTime = 0;
        m_lStackSize = 0;
        m_bEventCameraActive = 0;
        m_bPipCamEnabled = true;
        m_lNextEventId = 1;
        m_fCurrentDistance = 0.0f;
        m_pOverlayCamera = nullptr;
        m_bDebugShowPipRect = 0;
        GameData().m_pEventCamera = this;
        ZASSERT((m_Mask & GetObjectId()) == m_Id);

        Glacier::ZRender* pWindow = Glacier::g_pSysInterface->WindowFirst;
        if (pWindow)
        {
            const float width = static_cast<float>(pWindow->GetSizeX());
            m_vPipRect[0] = width - 0.4f * width;
            m_vPipRect[1] = 0.0f;
            m_vPipRect[2] = width;
            m_vPipRect[3] = static_cast<float>(pWindow->GetSizeY());
        }
        else
        {
            std::memset(m_vPipRect, 0, sizeof(m_vPipRect));
        }
        m_ePipAnimMode = eViewPosition_Horizontal;
        m_bHidden = false;
        m_lHiddenCounter = 0;
        std::memset(m_ScissorRect, 0, sizeof(m_ScissorRect));
        m_bPipCamEnabled = Glacier::g_pSysInterface->GetConfiguration()->GetGenericBool("PipCamEnabled", true);
    }

    ZHM3CameraEventCameraClass::~ZHM3CameraEventCameraClass() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3CameraEventCameraClass::GetProperties() const { return Info; }
    uint32_t ZHM3CameraEventCameraClass::GetObjectId() const { return m_Id; }
    void ZHM3CameraEventCameraClass::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    Glacier::ZGEOMCLASSINFO* ZHM3CameraEventCameraClass::GetOldClassInfo() const { return m_OldClassInfo; }
    void ZHM3CameraEventCameraClass::CopyData(const Glacier::ZGEOM* source) { ZHM3CameraClass::CopyData(source); }

    void ZHM3CameraEventCameraClass::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        ZCAMERA::LoadSave(stream, bSaving);
        stream.Exchange("m_pCameraAddAlwaysDrawGeom", m_pCameraAddAlwaysDrawGeom);
        uint8_t pipAnimMode = static_cast<uint8_t>(m_ePipAnimMode);
        stream.Exchange("m_ePipAnimMode", pipAnimMode);
        if (!bSaving)
            m_ePipAnimMode = static_cast<EViewPosition>(pipAnimMode);

        int32_t hiddenCounter = m_lHiddenCounter;
        bool hidden = m_bHidden;
        if (bSaving && GameData().m_Gui && GameData().m_Gui->m_bCameraModeTransition && ++hiddenCounter >= 0)
            hidden = false;
        stream.Exchange("m_lHiddenCounter", hiddenCounter);
        stream.Exchange("m_bHidden", hidden);
        if (!bSaving)
        {
            m_lHiddenCounter = hiddenCounter;
            m_bHidden = hidden;
        }

        if (bSaving)
        {
            stream.Exchange("StackSize", m_lStackSize);
            for (int32_t i = 0; i < m_lStackSize; ++i)
                ExchangeStackEntry(stream, m_Stack[i]);
        }
        else
        {
            int32_t count = 0;
            stream.Exchange("StackSize", count);
            for (int32_t i = 0; i < count; ++i)
            {
                SEventCamEntry entry{};
                ExchangeStackEntry(stream, entry);
                PushStackEntry(entry, static_cast<float>(entry.m_iId));
            }
        }
    }

    void ZHM3CameraEventCameraClass::ExchangeStackEntry(Glacier::ISerializerStream& stream, SEventCamEntry& entry)
    {
        stream.Exchange("m_iId", entry.m_iId);
        stream.Exchange("m_pGeom", entry.m_pGeom);
        stream.Exchange("m_pGeom2", entry.m_pGeom2);
        stream.ExchangeArray("m_vPosition", entry.m_vPosition.Get(), 3);
        stream.Exchange("m_iBoneId", entry.m_iBoneId);
        uint8_t viewPosition = static_cast<uint8_t>(entry.m_eViewPosition);
        uint8_t type = static_cast<uint8_t>(entry.m_eType);
        stream.Exchange("m_eViewPosition", viewPosition);
        stream.Exchange("m_eType", type);
        entry.m_eViewPosition = static_cast<EViewPosition>(viewPosition);
        entry.m_eType = static_cast<EEventCameraType>(type);
        stream.Exchange("EventActivateTime", entry.m_fEventActivateTime);
        stream.Exchange("EventDeactivateTime", entry.m_fEventDeactivateTime);
        stream.Exchange("m_fCurDist", entry.m_fCurDist);
        stream.Exchange("m_fAnglePitch", entry.m_fAnglePitch);
        stream.Exchange("m_fAngleYaw", entry.m_fAngleYaw);
        stream.Exchange("m_fFov", entry.m_fFov);
        stream.Exchange("m_bSecOverlay", entry.m_bSecOverlay);
        stream.ExchangeArray("m_mCamera", entry.m_mCamera.data, 9);
        stream.ExchangeArray("m_vCamera", entry.m_vCamera.Get(), 3);
    }

    void ZHM3CameraEventCameraClass::ClassInit2()
    {
        ZHM3CameraClass::ClassInit2();
        HideAllEvents();
        SetFar(30000.0f);
    }

    void ZHM3CameraEventCameraClass::PostClassInit2() { if (m_bEventCameraActive) RepushActiveEvent(); }
    void ZHM3CameraEventCameraClass::InitializeView() {}
    bool ZHM3CameraEventCameraClass::IsActive() { return m_bEventCameraActive != 0 && !m_bHidden; }
    bool ZHM3CameraEventCameraClass::IsEventCameraActive() const { return m_bEventCameraActive != 0; }

    void ZHM3CameraEventCameraClass::ClassFrameUpdate()
    {
        if (!m_lStackSize)
            return;
        if (Glacier::g_bd3dDeviceLost)
        {
            HideAllEvents();
            return;
        }
        SEventCamEntry entry = m_Stack[0];
        if (m_bEventCameraActive)
        {
            ApplyStackEntry(entry);
            UpdatePipAnimation();
        }
        else if (entry.m_eType == eEventCamera_Overlay)
        {
            ActivateEventCamera();
        }
    }

    void ZHM3CameraEventCameraClass::AddAlwaysDrawGeom(const Glacier::ZBaseGeom* pBaseGeom)
    {
        m_pCameraAddAlwaysDrawGeom = const_cast<Glacier::ZBaseGeom*>(pBaseGeom);
        ZCAMERA::AddAlwaysDrawGeom(pBaseGeom);
    }

    Glacier::ZGEOM* ZHM3CameraEventCameraClass::CameraGeom()
    {
        ZASSERT((Glacier::ZCAMERA::m_Mask & GetObjectId()) == Glacier::ZCAMERA::m_Id);
        return this;
    }

    void ZHM3CameraEventCameraClass::PushEvent()
    {
        Glacier::ZRender* pWindow = Glacier::g_pSysInterface->WindowFirst;
        const float width = static_cast<float>(pWindow->GetSizeX());
        const float height = static_cast<float>(pWindow->GetSizeY());
        m_pEventView = pWindow->CreateView(2, Glacier::ZDrawSurface::SCREEN);
        ApplyPipViewport(width - 0.4f * width, 50.0f, width - 50.0f, 0.4f * height);
        m_pEventView->AddCamera(this);
        m_pEventView->AddCamera(m_pOverlayCamera);
        RepushActiveEvent();
    }

    int32_t ZHM3CameraEventCameraClass::PushEvent(Glacier::ZGEOM* pGeom)
    {
        return PushEvent(pGeom, eEventCamera_TwoActor, nullptr, nullptr, nullptr, eViewPosition_Default);
    }

    int32_t ZHM3CameraEventCameraClass::PushEvent(Glacier::ZGEOM* pGeom, EEventCameraType eType,
        Glacier::Animation::ActiveAnimation* pAnim, Glacier::ZGEOM* pGeom2,
        const Glacier::ZVector3* pPosition, EViewPosition eViewPosition)
    {
        float delta = Glacier::g_pSysInterface->m_fActualTimeDelta;
        if (delta <= 0.0f)
            delta = 1.0f;
        const float fps = std::min(65535.0f, static_cast<float>(static_cast<int32_t>(1.0f / delta + 0.5f)));
        const char* levelName = GameData().m_LevelLinking.GetCurrentLevelName();
        const bool isM00 = levelName && std::strcmp(levelName, "M00") == 0;
        Glacier::ZEventBase* pEvent = Glacier::ZEventBuffer::Instance().ConvEventRefToPtr(GameData().m_rFightController);
        const float combatStrength = pEvent
            ? static_cast<Glacier::ZFightController*>(pEvent)->GetTotalStrength(GameData().m_rPlayer)
            : 0.0f;
        const bool cameraConflict = GameData().m_Hitman3 && GameData().m_Hitman3->m_NearEnemiesList.Count() != 0
            && GameData().m_Hitman3->m_NearEnemiesList.Get(0)->m_fAngle != 0.0f;

        if (isM00)
        {
            if (combatStrength > 0.0f || g_bEventCameraPushBlocked || !m_bPipCamEnabled || cameraConflict)
                return 0;
        }
        else if (combatStrength > 0.0f || g_bEventCameraPushBlocked || !m_bPipCamEnabled || fps < 25.0f || cameraConflict)
        {
            return 0;
        }

        if (eType == eEventCamera_TimedFollow && pGeom && pGeom->m_baseGeom->GetOwnerRoom() == static_cast<Glacier::ZROOM*>(Glacier::g_pSysInterface->m_pEngineData->m_pRoot))
            return 0;

        SEventCamEntry entry{};
        entry.m_eType = eType;
        entry.m_iId = m_lNextEventId++;
        entry.m_pGeom = pGeom;
        entry.m_pGeom2 = pGeom2;
        if (pPosition)
            entry.m_vPosition = *pPosition;
        entry.m_eViewPosition = eViewPosition;
        entry.m_iBoneId = kNoCameraAnimBoneId;
        if (pAnim && pAnim->header->HasBone(Glacier::g_pEngineData->m_AnimationManager, Glacier::eCamera))
        {
            entry.m_iBoneId = kCameraAnimBoneId;
            pAnim->AddCallBack(static_cast<float>(pAnim->header->m_Frames) - 1.0f,
                static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(&ZHM3CameraEventCameraClass::EventAnimationFinished),
                entry.m_iId, GetRef(), 1);
            EnableClassCall(16);
        }
        if (!m_bEventCameraActive && eType != eEventCamera_Overlay)
            ActivateEventCamera();
        PrepareStackEntry(entry);
        PushStackEntry(entry, static_cast<float>(entry.m_iId));
        return entry.m_iId;
    }

    bool ZHM3CameraEventCameraClass::EventAnimationFinished(Glacier::Animation::ActiveAnimation*, float, float, unsigned int iEventId)
    {
        PopEventById(static_cast<int32_t>(iEventId));
        return true;
    }

    int32_t ZHM3CameraEventCameraClass::PopEventById(int32_t iEventId)
    {
        if (!iEventId)
            return 0;
        const int32_t index = FindStackEntryById(iEventId);
        if (index >= 0)
        {
            const SEventCamEntry entry = m_Stack[index];
            RemoveStackEntryAt(index);
            CleanupPoppedEntry(entry);
        }
        if (m_lStackSize)
        {
            SEventCamEntry top = m_Stack[0];
            if (m_fPipAnimProgress >= 1.0f)
                m_fPipAnimProgress = kPipAnimProgressIdle;
            ApplyPreparedStackEntry(top);
            return top.m_iId;
        }
        HideAllEvents();
        return 0;
    }

    void ZHM3CameraEventCameraClass::ActivateEventCamera()
    {
        ActivateCam();
        EnableClassCall(16);
        m_bEventCameraActive = 1;
        m_lPipAnimStartTime = Glacier::g_pSysInterface->FrameTime.secs;
        if (m_pOverlayCamera && !m_bHidden)
        {
            m_pOverlayCamera->ActivateCam();
            m_pOverlayCamera->MakeActive();
            m_pOverlayCamera->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_EventCamera, m_pEventView);
        }
    }

    void ZHM3CameraEventCameraClass::HideEventCamera()
    {
        if (m_lHiddenCounter >= 0 && --m_lHiddenCounter < 0)
        {
            m_bHidden = true;
            if (m_pOverlayCamera && m_bEventCameraActive)
            {
                uint32_t zero[4]{};
                Glacier::IDraw::Instance()->FindView(0)->SetOverrideScissor(zero);
                m_pOverlayCamera->DeactivateCam();
                m_pOverlayCamera->DeactivateOverlay(m_pEventView);
                if (m_bDebugShowPipRect)
                    DebugDrawPipRect(-1.0f, m_vPipRect[1], m_vPipRect[2], m_vPipRect[3]);
            }
        }
        else if (m_lHiddenCounter < 0)
        {
            --m_lHiddenCounter;
        }
    }

    void ZHM3CameraEventCameraClass::ShowEventCamera()
    {
        if (m_lHiddenCounter < 0 && ++m_lHiddenCounter >= 0)
        {
            m_bHidden = false;
            if (m_pOverlayCamera && m_bEventCameraActive)
            {
                Glacier::IDraw::Instance()->FindView(0)->SetOverrideScissor(m_ScissorRect);
                m_pOverlayCamera->ActivateCam();
                m_pOverlayCamera->MakeActive();
                m_pOverlayCamera->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_EventCamera, m_pEventView);
                m_pOverlayCamera->SetViewSize(m_vPipRect[0], m_vPipRect[1], m_vPipRect[2], m_vPipRect[3]);
                if (m_bDebugShowPipRect)
                    DebugDrawPipRect(m_vPipRect[0], m_vPipRect[1], m_vPipRect[2], m_vPipRect[3]);
            }
        }
        else if (m_lHiddenCounter >= 0)
        {
            ++m_lHiddenCounter;
        }
    }

    void ZHM3CameraEventCameraClass::SetPipCamEnabled(bool enabled)
    {
        m_bPipCamEnabled = enabled;
        Glacier::g_pSysInterface->GetConfiguration()->SetGenericOption("PipCamEnabled", enabled);
    }

    void ZHM3CameraEventCameraClass::ApplyPipViewport(float x, float y, float width, float height)
    {
        m_vPipRect[0] = x;
        m_vPipRect[1] = y;
        m_vPipRect[2] = width;
        m_vPipRect[3] = height;
        m_ViewPort[0] = static_cast<uint32_t>(x);
        m_ViewPort[1] = static_cast<uint32_t>(y);
        m_ViewPort[2] = static_cast<uint32_t>(width);
        m_ViewPort[3] = static_cast<uint32_t>(height);
        m_pEventView->SetViewport(m_ViewPort);
        m_ScissorRect[0] = 0;
        m_ScissorRect[1] = 0;
        m_ScissorRect[2] = x != 0.0f ? static_cast<uint32_t>(x) : static_cast<uint32_t>(width);
        m_ScissorRect[3] = y != 0.0f ? static_cast<uint32_t>(y) : static_cast<uint32_t>(height);
        if (m_bEventCameraActive && !m_bHidden)
            Glacier::IDraw::Instance()->FindView(0)->SetOverrideScissor(m_ScissorRect);
        if (m_pOverlayCamera)
            m_pOverlayCamera->SetViewSize(x, y, width, height);
    }

    void ZHM3CameraEventCameraClass::SetCameraTransform(const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& position)
    {
        CameraGeom()->SetRootTM(matrix, position);
    }

    void ZHM3CameraEventCameraClass::SetCameraLookAt(const Glacier::ZVector3& camera, const Glacier::ZVector3& lookAt)
    {
        Glacier::ZMat3x3 matrix;
        CalcCameraMatFromPosPos(matrix, camera, lookAt);
        SetCameraTransform(matrix, camera);
    }

    bool ZHM3CameraEventCameraClass::AvoidCameraCollision(Glacier::ZGEOM* pGeom,
        const Glacier::ZVector3& lookAt, Glacier::ZVector3& camera, int32_t depth)
    {
        Glacier::COLI collision;
        collision.lp = lookAt;
        collision.ln = camera - lookAt;
        const uint32_t control = pGeom->m_baseGeom->m_lControl & (m_lStackSize && m_Stack[0].m_eType == eEventCamera_TimedFollow ? 255u : 2u);
        pGeom->m_baseGeom->SetControl(0, control);
        const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 255, -1, true, false);
        pGeom->m_baseGeom->SetControl(control, 0);
        if (!hit)
            return false;
        Glacier::ZVector3 direction = camera - lookAt;
        const float distance = direction.Length() * collision.t;
        if (distance >= 50.0f || depth >= 3)
        {
            Glacier::vsetlen(direction.Get(), distance * 0.9f);
            camera = lookAt + direction;
        }
        else
        {
            const float reflection = (direction.x * collision.ln.x + direction.y * collision.ln.y + direction.z * collision.ln.z) * -2.1f;
            camera += collision.ln * reflection;
            AvoidCameraCollision(pGeom, lookAt, camera, depth + 1);
        }
        return true;
    }

    void ZHM3CameraEventCameraClass::ApplyStackEntry(const SEventCamEntry& entry)
    {
        ZASSERT(entry.m_eType >= eEventCamera_TwoActor && entry.m_eType <= eEventCamera_FollowCenter);
        switch (entry.m_eType)
        {
            case eEventCamera_TwoActor:
            {
                ZASSERT(entry.m_pGeom2 != nullptr);
                Glacier::ZVector3 first = CenterPoint(entry.m_pGeom ? entry.m_pGeom : entry.m_pGeom2);
                Glacier::ZVector3 second = CenterPoint(entry.m_pGeom2);
                first.y = second.y;
                if ((first - second).Length() <= 0.00012207031f)
                {
                    Glacier::ZVector3 lookAt = CenterPoint(entry.m_pGeom);
                    Glacier::ZVector3 direction;
                    CameraCalcRotVector(direction, entry.m_fAngleYaw, entry.m_fAnglePitch, 0.0f);
                    Glacier::vsetlen(direction.Get(), entry.m_fCurDist);
                    Glacier::ZVector3 camera = lookAt + direction;
                    AvoidCameraCollision(entry.m_pGeom, lookAt, camera, 0);
                    SetCameraLookAt(camera, lookAt);
                    break;
                }
                if (!IsZero(entry.m_vCamera) && !IsIdentity(entry.m_mCamera))
                {
                    SetCameraTransform(entry.m_mCamera, entry.m_vCamera);
                    break;
                }
                Glacier::ZVector3 lookAt = CenterPoint(entry.m_pGeom2);
                Glacier::ZVector3 camera = lookAt + Glacier::ZVector3{0.0f, entry.m_fCurDist, 0.0f};
                AvoidCameraCollision(entry.m_pGeom2, lookAt, camera, 0);
                Glacier::ZVector3 side = first - second;
                side.y = 0.0f;
                Glacier::vnorm(side.Get());
                Glacier::ZMat3x3 matrix;
                matrix.data[0] = 0.0f; matrix.data[1] = -1.0f; matrix.data[2] = 0.0f;
                matrix.data[6] = side.x; matrix.data[7] = side.y; matrix.data[8] = side.z;
                Glacier::vcross(&matrix.data[3], &matrix.data[0], &matrix.data[6]);
                SetCameraTransform(matrix, camera);
                break;
            }
            case eEventCamera_OrbitLeft:
            case eEventCamera_OrbitRight:
            {
                ZASSERT(entry.m_pGeom != nullptr);
                Glacier::ZVector3 lookAt = CenterPoint(entry.m_pGeom);
                lookAt.y += 50.0f;
                Glacier::ZVector3 camera = lookAt;
                if (entry.m_eType == eEventCamera_OrbitLeft)
                {
                    camera.x -= 35.0f;
                    camera.z += entry.m_fCurDist;
                }
                else
                {
                    camera.z -= entry.m_fCurDist;
                }
                AvoidCameraCollision(entry.m_pGeom, lookAt, camera, 0);
                SetCameraLookAt(camera, lookAt);
                break;
            }
            case eEventCamera_Follow:
            case eEventCamera_FollowCenter:
            {
                ZASSERT(entry.m_pGeom != nullptr);
                Glacier::ZVector3 lookAt = CenterPoint(entry.m_pGeom);
                Glacier::ZVector3 direction;
                CameraCalcRotVector(direction, entry.m_fAngleYaw, entry.m_fAnglePitch, 0.0f);
                Glacier::vsetlen(direction.Get(), entry.m_fCurDist);
                Glacier::ZVector3 camera = lookAt + direction;
                AvoidCameraCollision(entry.m_pGeom, lookAt, camera, 0);
                SetCameraLookAt(camera, lookAt);
                break;
            }
            case eEventCamera_Overlay:
            {
                ZASSERT(entry.m_pGeom != nullptr);
                Glacier::ZMat3x3 matrix;
                Glacier::ZVector3 position;
                if (entry.m_iBoneId != kNoCameraAnimBoneId && entry.m_pGeom->IsDerivedFrom<Glacier::ZLNKOBJ>())
                    static_cast<Glacier::ZLNKOBJ*>(entry.m_pGeom)->GetBoneMatPos(&matrix, &position, entry.m_iBoneId);
                else
                    entry.m_pGeom->GetRootTM(matrix, position);
                SetCameraTransform(matrix, position);
                break;
            }
            case eEventCamera_GeomTransform:
            {
                ZASSERT(entry.m_pGeom != nullptr);
                Glacier::ZMat3x3 matrix;
                Glacier::ZVector3 position;
                entry.m_pGeom->GetRootTM(matrix, position);
                SetCameraTransform(matrix, position);
                break;
            }
            case eEventCamera_LookBetween:
            {
                ZASSERT(entry.m_pGeom && entry.m_pGeom2);
                const Glacier::ZVector3 camera = CenterPoint(entry.m_pGeom);
                const Glacier::ZVector3 lookAt = CenterPoint(entry.m_pGeom2);
                SetCameraLookAt(camera, lookAt);
                break;
            }
            case eEventCamera_TimedFollow:
            {
                SEventCamEntry adjusted = entry;
                const float elapsed = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs
                    - static_cast<int32_t>(entry.m_fEventActivateTime * 1024.0f)) * 0.0009765625f;
                if (elapsed <= 1.0f || elapsed >= 2.0f)
                {
                    adjusted.m_fCurDist = 100.0f;
                    adjusted.m_fAnglePitch = 0.8f;
                    adjusted.m_fAngleYaw = 0.8f;
                }
                else
                {
                    adjusted.m_fCurDist = (elapsed - 1.0f) * 2.0f + 75.0f;
                    adjusted.m_fAnglePitch = 1.1f;
                    adjusted.m_fAngleYaw = 0.4f;
                }
                adjusted.m_eType = eEventCamera_Follow;
                ApplyStackEntry(adjusted);
                if (Glacier::g_pSysInterface->FrameTime.secs >= static_cast<int32_t>(entry.m_fEventDeactivateTime * 1024.0f))
                    PopEventById(entry.m_iId);
                break;
            }
            case eEventCamera_Descending:
            {
                Glacier::ZVector3 current = entry.m_vPosition;
                Glacier::ZVector3 target = CenterPoint(entry.m_pGeom);
                SetCameraLookAt(current, target);
                if (Glacier::g_pSysInterface->FrameTime.secs >= static_cast<int32_t>(entry.m_fEventDeactivateTime * 1024.0f)
                    || target.y - 75.0f <= entry.m_vPosition.y)
                    PopEventById(entry.m_iId);
                break;
            }
            case eEventCamera_Forward:
            {
                Glacier::ZVector3 position = CenterPoint(entry.m_pGeom);
                Glacier::ZMat3x3 root;
                Glacier::ZVector3 rootPosition;
                entry.m_pGeom->GetRootTM(root, rootPosition);
                Glacier::ZVector3 direction{-root.data[0], -root.data[1], -root.data[2]};
                Glacier::ZMat3x3 matrix;
                Glacier::createmat(matrix.data, direction.Get(), nullptr);
                Glacier::vsetlen(direction.Get(), 25.0f);
                position += direction;
                SetCameraTransform(matrix, position);
                if (Glacier::g_pSysInterface->FrameTime.secs > static_cast<int32_t>(entry.m_fEventDeactivateTime * 1024.0f))
                    PopEventById(entry.m_iId);
                break;
            }
        }
    }

    void ZHM3CameraEventCameraClass::ApplyPreparedStackEntry(SEventCamEntry& entry)
    {
        CameraCon &= ~0x8000000u;
        m_ePipAnimMode = entry.m_eViewPosition;
        if (m_pOverlayCamera)
            m_pOverlayCamera->m_eBorderType = entry.m_eViewPosition == eViewPosition_Horizontal
                ? ZHM3OverlayCameraClass::eBorder_Vertical : ZHM3OverlayCameraClass::eBorder_Horizontal;
        SetFOV(entry.m_fFov);
        m_bDebugShowPipRect = entry.m_bSecOverlay;
        if (entry.m_eType == eEventCamera_Forward)
            CameraCon |= 0x8000000u;
        ApplyStackEntry(entry);
        UpdatePipAnimation();
    }

    void ZHM3CameraEventCameraClass::CleanupPoppedEntry(const SEventCamEntry& entry)
    {
        if (entry.m_eType == eEventCamera_TwoActor)
            FOV = m_fFovBackup;
        else if (entry.m_eType == eEventCamera_Overlay)
        {
            RemoveAlwaysDrawGeom(m_pCameraAddAlwaysDrawGeom);
            m_pCameraAddAlwaysDrawGeom = nullptr;
        }
        else if (entry.m_eType == eEventCamera_Forward)
        {
            DebugDrawPipRect(-1.0f, 0.0f, 0.0f, 0.0f);
            m_bDebugShowPipRect = 0;
            FOV = m_fFovBackup;
            CameraCon &= ~0x8000000u;
        }
    }

    void ZHM3CameraEventCameraClass::DebugDrawPipRect(float x, float y, float width, float height)
    {
        if (!Glacier::g_pDrawDebugText || x < 0.0f)
            return;
        Glacier::g_pDrawDebugText->DrawRect(static_cast<uint32_t>(x), static_cast<int>(y),
            static_cast<int>(width - x), static_cast<int>(height - y), 0xFFFFFFFFu);
    }

    void ZHM3CameraEventCameraClass::HideAllEvents()
    {
        std::memset(m_ScissorRect, 0, sizeof(m_ScissorRect));
        Glacier::IDraw::Instance()->FindView(0)->SetOverrideScissor(m_ScissorRect);
        DeactivateCam();
        DisableClassCall(16);
        m_bEventCameraActive = 0;
        if (GameData().m_Hitman3 && m_pOverlayCamera)
        {
            m_pOverlayCamera->DeactivateCam();
            m_pOverlayCamera->DeactivateOverlay(m_pEventView);
        }
    }

    int32_t ZHM3CameraEventCameraClass::FindStackEntryById(int32_t id) const
    {
        for (int32_t i = 0; i < m_lStackSize; ++i)
            if (m_Stack[i].m_iId == id)
                return i;
        return -1;
    }

    int32_t ZHM3CameraEventCameraClass::PushStackEntry(const SEventCamEntry& entry, float priority)
    {
        ZASSERT(m_lStackSize != kEventStackCapacity);
        int32_t insert = 0;
        while (insert < m_lStackSize && m_fStackPrio[insert] >= priority)
            ++insert;
        for (int32_t i = m_lStackSize; i > insert; --i)
        {
            m_Stack[i] = m_Stack[i - 1];
            m_fStackPrio[i] = m_fStackPrio[i - 1];
        }
        m_Stack[insert] = entry;
        m_fStackPrio[insert] = priority;
        ++m_lStackSize;
        return insert;
    }

    void ZHM3CameraEventCameraClass::RemoveStackEntryAt(int32_t index)
    {
        for (int32_t i = index; i < m_lStackSize - 1; ++i)
        {
            m_Stack[i] = m_Stack[i + 1];
            m_fStackPrio[i] = m_fStackPrio[i + 1];
        }
        --m_lStackSize;
    }

    void ZHM3CameraEventCameraClass::RepushActiveEvent()
    {
        if (m_lStackSize)
        {
            SEventCamEntry entry = m_Stack[0];
            ApplyPreparedStackEntry(entry);
        }
    }

    void ZHM3CameraEventCameraClass::UpdatePipAnimation()
    {
        ZASSERT(GameData().m_Hitman3 != nullptr);
        const float elapsed = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs - m_lPipAnimStartTime) * 0.0009765625f;
        if (m_fPipAnimProgress >= 1.0f)
        {
            const float delay = elapsed - kPipAnimDuration;
            if (delay > kPipAnimDelay)
            {
                if (m_pOverlayCamera)
                    m_pOverlayCamera->SetOverlaySurfaceHidden(true);
                return;
            }
            float width = m_vPipRect[2] - m_vPipRect[0];
            float height = m_vPipRect[3] - m_vPipRect[1];
            const float fade = 1.0f - delay / kPipAnimDelay;
            if (m_ePipAnimMode == eViewPosition_Horizontal)
                height *= fade;
            else if (m_ePipAnimMode == eViewPosition_Vertical)
                width *= fade;
            if (m_pOverlayCamera)
            {
                m_pOverlayCamera->SetOverlaySurfaceHidden(false);
                m_pOverlayCamera->SetOverlaySurfaceSize(width, height);
            }
            return;
        }

        const float width = static_cast<float>(Glacier::g_pSysInterface->WindowFirst->GetSizeX());
        const float height = static_cast<float>(Glacier::g_pSysInterface->WindowFirst->GetSizeY());
        m_vPipRect[0] = 0.0f;
        m_vPipRect[1] = 0.0f;
        m_vPipRect[2] = width;
        m_vPipRect[3] = height;
        m_fPipAnimProgress = std::min(1.0f, elapsed / kPipAnimDuration);
        if (m_ePipAnimMode == eViewPosition_Horizontal)
        {
            const float start = width - width * 0.33333334f;
            m_vPipRect[0] = width - std::max(10.0f, m_fPipAnimProgress * (width - start));
        }
        else if (m_ePipAnimMode == eViewPosition_Vertical)
        {
            const float start = height - height * 0.33333334f;
            m_vPipRect[1] = height - std::max(10.0f, m_fPipAnimProgress * (height - start));
        }
        if (m_pOverlayCamera)
        {
            m_pOverlayCamera->SetOverlaySurfaceHidden(false);
            m_pOverlayCamera->SetOverlaySurfaceSize(width - m_vPipRect[0], height - m_vPipRect[1]);
        }
        ApplyPipViewport(m_vPipRect[0], m_vPipRect[1], m_vPipRect[2], m_vPipRect[3]);
        if (GameData().m_OSD)
        {
            if (m_bDebugShowPipRect)
                DebugDrawPipRect(m_bHidden ? -1.0f : m_vPipRect[0], m_vPipRect[1], m_vPipRect[2], m_vPipRect[3]);
            else
                DebugDrawPipRect(-1.0f, 0.0f, 0.0f, 0.0f);
        }
    }

    void ZHM3CameraEventCameraClass::PrepareStackEntry(SEventCamEntry& entry)
    {
        if (!m_lStackSize)
            m_lPipAnimStartTime = Glacier::g_pSysInterface->FrameTime.secs;
        entry.m_fFov = FOV * 57.295776f;
        m_fPipAnimProgress = 0.0f;
        m_bDebugShowPipRect = 0;
        entry.m_fEventActivateTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;
        Glacier::mreset(entry.m_mCamera.data);
        entry.m_vCamera.Reset();
        switch (entry.m_eType)
        {
            case eEventCamera_TwoActor:
                ZASSERT(entry.m_pGeom && entry.m_pGeom2);
                entry.m_fCurDist = 200.0f;
                entry.m_fAnglePitch = 1.75f;
                entry.m_fAngleYaw = 0.0f;
                if (entry.m_eViewPosition == eViewPosition_Default)
                    entry.m_eViewPosition = eViewPosition_Vertical;
                entry.m_fFov = 100.0f;
                break;
            case eEventCamera_Follow:
                entry.m_fAnglePitch = 1.75f;
                entry.m_fAngleYaw = 0.0f;
                [[fallthrough]];
            case eEventCamera_OrbitLeft:
            case eEventCamera_OrbitRight:
            case eEventCamera_GeomTransform:
            case eEventCamera_LookBetween:
            case eEventCamera_FollowCenter:
                entry.m_fCurDist = 150.0f;
                if (entry.m_eViewPosition == eViewPosition_Default)
                    entry.m_eViewPosition = eViewPosition_Horizontal;
                break;
            case eEventCamera_Overlay:
                AddAlwaysDrawGeom(entry.m_pGeom->m_baseGeom);
                if (entry.m_eViewPosition == eViewPosition_Default)
                    entry.m_eViewPosition = eViewPosition_Horizontal;
                break;
            case eEventCamera_TimedFollow:
                entry.m_fCurDist = 250.0f;
                entry.m_fEventDeactivateTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs + 4096) * 0.0009765625f;
                ZASSERT(entry.m_pGeom);
                if (entry.m_eViewPosition == eViewPosition_Default)
                    entry.m_eViewPosition = eViewPosition_Horizontal;
                break;
            case eEventCamera_Descending:
                if (entry.m_eViewPosition == eViewPosition_Default)
                    entry.m_eViewPosition = eViewPosition_Horizontal;
                ZASSERT(entry.m_pGeom && entry.m_pGeom->GetObjectId() == (entry.m_pGeom->GetObjectId() & Glacier::ZGEOM::m_Mask));
                entry.m_fEventDeactivateTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs + 10240) * 0.0009765625f;
                break;
            case eEventCamera_Forward:
                if (entry.m_eViewPosition == eViewPosition_Default)
                    entry.m_eViewPosition = eViewPosition_Horizontal;
                entry.m_fEventDeactivateTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs + 10240) * 0.0009765625f;
                ZASSERT(entry.m_pGeom && entry.m_pGeom->GetObjectId() == (entry.m_pGeom->GetObjectId() & Glacier::ZGEOM::m_Mask));
                entry.m_fFov = 25.0f;
                entry.m_bSecOverlay = true;
                break;
        }
        ApplyPreparedStackEntry(entry);
    }

    void ZHM3CameraEventCameraClass::GetOverlayCameraProperty(Glacier::ZGEOMREF& ref)
    {
        ref.m_Value = m_pOverlayCamera ? m_pOverlayCamera->GetRef() : 0;
    }

    void ZHM3CameraEventCameraClass::SetOverlayCameraProperty(const Glacier::ZGEOMREF& ref)
    {
        Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(ref.GetRef());
        ZASSERT(!pGeom || pGeom->IsDerivedFrom<ZHM3OverlayCameraClass>());
        m_pOverlayCamera = static_cast<ZHM3OverlayCameraClass*>(pGeom);
    }

#pragma region " --- RTTI --- "
    namespace cProperties
    {
        static Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF> OverlayCamera{
            .m_Node = {.m_Next = nullptr, .m_Name = "OverlayCamera", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZHM3CameraEventCameraClass::GetOverlayCameraProperty,
            .m_Set = &ZHM3CameraEventCameraClass::SetOverlayCameraProperty};
        static Glacier::RTP::ZDataProperty<int32_t> HiddenCounter{
            .m_Node = {.m_Next = OverlayCamera, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_lHiddenCounter)};
        static Glacier::RTP::ZDataProperty<float> PipProgress{
            .m_Node = {.m_Next = HiddenCounter, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_fPipAnimProgress)};
        static Glacier::RTP::ZDataProperty<float> PipBottom{
            .m_Node = {.m_Next = PipProgress, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_fPipBottom)};
        static Glacier::RTP::ZDataProperty<float> PipRight{
            .m_Node = {.m_Next = PipBottom, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_fPipRight)};
        static Glacier::RTP::ZDataProperty<float> PipTop{
            .m_Node = {.m_Next = PipRight, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_fPipTop)};
        static Glacier::RTP::ZDataProperty<float> PipLeft{
            .m_Node = {.m_Next = PipTop, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_fPipLeft)};
        static Glacier::RTP::ZDataProperty<float> LastStackPriority{
            .m_Node = {.m_Next = PipLeft, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_fLastStackPriority)};
        static Glacier::RTP::ZDataProperty<int32_t> EventDeactivateTime{
            .m_Node = {.m_Next = LastStackPriority, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_lEventDeactivateTime)};
        static Glacier::RTP::ZDataProperty<int32_t> PipStartTime{
            .m_Node = {.m_Next = EventDeactivateTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_lPipAnimStartTime)};
        static Glacier::RTP::ZDataProperty<int32_t> ViewportBottom{
            .m_Node = {.m_Next = PipStartTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_iViewportBottom)};
        static Glacier::RTP::ZDataProperty<int32_t> EventView{
            .m_Node = {.m_Next = ViewportBottom, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_lEventViewHandle)};
        static Glacier::RTP::ZDataProperty<int32_t> Active{
            .m_Node = {.m_Next = EventView, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_lEventCameraState)};
        // PC node 0x8157FC deliberately stores the unaligned serialized offset 0x1B9.
        static Glacier::RTP::ZDataProperty<float> RollByte1{
            .m_Node = {.m_Next = Active, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = reinterpret_cast<float*>(static_cast<uintptr_t>(0x1B9))};
        static Glacier::RTP::ZDataProperty<float> Roll{
            .m_Node = {.m_Next = RollByte1, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraEventCameraClass, m_fAngleRoll)};
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZHM3CameraEventCameraClass,
        ZHM3CameraClass,
        0x009B0E70,
        "ZHM3CameraEventCameraClass",
        0x005E86E0,
        cProperties::Roll,
        0x00815824,
        0x009B0E1C,
        0x009B0E20
    );
#pragma endregion
}
