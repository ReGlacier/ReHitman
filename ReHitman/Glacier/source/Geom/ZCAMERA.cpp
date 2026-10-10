#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>


namespace Glacier
{

	ZCAMERA::ZCAMERA(const char* psName, ZBaseGeom* pBaseGeom)
	    : ZGEOM(psName, pBaseGeom)
	{
	    m_pCurrentRoom = g_pSysInterface->m_pEngineData->m_pRoot;
	    m_pCurrentRoomHint = nullptr;
	    m_rCameraRoot = 0;
	    m_lNrAlwaysDrawGeoms = 0;
	    CameraType = 0;
	    CameraCon = 0x20u;
	    CameraListPri = 0;
	    ScrSize.x = 0.0f;
	    ScrSize.y = 0.0f;
	    Pers = 1.0f;
	    FOV = 1.1693707f;
	    FOVFirstPerson = 0.52359879f;
	    m_TargetLen = 400.0f;
	    Near = 5.0f;
	    Far = 20000.0f;
	    BackCol = 0;
            m_uBorderColor = 0;
	    m_fFogNear = 0.0f;
	    m_fFogFar = 0.0f;
	    m_vScale.x = 1.0f;
	    m_vScale.y = 1.0f;
	    m_vScale.z = 1.0f;
	    m_fLightMultiplier = 1.0f;
	    m_fOldLightMultiplier = 1.0f;
	    m_viewport = Glacier::ZVector4(0.0f, 0.0f, 1.0f, 1.0f);
	    m_fViewAspect = 1.0f;
	    m_bWideScreen = false;
            m_SubWindow = nullptr;
	}

	ZCAMERA::~ZCAMERA() = default;

	int ZCAMERA::GetCameraCon() const
	{
	    return CameraCon;
	}

        // PC 0x4E3880.
        void ZCAMERA::GetBackColProperty(int32_t (&color)[3])
        {
            color[0] = static_cast<int32_t>((BackCol >> 16) & 0xFF);
            color[1] = static_cast<int32_t>((BackCol >> 8) & 0xFF);
            color[2] = static_cast<int32_t>(BackCol & 0xFF);
        }

        // PC 0x4E38A0.
        void ZCAMERA::SetBackColProperty(const int32_t (&color)[3])
        {
            BackCol = (static_cast<uint32_t>(color[0]) & 0xFF) << 16
                | (static_cast<uint32_t>(color[1]) & 0xFF) << 8
                | (static_cast<uint32_t>(color[2]) & 0xFF);
        }

        // PC 0x4E38D0 / 0x4E38F0. The RTP property stores degrees; the camera stores radians.
        void ZCAMERA::GetFOVProperty(float& fov)
        {
            fov = FOV * 57.295776f;
        }

        void ZCAMERA::SetFOVProperty(const float& fov)
        {
            FOV = fov * 0.017453292f;
        }

        void ZCAMERA::GetTargetSubWindow(int32_t& targetSubWindow)
        {
            targetSubWindow = 0;
            int32_t index = 1;
            for (ZRender* pRender = g_pSysInterface->WindowFirst; pRender; pRender = pRender->Nxt, ++index)
            {
                if (pRender == m_SubWindow)
                {
                    targetSubWindow = index;
                    return;
                }
            }
        }

        // PC 0x4E3910.
        void ZCAMERA::SetTargetSubWindow(const int32_t& targetSubWindow)
        {
            m_SubWindow = nullptr;
            if (targetSubWindow <= 0)
                return;

            m_SubWindow = g_pSysInterface->WindowFirst;
            for (int32_t index = 1; m_SubWindow && index < targetSubWindow; ++index)
                m_SubWindow = m_SubWindow->Nxt;
        }

        void ZCAMERA::GetWindowListPri(int32_t& windowListPri)
        {
            windowListPri = CameraListPri;
        }

        // PC 0x4E3960.
        void ZCAMERA::SetWindowListPri(const int32_t& windowListPri)
        {
            CameraListPri = windowListPri;
            if (m_SubWindow)
                m_SubWindow->SetCameraPrio(this, static_cast<float>(windowListPri));
        }

        void ZCAMERA::GetAspect(ZCamAspectParms& aspect)
        {
            if (CameraType != 4)
            {
                aspect = CAMERA_ASPECT_NORMAL;
            }
            else if (m_viewport.x != 0.0f)
            {
                aspect = CAMERA_ASPECT_FORCE_4_3;
            }
            else if (m_viewport.y > 0.15f)
            {
                aspect = CAMERA_ASPECT_PANAVISION;
            }
            else
            {
                aspect = CAMERA_ASPECT_WIDESCREEN;
            }
        }

