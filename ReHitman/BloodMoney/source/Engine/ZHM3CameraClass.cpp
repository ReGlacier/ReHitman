#include <BloodMoney/Engine/ZHM3CameraClass.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/Draw/ZDrawSurface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>

#include <cstring>

namespace Hitman
{

    ZHM3CameraClass::ZHM3CameraClass(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZHM3CameraClassBase(psName, pBaseGeom)
    {
        // PC 0x5E1870 (initialization order preserved)
        m_pCameraControl = nullptr; //0x1A8
        m_pView = nullptr;          //0x1A4
        m_fFovBackup = 0.0f;        //0x1A0
        CameraCon |= 0x400000;
        if (std::strcmp(psName, "HM3EventCamera") != 0)
        {
            CameraCon |= 0x4000000;
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pMainCamera = this;
        }
    }

    ZHM3CameraClass::~ZHM3CameraClass() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3CameraClass::GetProperties() const
    {
        return Info;
    }

    uint32_t ZHM3CameraClass::GetObjectId() const
    {
        return m_Id;
    }

    void ZHM3CameraClass::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        // PC 0x5E1910
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZHM3CameraClass::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    void ZHM3CameraClass::CopyData(const Glacier::ZGEOM* Source)
    {
        // PC 0x5E1940 (same id-gated m_lGameDataLink copy as the base class)
        if ((m_Mask & Source->GetObjectId()) != m_Id)
            return;

        m_lGameDataLink = static_cast<const ZHM3CameraClassBase*>(Source)->m_lGameDataLink;
    }

    void ZHM3CameraClass::ClassInit2()
    {
        // PC 0x5E1BB0: base camera data, then the InitializeView virtual (slot 152).
        ZHM3CameraClassBase::ClassInit2();
        InitializeView();
    }

    void ZHM3CameraClass::InitializeView()
    {
        // PC 0x5E1990
        Glacier::ZRender* pWindow = Glacier::g_pSysInterface->WindowFirst;
        if (!pWindow)
            return;

        const float fWidth = static_cast<float>(pWindow->GetSizeX());
        const float fHeight = static_cast<float>(pWindow->GetSizeY());

        m_pView = pWindow->CreateView(0, Glacier::ZDrawSurface::SCREEN); // PC vtbl[32](0, 1)
        if (m_pView)
            m_pView->EnablePostfilter(); // PC view vtbl+16

        SetViewPort(0.0f, 0.0f, fWidth, fHeight);
        if (m_pView)
            m_pView->AddCamera(this); // PC view vtbl+32

        if (m_pCameraControl && m_pCameraControl->m_pSecondaryCamera)
        {
            if (m_pView)
                m_pView->AddCamera(m_pCameraControl->m_pSecondaryCamera); // PC view vtbl+32
        }

        // PC: the current event camera lives at g_pGameData + 0x6974 and gets its
        // PushEvent virtual (slot 153) invoked here.
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_pEventCamera)
            pGameData->m_pEventCamera->PushEvent();

        // PC: HUD view id 666 with the full-resolution rect.
        Glacier::IView* pHudView = pWindow->CreateView(666, Glacier::ZDrawSurface::SCREEN);
        if (pHudView)
        {
            const uint32_t aViewport[4] = {0u, 0u,
                static_cast<uint32_t>(Glacier::g_pSysInterface->m_lResolution[0]),
                static_cast<uint32_t>(Glacier::g_pSysInterface->m_lResolution[1])};
            pHudView->SetViewport(aViewport); // PC view vtbl+24
        }
    }

#pragma region " --- RTTI --- "
    // PC Info (0x8079B4) = {First = null, Super = &ZHM3CameraClassBase::Info, Name = null}:
    // this class declares no RTP properties of its own.
    DECLARE_GEOM_CLASS_IMPL(
        ZHM3CameraClass,          // ClassName
        ZHM3CameraClassBase,      // BaseClass
        0x009B0C48,               // OldClassInfoAddr
        "ZHM3CameraClass",        // FactoryName
        0x005E1780,               // FactoryAddr (documentation only; PC registrar sub_745530)
        nullptr,                  // FirstProperty
        0x008079B4,               // PropertiesAddr (ZHM3CameraClass::Info)
        0x009B0BEC,               // IdAddr
        0x009B0BF0                // MaskAddr
    );
#pragma endregion
}