        // PC 0x4E3990.
        void ZCAMERA::SetAspect(const ZCamAspectParms& aspect)
        {
            const bool wideScreen = g_pSysInterface->WindowFirst && g_pSysInterface->WindowFirst->m_bWideScreen;
            ZVector4 viewport(0.0f, 0.0f, 1.0f, 1.0f);

            switch (aspect)
            {
            case CAMERA_ASPECT_WIDESCREEN:
            {
                float margin = 0.125f;
                if (g_pSysInterface->m_bFullScreen && g_pSysInterface->m_lResolution[1] != 0)
                {
                    if (wideScreen)
                        margin = 0.01f;
                    margin *= 1.3333334f /
                        (static_cast<float>(g_pSysInterface->m_lResolution[0]) /
                         static_cast<float>(g_pSysInterface->m_lResolution[1]));
                }
                viewport.y = margin;
                viewport.w = 1.0f - margin * 2.0f;
                SetViewport(&viewport);
                CameraType = 4;
                break;
            }
            case CAMERA_ASPECT_PANAVISION:
            {
                const float margin = wideScreen ? 0.122f : 0.21600001f;
                viewport.y = margin;
                viewport.w = 1.0f - margin * 2.0f;
                SetViewport(&viewport);
                CameraType = 4;
                break;
            }
            case CAMERA_ASPECT_FORCE_4_3:
            {
                const float margin = wideScreen ? 0.125f : 0.0f;
                viewport.x = margin;
                viewport.z = 1.0f - margin * 2.0f;
                SetViewport(&viewport);
                break;
            }
            case CAMERA_ASPECT_NORMAL:
            default:
                break;
            }
        }

        // PC 0x4E3B30 / 0x4E3B50.
        void ZCAMERA::GetFogEnabled(bool& enabled)
        {
            enabled = (CameraCon & 0x80000) == 0;
        }

        void ZCAMERA::SetFogEnabled(const bool& enabled)
        {
            if (enabled)
                CameraCon &= ~0x80000;
            else
                CameraCon |= 0x80000;
        }

        // PC 0x4E3B80 / 0x4E3B90.
        void ZCAMERA::GetDisableGates(bool& disableGates)
        {
            disableGates = (CameraCon & 0x10000) != 0;
        }

        void ZCAMERA::SetDisableGates(const bool& disableGates)
        {
            if (disableGates)
                CameraCon |= 0x10000;
            else
                CameraCon &= ~0x10000;
        }

        void ZCAMERA::GetWinPos(float (&winPos)[4])
        {
            winPos[0] = m_viewport.x;
            winPos[1] = m_viewport.y;
            winPos[2] = m_viewport.z;
            winPos[3] = m_viewport.w;
        }

        // PC 0x4E3BC0.
        void ZCAMERA::SetWinPos(const float (&winPos)[4])
        {
            ZVector4 viewport;
            viewport.x = m_viewport.x * winPos[2] + m_viewport.z * winPos[0];
            viewport.y = m_viewport.y * winPos[3] + m_viewport.w * winPos[1];
            viewport.z = m_viewport.z * winPos[2];
            viewport.w = m_viewport.w * winPos[3];
            SetViewport(&viewport);
        }

	bool ZCAMERA::PostLoad(ISerializerStream& stream)
	{
	    if (Near < 1.0f)
	    {
	        Near = 1.0f;
	    }

	    if (m_SubWindow)
	    {
	        g_pSysInterface->m_pEngineData->m_pRoot->SetFogColor(BackCol);
	    }

	    return true;
	}

	void ZCAMERA::LoadSave(ISerializerStream& stream, bool bSaving)
	{
	    ZGEOM::LoadSave(stream, bSaving);

	    stream.Exchange("m_lNrActiveClipPlanes", m_ClipPlanes.m_lNrActiveClipPlanes);
	    stream.ExchangeArray("m_ActiveClipPlanes", m_ClipPlanes.m_ActiveClipPlanes, 13);
	    stream.ExchangeArray("m_ClipPlanes", m_ClipPlanes.m_ClipPlanes, 48);
	}

	const RTP::ZPropertyInfo& ZCAMERA::GetProperties() const
	{
	    return ZCAMERA::Info;
	}

	uint32_t ZCAMERA::GetObjectId() const
	{
	    return ZCAMERA::m_Id;
	}

	void ZCAMERA::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
	{
	    id = ZCAMERA::m_Id;
	    mask = ZCAMERA::m_Mask;
	}

	ZGEOMCLASSINFO* ZCAMERA::GetOldClassInfo() const
	{
	    return ZCAMERA::m_OldClassInfo;
	}

	void ZCAMERA::CalcCenSize()
	{
	    if (m_lGeomControl & 1)
	    {
	        const float fExtent = std::tanf(FOV * 0.5f) * m_TargetLen;

	        float fPosX = fExtent;
	        float fPosY = fExtent;
	        if (fExtent < 30.0f)
	        {
	            fPosX = 30.0f;
	        }
	        if (fExtent < 20.0f)
	        {
	            fPosY = 20.0f;
	        }

	        const ZVector3 vPos(fPosX, fPosY, m_TargetLen);
	        const ZVector3 vNeg(-fPosX, -fPosY, -56.0f);

	        const ZVector3 vCen = (vPos + vNeg) * 0.5f;
	        const ZVector3 vSize = vPos - vCen;

	        SetCen(vCen);
	        SetSize(vSize);
	        SetRadius(vSize.Length() + 1.0f);
	    }
	    else
	    {
	        SetCen(ZVector3(0.0f, 0.0f, 0.0f));
	        SetSize(ZVector3(0.0f, 0.0f, 0.0f));
	        SetRadius(0.0f);
	    }
	}

	void ZCAMERA::CopyData(const ZGEOM* Source)
	{
	    const auto* pSource = static_cast<const ZCAMERA*>(Source);

	    ZGEOM::CopyData(pSource);

	    m_viewport = pSource->m_viewport;
	    m_fViewAspect = pSource->m_fViewAspect;
	    FOV = pSource->FOV;
	    m_TargetLen = pSource->m_TargetLen;
	    BackCol = pSource->BackCol;
	    CameraType = pSource->CameraType;
	    m_rCameraRoot = pSource->m_rCameraRoot;
	    CameraListPri = pSource->CameraListPri;
	    CameraCon = pSource->CameraCon;
	    Near = pSource->Near;
	    Far = pSource->Far;
	    m_fFogNear = pSource->m_fFogNear;
	    m_fFogFar = pSource->m_fFogFar;
	}

	void ZCAMERA::SetNear(float fNear)
	{
	    if (fNear < 1.0f)
	    {
	        fNear = 1.0f;
	    }

	    if (Near != fNear)
	    {
	        Near = fNear;
	        CameraCon |= 2;
	    }
	}

	void ZCAMERA::SetFar(float fFar)
	{
	    if (Far != fFar)
	    {
	        Far = fFar;
	        CameraCon |= 2;
	    }
	}

	void ZCAMERA::SetBackColor(int lColor)
	{
	    BackCol = static_cast<unsigned int>(lColor);
	}

	void ZCAMERA::SetTargetLen(float fTargetLen)
	{
	    if (m_TargetLen != fTargetLen)
	    {
	        m_TargetLen = fTargetLen;
	        CameraCon |= 2;
	    }
	}

	void ZCAMERA::SetFOV(float fFOV)
	{
	    const float fRadians = fFOV * 0.017453292f;

	    if (FOV != fRadians)
	    {
	        FOV = fRadians;
	        CameraCon |= 2;
	    }
	}

	float ZCAMERA::GetFOV()
	{
	    return FOV * 57.29578f;
	}

	void ZCAMERA::SetFOVFirstPerson(float fFOVFirstPerson)
	{
	    if (fFOVFirstPerson > FOV)
	    {
	        ZASSERT(false);
	    }

	    const float fRadians = fFOVFirstPerson * 0.017453292f;

	    if (FOVFirstPerson != fRadians)
	    {
	        FOVFirstPerson = fRadians;
	        CameraCon |= 2;
	    }
	}

	float ZCAMERA::GetFOVFirstPerson()
	{
	    return FOVFirstPerson * 57.29578f;
	}

	void ZCAMERA::ViewUpdateBegin()
	{
	    // nullstub
	}

	void ZCAMERA::ViewUpdateEnd()
	{
	    // nullstub
	}

	void ZCAMERA::SetCamPrio(int)
	{
	    // nullstub
	}

	void ZCAMERA::Init(ZRender* pRender)
	{
	    ScrSize.x = static_cast<float>(pRender->GetSizeX());
	    ScrSize.y = static_cast<float>(pRender->GetSizeY());
	}

	void ZCAMERA::SetViewport(const ZVector4* pViewport)
	{
	    m_viewport.x = pViewport->x;
	    m_viewport.y = pViewport->y;
	    m_viewport.z = pViewport->z;
	    m_viewport.w = pViewport->w;

	    m_fViewAspect = pViewport->w / pViewport->z;
	}

	void ZCAMERA::GetViewport(ZVector4* pViewport)
	{
	    *pViewport = m_viewport;
	}

	void ZCAMERA::SetViewAspect(float fViewAspect)
	{
	    m_fViewAspect = fViewAspect;
	}

	float ZCAMERA::GetViewAspect()
	{
	    return m_fViewAspect;
	}

	ZGEOM* ZCAMERA::GetCameraRoot()
	{
	    ZROOM* pRoot = g_pSysInterface->m_pEngineData->m_pRoot;

	    if (!m_rCameraRoot)
	    {
	        return pRoot;
	    }

	    ZGEOM* pGeomRoot = ZGEOM::RefToPtr(m_rCameraRoot);
	    if (!pGeomRoot)
	    {
	        return pRoot;
	    }

	    return pGeomRoot;
	}

	void ZCAMERA::ActivateCam()
	{
	    if ((CameraCon & 0x20) == 0)
	    {
	        if (g_pSysInterface->WindowFirst)
	        {
	            g_pSysInterface->WindowFirst->ForceAllLeave();
	        }

	        CameraCon |= 0x20;
	    }
	}

	void ZCAMERA::DeactivateCam()
	{
	    if ((CameraCon & 0x20) != 0)
	    {
	        if (g_pSysInterface->WindowFirst)
	        {
	            g_pSysInterface->WindowFirst->ForceAllLeave();
	        }

	        CameraCon &= ~0x20;
	    }
	}

	bool ZCAMERA::IsActive()
	{
	    return (CameraCon & 0x20) == 0x20;
	}

	void ZCAMERA::AddAlwaysDrawGeom(const ZBaseGeom* pBaseGeom)
	{
	    for (int i = 0; i < m_lNrAlwaysDrawGeoms; ++i)
	    {
	        if (m_AlwaysDrawGeoms[i] == pBaseGeom)
	        {
	            return;
	        }
	    }

	    ZASSERT(m_lNrAlwaysDrawGeoms < 2);

	    m_AlwaysDrawGeoms[m_lNrAlwaysDrawGeoms] = const_cast<ZBaseGeom*>(pBaseGeom);
	    ++m_lNrAlwaysDrawGeoms;
	}

	bool ZCAMERA::RemoveAlwaysDrawGeom(const ZBaseGeom* pBaseGeom)
	{
	    for (int i = 0; i < m_lNrAlwaysDrawGeoms; ++i)
	    {
	        if (m_AlwaysDrawGeoms[i] == pBaseGeom)
	        {
	            --m_lNrAlwaysDrawGeoms;
	            m_AlwaysDrawGeoms[i] = m_AlwaysDrawGeoms[m_lNrAlwaysDrawGeoms];
	            return true;
	        }
	    }

	    return false;
	}

	void ZCAMERA::SetCamTarget(Vector3* pTarget, float fTargetLen)
	{
	    (void)fTargetLen;

	    ZMat3x3 mMat;
	    if (m_baseGeom->m_pParent)
	    {
	        mMat = m_baseGeom->m_pParent->m_mMat;
	    }
	    else
	    {
	        mMat.Reset();
	    }

	    // ZAxis is the normalized direction from the camera position to the target.
	    vsub(&mMat.data[0], pTarget->Get(), &m_baseGeom->m_vPos.x);

	    const float fDirLength = vlen(&mMat.data[0]);
	    if (fDirLength != 0.0f)
	    {
	        vscalar(&mMat.data[0], 1.0f / fDirLength);
	    }

	    // If the direction is (anti)parallel to the reference up axis, perturb it a bit.
	    if (fabsf(mMat.data[4] * mMat.data[1] + mMat.data[5] * mMat.data[2] + mMat.data[0] * mMat.data[3]) == 1.0f)
	    {
	        mMat.data[3] += 1.0f;
	    }

	    // XAxis = YAxis x ZAxis
	    vcross(&mMat.data[6], &mMat.data[3], &mMat.data[0]);

	    const float fRightLength = vlen(&mMat.data[6]);
	    if (fRightLength != 0.0f)
	    {
	        vscalar(&mMat.data[6], 1.0f / fRightLength);
	    }

	    // YAxis = ZAxis x XAxis
	    vcross(&mMat.data[3], &mMat.data[0], &mMat.data[6]);

	    SetMat(mMat);
	}

	void ZCAMERA::SetCam6ClipPlanes(float fFOV, float fNear, float fFar, int lScreenWidth, int lScreenHeight, float fScreenAspect)
	{
	    // PC 0x7FBE38 (g_fFirstPersonFOV in degrees) converted to radians.
	    const float fFirstPersonFOV = 67.5f * 0.017453292f;
	    if (FOVFirstPerson != fFirstPersonFOV)
	    {
	        FOVFirstPerson = fFirstPersonFOV;
	    }

	    const float fAspect = m_fViewAspect;

	    CameraCon &= ~2;
	    ScrSize.x = static_cast<float>(lScreenWidth);
	    ScrSize.y = static_cast<float>(lScreenHeight);

	    const float fRatio = static_cast<float>(lScreenHeight) * fScreenAspect / static_cast<float>(lScreenWidth);

	    float aPlanes[6][4] {};
	    ZRender* pWindow = g_pSysInterface->WindowFirst;
	    const bool bWideScreen = pWindow && pWindow->m_bWideScreen;

	    if (CameraCon & 1)
	    {
	        FOV = fFOV;

	        if (m_vScale.x == 1.0f)
	        {
	            m_vScale.x = 1.0f / (tanf(fFOV * 0.5f) * m_TargetLen * 4.0f);
	        }

	        m_vScale.y = m_vScale.x / fRatio;
	        Pers = 0.00012207031f;

	        const float fHalfX = 0.5f / m_vScale.x;
	        const float fHalfY = 0.5f / m_vScale.y;

	        aPlanes[0][0] = 0.0f;  aPlanes[0][1] = 0.0f; aPlanes[0][2] = 1.0f;   aPlanes[0][3] = -fNear;
	        aPlanes[1][0] = 0.0f;  aPlanes[1][1] = 0.0f; aPlanes[1][2] = -1.0f;  aPlanes[1][3] = fFar;
	        aPlanes[2][0] = -1.0f; aPlanes[2][1] = 0.0f; aPlanes[2][2] = 0.0f;   aPlanes[2][3] = fHalfX;
	        aPlanes[3][0] = 1.0f;  aPlanes[3][1] = 0.0f; aPlanes[3][2] = 0.0f;   aPlanes[3][3] = fHalfX;
	        aPlanes[4][0] = 0.0f;  aPlanes[4][1] = -1.0f; aPlanes[4][2] = 0.0f;  aPlanes[4][3] = fHalfY;
	        aPlanes[5][0] = 0.0f;  aPlanes[5][1] = 1.0f; aPlanes[5][2] = 0.0f;   aPlanes[5][3] = fHalfY;
	    }
	    else
	    {
	        m_vScale.x = 1.0f;
	        FOV = fFOV;
	        m_vScale.y = 1.0f / fRatio;

	        Pers = fFar / (tanf(fFOV * 0.5f) * fFar) * 0.5f;
	        const float fInvPers = 1.0f / Pers;
	        const float fHalfTangens = fInvPers * 0.5f;

	        // near / far
	        aPlanes[0][0] = 0.0f;  aPlanes[0][1] = 0.0f; aPlanes[0][2] = 1.0f;   aPlanes[0][3] = -fNear;
	        aPlanes[1][0] = 0.0f;  aPlanes[1][1] = 0.0f; aPlanes[1][2] = -1.0f;  aPlanes[1][3] = fFar;

	        // Side planes (through the camera origin), D = 0.
	        const ZVector3 vUp(0.0f, 1.0f, 0.0f);

	        ZVector3 vSideDir(-fHalfTangens, 0.0f, 1.0f);
	        if (bWideScreen)
	        {
	            vSideDir.x *= 1.3333334f;
	        }
	        vcross(&aPlanes[3][0], vUp, vSideDir);

	        vSideDir.x = fHalfTangens;
	        if (bWideScreen)
	        {
	            vSideDir.x *= 1.3333334f;
	        }
	        vcross(&aPlanes[2][0], vSideDir, vUp);

	        const float fVertical = (fInvPers / m_vScale.y) * fAspect * 0.5f;
	        const ZVector3 vXAxis(1.0f, 0.0f, 0.0f);

	        ZVector3 vVerticalDir(0.0f, fVertical, 1.0f);
	        vcross(&aPlanes[4][0], vXAxis, vVerticalDir);

	        vVerticalDir.y = -fVertical;
	        vcross(&aPlanes[5][0], vVerticalDir, vXAxis);
	    }

	    m_ClipPlanes.Init();
	    m_ClipPlanes.Add(&aPlanes[0][0], 0);
	    m_ClipPlanes.Add(&aPlanes[1][0], 1);
	    m_ClipPlanes.Add(&aPlanes[2][0], 2);
	    m_ClipPlanes.Add(&aPlanes[3][0], 3);
	    m_ClipPlanes.Add(&aPlanes[4][0], 4);
	    m_ClipPlanes.Add(&aPlanes[5][0], 5);

	    m_vScale.z = 1.0f;
	}

	void ZCAMERA::Proj2D(ZVector2* pScreenPos, const ZVector3* pViewPos)
	{
	    if (CameraCon & 1)
	    {
	        pScreenPos->x = m_vScale.x * pViewPos->x;
	        pScreenPos->y = -(m_vScale.y * pViewPos->y);
	    }
	    else
	    {
	        float fZ = pViewPos->z;
	        if (fZ < 0.001f)
	        {
	            fZ = 0.001f;
	        }

	        const float fFactor = Pers / fZ;
	        pScreenPos->x = fFactor * pViewPos->x;
	        pScreenPos->y = -(m_vScale.y * pViewPos->y * fFactor);
	    }
	}

	void ZCAMERA::Proj3D(ZVector3* pScreenPos, const ZVector3* pViewPos)
	{
	    if (CameraCon & 1)
	    {
	        pScreenPos->x = pViewPos->x / m_vScale.x;
	        pScreenPos->y = -(pViewPos->y / m_vScale.y);
	    }
	    else
	    {
	        const float fFactor = pScreenPos->z / Pers;
	        pScreenPos->x = pViewPos->x * fFactor;
	        pScreenPos->y = -(pViewPos->y / m_vScale.y * fFactor);
	    }
	}

	void ZCAMERA::Proj2D3D(ZVector3* pScreenPos, ZVector3* pViewDir)
	{
	    if (CameraCon & 1)
	    {
	        const float fX = pScreenPos->x / m_vScale.x;
	        const float fY = pScreenPos->y / m_vScale.y;

	        pScreenPos->z = 0.0f;
	        pScreenPos->x = fX;
	        pScreenPos->y = fY;

	        if (pViewDir)
	        {
	            pViewDir->x = 0.0f;
	            pViewDir->y = 0.0f;
	            pViewDir->z = 1.0f;
	        }
	    }
	    else
	    {
	        const float fInvPers = 1.0f / Pers;
	        const float fDirX = fInvPers * pScreenPos->x;
	        const float fDirY = pScreenPos->y / m_vScale.y * fInvPers;

	        pViewDir->x = fDirX;
	        pViewDir->y = fDirY;
	        pViewDir->z = 1.0f;

	        pScreenPos->x = 0.0f;
	        pScreenPos->y = 0.0f;
	        pScreenPos->z = 0.0f;
	    }
	}

	void ZCAMERA::SetCameraRoot(unsigned int lRootRef)
	{
	    m_rCameraRoot = lRootRef;
	}

	void ZCAMERA::SetCameraListPrio(float fPrio)
	{
	    CameraListPri = static_cast<int>(fPrio);

	    for (ZRender* pWindow = g_pSysInterface->WindowFirst; pWindow; pWindow = pWindow->Nxt)
	    {
	        if (pWindow->ChkCamera(this))
	        {
	            pWindow->SetCameraPrio(this, fPrio);
	        }
	    }
	}

	void ZCAMERA::SetCurrentRoomHint(ZROOM* pRoom)
	{
	    m_pCurrentRoomHint = pRoom;
	}

	ZROOM* ZCAMERA::GetCurrentRoomHint()
	{
	    return m_pCurrentRoomHint;
	}

	bool ZCAMERA::GetScreenSelect(SScreenSelect* pScreenSelect, bool bUseColi, unsigned int lGeomControlMask, float fSelectDistance)
	{
	    (void)bUseColi;

	    ZROOM* pRoot = g_pSysInterface->m_pEngineData->m_pRoot;
	    if (!pRoot)
	    {
	        return false;
	    }

	    COLI coli;

	    coli.lp = ZVector3(0.0f, 0.0f, fSelectDistance + Near);
	    GetRootPoint(coli.lp);

	    coli.ln = ZVector3(0.0f, 0.0f, Far);
	    GetRootVect(coli.ln);

	    if (pRoot->ChkLineColi(&coli, eGlobalTreeType::GT_StdObjs, static_cast<int32_t>(lGeomControlMask), -1, true, true))
	    {
	        ZASSERT(ZGeomBuffer::m_Instance);
	        if (ZGeomBuffer::m_Instance->GeomRefToBasePtr(coli.ColiRef))
	        {
	            pScreenSelect->p0 = coli.cp;
	            pScreenSelect->rGeom = coli.ColiRef;
	            return true;
	        }
	    }

	    // No (valid) hit: still report the point at the far end of the select ray.
	    vadd(pScreenSelect->p0, coli.lp, coli.ln);
	    return false;
	}

	void ZCAMERA::SetWideScreen(bool bWideScreen)
	{
	    m_bWideScreen = bWideScreen;

	    if (bWideScreen)
	    {
	        FOV = 1.4137168f;
	    }
	    else
	    {
	        FOV = 1.1693707f;
	    }
	}

	void ZCAMERA::FindCurrentRoom(ZROOM** pRooms, unsigned int searchLimit)
	{
	    if (searchLimit == 1)
	    {
	        m_pCurrentRoom = pRooms[0];
	        return;
	    }

	    if (ZROOM* pRoomHint = GetCurrentRoomHint())
	    {
	        for (unsigned int i = 0; i < searchLimit; ++i)
	        {
	            if (pRooms[i] == pRoomHint)
	            {
	                m_pCurrentRoom = pRoomHint;
	                return;
	            }
	        }
	    }

	    if (m_pCurrentRoom)
	    {
	        for (unsigned int i = 0; i < searchLimit; ++i)
	        {
	            if (pRooms[i] == m_pCurrentRoom)
	            {
	                return;
	            }
	        }
	    }

	    if (searchLimit)
	    {
	        m_pCurrentRoom = pRooms[0];
	    }
	}


#	pragma region " --- RTTI --- "
	namespace cProperties
	{
        static ZEnumEntry AspectEntries[]{
            {nullptr, CAMERA_ASPECT_NORMAL, "CAMERA_ASPECT_NORMAL"},
            {&AspectEntries[0], CAMERA_ASPECT_WIDESCREEN, "CAMERA_ASPECT_WIDESCREEN"},
            {&AspectEntries[1], CAMERA_ASPECT_PANAVISION, "CAMERA_ASPECT_PANAVISION"},
            {&AspectEntries[2], CAMERA_ASPECT_FORCE_4_3, "CAMERA_ASPECT_FORCE_4_3"}};
        static ZEnumInfo AspectInfo{&AspectEntries[3], "ZCamAspectParms", sizeof(ZCamAspectParms)};
        static RTP::tVirtualTable<RTP::ZVirtualEnumProperty<ZCamAspectParms>> AspectTable{
            RTP::LoadVirtualEnumProperty<ZCamAspectParms>,
            RTP::SaveVirtualEnumProperty<ZCamAspectParms>};

        static RTP::ZDataProperty<bool> WideScreen{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_bWideScreen", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_bWideScreen)};
        static RTP::ZDataProperty<ZROOM*> CurrentRoomHint{
            .m_Node = {.m_Next = WideScreen, .m_Name = "m_pCurrentRoomHint", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZROOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_pCurrentRoomHint)};
        static RTP::ZDataProperty<float> OldLightMultiplier{
            .m_Node = {.m_Next = CurrentRoomHint, .m_Name = "m_fOldLightMultiplier", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_fOldLightMultiplier)};
        static RTP::ZDataProperty<float> LightMultiplier{
            .m_Node = {.m_Next = OldLightMultiplier, .m_Name = "m_fLightMultiplier", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_fLightMultiplier)};
        static RTP::ZDataProperty<float> ViewAspect{
            .m_Node = {.m_Next = LightMultiplier, .m_Name = "m_fViewAspect", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_fViewAspect)};
        static RTP::ZDataProperty<float[4]> Viewport{
            .m_Node = {.m_Next = ViewAspect, .m_Name = "m_fViewport", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_4,
            .m_Offset = reinterpret_cast<float(*)[4]>(CLASS_PROPERTY(ZCAMERA, m_viewport))};

        static RTP::ZVirtualProperty<int32_t[3]> BackColor{
            .m_Node = {.m_Next = Viewport, .m_Name = "BackColor", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_int_3,
            .m_Get = &ZCAMERA::GetBackColProperty,
            .m_Set = &ZCAMERA::SetBackColProperty};
        static RTP::ZVirtualProperty<int32_t> WindowListPrio{
            .m_Node = {.m_Next = BackColor, .m_Name = "WindowListPrio", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_int,
            .m_Get = &ZCAMERA::GetWindowListPri,
            .m_Set = &ZCAMERA::SetWindowListPri};
        static RTP::ZVirtualProperty<int32_t> TargetSubWindow{
            .m_Node = {.m_Next = WindowListPrio, .m_Name = "TargetSubWindow", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_int,
            .m_Get = &ZCAMERA::GetTargetSubWindow,
            .m_Set = &ZCAMERA::SetTargetSubWindow};
        static RTP::ZVirtualProperty<float[4]> WinPos{
            .m_Node = {.m_Next = TargetSubWindow, .m_Name = "WinPos", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float_4,
            .m_Get = &ZCAMERA::GetWinPos,
            .m_Set = &ZCAMERA::SetWinPos};
        static RTP::ZVirtualProperty<float> FOVProperty{
            .m_Node = {.m_Next = WinPos, .m_Name = "FOV", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZCAMERA::GetFOVProperty,
            .m_Set = &ZCAMERA::SetFOVProperty};
        static RTP::ZVirtualProperty<bool> FogEnabled{
            .m_Node = {.m_Next = FOVProperty, .m_Name = "FogEnabled", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZCAMERA::GetFogEnabled,
            .m_Set = &ZCAMERA::SetFogEnabled};
        static RTP::ZVirtualProperty<bool> DisableGates{
            .m_Node = {.m_Next = FogEnabled, .m_Name = "DisableGates", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZCAMERA::GetDisableGates,
            .m_Set = &ZCAMERA::SetDisableGates};
        static RTP::ZVirtualEnumProperty<ZCamAspectParms> AspectType{
            .m_Node = {.m_Next = DisableGates, .m_Name = "AspectType", .m_Filter = 1},
            .m_VirtualTable = &AspectTable,
            .m_Get = &ZCAMERA::GetAspect,
            .m_Set = &ZCAMERA::SetAspect,
            .m_Info = &AspectInfo};

        static RTP::ZDataProperty<ZGEOMREF> CameraRoot{
            .m_Node = {.m_Next = AspectType, .m_Name = "m_rCameraRoot", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZCAMERA, m_rCameraRoot))};
        static RTP::ZDataProperty<ZROOM*> CurrentRoom{
            .m_Node = {.m_Next = CameraRoot, .m_Name = "m_pCurrentRoom", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZROOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_pCurrentRoom)};
        static RTP::ZDataProperty<float> FogFar{
            .m_Node = {.m_Next = CurrentRoom, .m_Name = "m_fFogFar", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_fFogFar)};
        static RTP::ZDataProperty<float> FogNear{
            .m_Node = {.m_Next = FogFar, .m_Name = "m_fFogNear", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_fFogNear)};
        static RTP::ZDataProperty<uint32_t> BorderColor{
            .m_Node = {.m_Next = FogNear, .m_Name = "m_uBorderColor", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_uBorderColor)};
        static RTP::ZDataProperty<uint32_t> BackgroundColor{
            .m_Node = {.m_Next = BorderColor, .m_Name = "BackCol", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, BackCol)};
        static RTP::ZDataProperty<float> FarPlane{
            .m_Node = {.m_Next = BackgroundColor, .m_Name = "Far", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, Far)};
        static RTP::ZDataProperty<float> NearPlane{
            .m_Node = {.m_Next = FarPlane, .m_Name = "Near", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, Near)};
        static RTP::ZDataProperty<float> TargetLen{
            .m_Node = {.m_Next = NearPlane, .m_Name = "m_TargetLen", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_TargetLen)};
        static RTP::ZDataProperty<float> FirstPersonFOV{
            .m_Node = {.m_Next = TargetLen, .m_Name = "FOVFirstPerson", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, FOVFirstPerson)};
        static RTP::ZDataProperty<float> Perspective{
            .m_Node = {.m_Next = FirstPersonFOV, .m_Name = "Pers", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, Pers)};
        static RTP::ZDataProperty<float[2]> ScreenSize{
            .m_Node = {.m_Next = Perspective, .m_Name = "ScrSize", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_2,
            .m_Offset = reinterpret_cast<float(*)[2]>(CLASS_PROPERTY(ZCAMERA, ScrSize))};
        static RTP::ZDataProperty<int32_t> CameraListPriority{
            .m_Node = {.m_Next = ScreenSize, .m_Name = "CameraListPri", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, CameraListPri)};
        static RTP::ZDataProperty<int32_t> CameraControl{
            .m_Node = {.m_Next = CameraListPriority, .m_Name = "CameraCon", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, CameraCon)};
        static RTP::ZDataProperty<float[3]> Scale{
            .m_Node = {.m_Next = CameraControl, .m_Name = "m_vScale", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZCAMERA, m_vScale))};
        static RTP::ZDataProperty<int32_t> Type{
            .m_Node = {.m_Next = Scale, .m_Name = "CameraType", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, CameraType)};
        static RTP::ZDataProperty<int32_t> AlwaysDrawCount{
            .m_Node = {.m_Next = Type, .m_Name = "m_lNrAlwaysDrawGeoms", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_lNrAlwaysDrawGeoms)};
        static RTP::ZDataProperty<ZBaseGeom*[2]> AlwaysDrawGeoms{
            .m_Node = {.m_Next = AlwaysDrawCount, .m_Name = "m_AlwaysDrawGeoms", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZBaseGeom_ptr_2,
            .m_Offset = CLASS_PROPERTY(ZCAMERA, m_AlwaysDrawGeoms)};
	}

	DECLARE_GEOM_CLASS_IMPL(
	    ZCAMERA, ZGEOM, 0x00972808, "ZCAMERA", 0x00769CEC,
	    cProperties::AlwaysDrawGeoms,
	    0x0080799C, 0x009727B8, 0x009727BC
	);
#	pragma endregion
}
