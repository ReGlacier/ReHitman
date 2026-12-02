#include <BloodMoney/Engine/ZHM3OverlayCameraClass.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3Camera1stPerson.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Engine/ZHM3ScopeNumberDisplay.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        ZHM3GameData& OverlayGameData()
        {
            return *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        }

        ZHM3Camera& PlayerCamera()
        {
            return *OverlayGameData().m_Hitman3->m_pCameraControl;
        }
    }

    ZHM3OverlayCameraClass::ZHM3OverlayCameraClass(const char* name, Glacier::ZBaseGeom* baseGeom)
        : ZCAMERA(name, baseGeom)
        , m_bUseEaseIn(false)
        , m_fOverlayDistance(-495.0f)
        , m_fOverlayEaseInDistance(0.0f)
        , m_fOverlayBumpDistance(0.0f)
        , m_pSniperOverlay(nullptr)
        , m_pKeyholeOverlay(nullptr)
        , m_pBinocularOverlay(nullptr)
        , m_pClosetOverlay(nullptr)
        , m_ViewSize{}
        , m_pBorderSeparator(nullptr)
        , m_pBorderTopLeft(nullptr)
        , m_pBorderBottomRight(nullptr)
        , m_eBorderType(eBorder_Horizontal)
        , m_eOverlayType(eOverlay_None)
        , m_pSniperShutter(nullptr)
        , m_bZoomShutterActive(false)
        , m_iChangeFOVStatus(0)
    {
        // PC's geometry allocator zeroes fields not explicitly initialized by this constructor.
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        m_msgGetFrameNr = engine->RegisterZMsg("MSG_GetMatPosFrameNr", 0, __FILE__, __LINE__);
        m_msgActivate = engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        const Glacier::ZVector4 viewport(0.0f, 0.0f, 1.0f, 1.0f);
        ZCAMERA::SetViewport(&viewport);
    }

    ZHM3OverlayCameraClass::~ZHM3OverlayCameraClass() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3OverlayCameraClass::GetProperties() const { return Info; }
    uint32_t ZHM3OverlayCameraClass::GetObjectId() const { return m_Id; }
    void ZHM3OverlayCameraClass::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    Glacier::ZGEOMCLASSINFO* ZHM3OverlayCameraClass::GetOldClassInfo() const { return m_OldClassInfo; }

    bool ZHM3OverlayCameraClass::PostLoad(Glacier::ISerializerStream& stream)
    {
        ZCAMERA::PostLoad(stream);
        const Glacier::ZVector4 viewport(0.0f, 0.0f, 1.0f, 1.0f);
        SetViewport(&viewport);
        m_lGeomControl |= 5u;
        CameraType = 5;
        return true;
    }

    void ZHM3OverlayCameraClass::ClassInit()
    {
        EnableClassCall(16);
        CameraCon |= 0x290000u;
    }

    bool ZHM3OverlayCameraClass::Save(ZSaveGame*) { return true; }
    bool ZHM3OverlayCameraClass::Load(ZLoadGame*) { return true; }

    void ZHM3OverlayCameraClass::CopyData(const Glacier::ZGEOM* source)
    {
        ZCAMERA::CopyData(source);
        const auto* overlay = static_cast<const ZHM3OverlayCameraClass*>(source);
        m_pSniperOverlay = overlay->m_pSniperOverlay;
        m_pKeyholeOverlay = overlay->m_pKeyholeOverlay;
        m_pBinocularOverlay = overlay->m_pBinocularOverlay;
        m_pClosetOverlay = overlay->m_pClosetOverlay;
        m_pEventCameraOverlay = overlay->m_pEventCameraOverlay;
        m_pShutter = overlay->m_pShutter;
    }

    void ZHM3OverlayCameraClass::ActivateOverlay(EOverlayType overlay, Glacier::IView* view)
    {
        m_fOverlayDistance = -495.0f;
        m_fOverlayBumpDistance = 0.0f;
        m_fOverlayEaseInDistance = 0.0f;
        m_eOverlayType = overlay;
        m_bUseEaseIn = false;
        switch (overlay)
        {
        case eOverlay_Sniper:
        {
            if (!m_pActiveOverlay)
                m_pActiveOverlay = m_pSniperOverlay;
            int useCenter = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("USECENTER", &useCenter);
            if (useCenter)
                m_fOverlayEaseInDistance = 25.0f;
            else
                m_bUseEaseIn = true;
            break;
        }
        case eOverlay_Binocular: m_pActiveOverlay = m_pBinocularOverlay; break;
        case eOverlay_Keyhole: m_pActiveOverlay = m_pKeyholeOverlay; break;
        case eOverlay_Closet: m_pActiveOverlay = m_pClosetOverlay; break;
        case eOverlay_EventCamera: m_pActiveOverlay = m_pEventCameraOverlay; break;
        default: m_pActiveOverlay = m_pSniperOverlay; break;
        }
        SetCameraRoot(m_pActiveOverlay ? m_pActiveOverlay->GetRef() : 0);
        if (m_pActiveOverlay)
        {
            m_pShutter = static_cast<Glacier::ZGROUP*>(m_pActiveOverlay->FindGeom("shutter", nullptr));
            if (!m_pShutter)
                m_pShutter = static_cast<Glacier::ZGROUP*>(m_pActiveOverlay->FindGeom("frame_shutter", nullptr));
            auto* distance = Glacier::geom_cast<ZHM3ScopeNumberDisplay>(m_pActiveOverlay->FindGeom("DISTANCE", nullptr));
            if (distance)
            {
                m_pDistanceDigitsGroup = distance;
                AddAlwaysDrawGeom(distance->BaseGeom());
            }
            auto* zoom = Glacier::geom_cast<ZHM3ScopeNumberDisplay>(m_pActiveOverlay->FindGeom("ZOOM", nullptr));
            if (zoom && overlay == eOverlay_Binocular)
            {
                sSuitcaseItem item;
                if (OverlayGameData().m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3Binoculars, item))
                {
                    if (item.m_lUpgradeMask & 2u)
                    {
                        zoom->MakeActive();
                        m_pZoomDigitsGroup = zoom;
                        AddAlwaysDrawGeom(zoom->BaseGeom());
                    }
                    else
                    {
                        zoom->MakeInactive();
                        m_pZoomDigitsGroup = nullptr;
                    }
                }
            }
            m_pRotateGroup = static_cast<Glacier::ZGROUP*>(m_pActiveOverlay->FindGeom("Hilights_01", nullptr));
            m_pBorderSeparator = static_cast<Glacier::ZWINPIC*>(m_pActiveOverlay->FindGeom("Border_Seperator", nullptr));
            m_pBorderTopLeft = static_cast<Glacier::ZWINPIC*>(m_pActiveOverlay->FindGeom("Border_TopLeft", nullptr));
            m_pBorderBottomRight = static_cast<Glacier::ZWINPIC*>(m_pActiveOverlay->FindGeom("Border_BottomRight", nullptr));
            if (m_pBorderTopLeft)
                m_pBorderTopLeft->Hide(true);
            if (m_pBorderBottomRight)
                m_pBorderBottomRight->Hide(true);
        }
        else
        {
            m_pShutter = nullptr;
            m_pDistanceDigitsGroup = nullptr;
            m_pZoomDigitsGroup = nullptr;
            m_pRotateGroup = nullptr;
            m_pBorderSeparator = nullptr;
        }
        if (!view)
            Glacier::g_pSysInterface->WindowFirst->AddCamera(this, 0, 1000.0f);
    }

    void ZHM3OverlayCameraClass::DeactivateOverlay(Glacier::IView* view)
    {
        if (m_pDistanceDigitsGroup)
        {
            RemoveAlwaysDrawGeom(m_pDistanceDigitsGroup->BaseGeom());
            m_pDistanceDigitsGroup = nullptr;
        }
        if (m_pZoomDigitsGroup)
        {
            RemoveAlwaysDrawGeom(m_pZoomDigitsGroup->BaseGeom());
            m_pZoomDigitsGroup = nullptr;
        }
        m_pActiveOverlay = nullptr;
        if (!view)
            Glacier::g_pSysInterface->WindowFirst->RemoveCamera(this, 0);
        m_eOverlayType = eOverlay_None;
    }

    void ZHM3OverlayCameraClass::SetViewSize(float x1, float y1, float x2, float y2)
    {
        m_ViewSize[0] = static_cast<uint32_t>(static_cast<uint64_t>(x1));
        m_ViewSize[1] = static_cast<uint32_t>(static_cast<uint64_t>(y1));
        m_ViewSize[2] = static_cast<uint32_t>(static_cast<uint64_t>(x2));
        m_ViewSize[3] = static_cast<uint32_t>(static_cast<uint64_t>(y2));
        UpdateSeparator();
    }

    void ZHM3OverlayCameraClass::UpdateSeparator()
    {
        if (!m_pBorderSeparator)
            return;
        const double width = static_cast<double>(m_ViewSize[2] - m_ViewSize[0]);
        const float height = static_cast<float>(m_ViewSize[3] - m_ViewSize[1]);
        Glacier::ZVector2 scale;
        if (m_eBorderType == eBorder_Horizontal)
        {
            scale.x = static_cast<float>(width / m_pBorderSeparator->m_iOriginalSizeX);
            scale.y = static_cast<float>(static_cast<double>(0.05f) / m_pBorderSeparator->m_iOriginalSizeY * height);
        }
        else
        {
            ZASSERT(m_eBorderType == eBorder_Vertical);
            scale.x = static_cast<float>(static_cast<double>(0.05f) / m_pBorderSeparator->m_iOriginalSizeX * width);
            scale.y = static_cast<float>(static_cast<double>(height) / m_pBorderSeparator->m_iOriginalSizeY);
        }
        m_pBorderSeparator->SetScale(scale, false);
        m_pBorderSeparator->SetPos(0.0f, 0.0f, 0.0f);
        m_pBorderSeparator->SetModified(true);
    }

    void ZHM3OverlayCameraClass::SetOverlaySurfaceSize(float width, float height)
    {
        if (!m_pBorderTopLeft)
            return;
        m_pBorderTopLeft->SetScale({
            static_cast<float>(static_cast<double>(width) / m_pBorderTopLeft->m_iOriginalSizeX),
            static_cast<float>(static_cast<double>(height) / m_pBorderTopLeft->m_iOriginalSizeY)}, false);
        m_pBorderTopLeft->SetModified(true);
    }

    void ZHM3OverlayCameraClass::SetOverlaySurfaceHidden(bool hidden)
    {
        if (m_pBorderTopLeft && ((m_pBorderTopLeft->BaseGeom()->Control() & 0x800u) != 0) != hidden)
            m_pBorderTopLeft->Hide(hidden);
    }

    void ZHM3OverlayCameraClass::StartZoomShutter()
    {
        if (!m_pShutter)
            return;
        SendCommand(m_pShutter, m_msgActivate, nullptr);
        m_bZoomShutterActive = true;
        m_iChangeFOVStatus = 0;
    }

    void ZHM3OverlayCameraClass::UpdateShutter()
    {
        if (!m_bZoomShutterActive)
            return;
        float frame;
        SendCommand(m_pShutter->GetRef(), m_msgGetFrameNr, &frame);
        if (frame >= 5.0f && m_iChangeFOVStatus < 2)
            ++m_iChangeFOVStatus;
        if (frame < 0.0f)
            m_bZoomShutterActive = false;
    }

    void ZHM3OverlayCameraClass::UpdateEaseIn()
    {
        if (!m_bUseEaseIn)
            return;
        if (m_fOverlayEaseInDistance < 25.0001220703125f)
        {
            const double distance = Glacier::g_pSysInterface->DeltaFrameTime * 100.0 + m_fOverlayEaseInDistance;
            m_fOverlayEaseInDistance = static_cast<float>(distance);
            if (distance > 25.0)
                m_fOverlayEaseInDistance = 25.0f;
        }
        else
            m_bUseEaseIn = false;
    }

    void ZHM3OverlayCameraClass::AddOverlayBump(float distance)
    {
        m_fOverlayBumpDistance = distance >= 0.0001220703125f ? distance : 200.0f;
    }

    void ZHM3OverlayCameraClass::CalcObservationTransform(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        auto* camera = PlayerCamera().m_pActiveSubCamera;
        ZASSERT(camera);
        const double distance = std::fabs(m_fOverlayDistance);
        const double yaw = camera->m_fAngleYaw;
        const double pitch = yaw < 0.0 ? -static_cast<double>(camera->m_fAnglePitch) : camera->m_fAnglePitch;
        const double sine = std::sin(yaw);
        position.x = static_cast<float>(std::cos(pitch) * sine * distance);
        position.y = static_cast<float>(std::sin(pitch) * sine * distance);
        position.z = static_cast<float>(-std::fabs(distance * std::cos(yaw)));
        Glacier::ZVector3 direction(-position.x, -position.y, -position.z);
        Glacier::vnorm(direction.Get());
        Glacier::createmat(matrix.data, direction.Get(), nullptr);
    }

    void ZHM3OverlayCameraClass::UpdateHighlightRotation()
    {
        if (!m_pRotateGroup)
            return;
        Glacier::ZMat3x3 root;
        Glacier::mreset(root.data);
        auto* parent = m_pRotateGroup->BaseGeom()->ParentGroup();
        auto* camera = PlayerCamera().GetGeom();
        ZASSERT(camera);
        camera->BaseGeom()->GetRootMat(root);
        parent->BaseGeom()->GetRootMat(root);
        const Glacier::ZVector3 direction(-(root.data[6] * root.data[4]), root.data[8] / root.data[4], 0.0f);
        const Glacier::ZVector3 up(0.0f, 0.0f, 1.0f);
        Glacier::ZMat3x3 matrix;
        Glacier::createmat(matrix.data, direction.Get(), up.Get());
        parent->BaseGeom()->GetLocalMat(matrix);
        m_pRotateGroup->SetMat(matrix);
        m_pRotateGroup->SetMoving(true);
    }

    void ZHM3OverlayCameraClass::UpdateDigits()
    {
        if (m_pDistanceDigitsGroup)
        {
            auto* camera = static_cast<Glacier::ZCAMERA*>(PlayerCamera().GetGeom());
            ZASSERT(camera);
            float distance = 999.90002f;
            auto* player = OverlayGameData().m_Hitman3->BaseGeom();
            player->SetControl(0, 2);
            Glacier::SScreenSelect selection;
            if (camera && camera->GetScreenSelect(&selection, false, 18, 25.0f))
            {
                Glacier::ZVector3 origin(0.0f, 0.0f, 0.0f);
                camera->GetRootPoint(origin);
                const double x = selection.p0.x - origin.x;
                const double y = selection.p0.y - origin.y;
                const double z = selection.p0.z - origin.z;
                distance = static_cast<float>(std::sqrt(x * x + y * y + z * z) * 0.0099999998f);
            }
            player->SetControl(2, 0);
            m_pDistanceDigitsGroup->SetNumber(distance);
        }
        if (m_pZoomDigitsGroup)
        {
            auto* camera = PlayerCamera().m_pActiveSubCamera;
            if (camera)
                m_pZoomDigitsGroup->SetNumber(static_cast<ZHM3Camera1stPerson*>(camera)->GetQuality() * 10.0f);
        }
    }

    void ZHM3OverlayCameraClass::ClassFrameUpdate()
    {
        if (!m_pActiveOverlay)
            return;
        UpdateEaseIn();
        if (m_fOverlayBumpDistance >= 0.0001220703125f)
            m_fOverlayBumpDistance = static_cast<float>(m_fOverlayBumpDistance - Glacier::g_pSysInterface->DeltaFrameTime * 1600.0);
        else
            m_fOverlayBumpDistance = 0.0f;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        if ((m_pActiveOverlay && m_pActiveOverlay == m_pKeyholeOverlay) || m_pActiveOverlay == m_pClosetOverlay)
            CalcObservationTransform(matrix, position);
        else
        {
            const Glacier::ZVector3 forward(0.0f, 0.0f, 1.0f);
            Glacier::createmat(matrix.data, forward.Get(), nullptr);
            position = {0.0f, 0.0f, static_cast<float>(static_cast<double>(m_fOverlayEaseInDistance) + m_fOverlayDistance + m_fOverlayBumpDistance)};
        }
        SetRootTM(matrix, position);
        if (m_pActiveOverlay)
        {
            const Glacier::ZVector3 forward(0.0f, 0.0f, 1.0f);
            Glacier::createmat(matrix.data, forward.Get(), nullptr);
            m_pActiveOverlay->SetMatPos(matrix, {0.0f, 0.0f, 0.0f});
        }
        UpdateShutter();
        UpdateHighlightRotation();
        UpdateDigits();
    }

    void ZHM3OverlayCameraClass::RejectOverlayReferenceRead(Glacier::ZGEOMREF&) { ZASSERT(false); }
    void ZHM3OverlayCameraClass::SetSniperOverlay(const Glacier::ZGEOMREF& reference)
    {
        m_pSniperOverlay = static_cast<Glacier::ZGROUP*>(Glacier::g_pSysInterface->m_pEngineData->GeomRefToPtr(reference.GetRef()));
    }
    void ZHM3OverlayCameraClass::SetKeyholeOverlay(const Glacier::ZGEOMREF& reference)
    {
        m_pKeyholeOverlay = static_cast<Glacier::ZGROUP*>(Glacier::g_pSysInterface->m_pEngineData->GeomRefToPtr(reference.GetRef()));
    }
    void ZHM3OverlayCameraClass::SetBinocularOverlay(const Glacier::ZGEOMREF& reference)
    {
        m_pBinocularOverlay = static_cast<Glacier::ZGROUP*>(Glacier::g_pSysInterface->m_pEngineData->GeomRefToPtr(reference.GetRef()));
    }
    void ZHM3OverlayCameraClass::SetClosetOverlay(const Glacier::ZGEOMREF& reference)
    {
        m_pClosetOverlay = static_cast<Glacier::ZGROUP*>(Glacier::g_pSysInterface->m_pEngineData->GeomRefToPtr(reference.GetRef()));
    }
    void ZHM3OverlayCameraClass::SetEventCameraOverlay(const Glacier::ZGEOMREF& reference)
    {
        m_pEventCameraOverlay = static_cast<Glacier::ZGROUP*>(Glacier::g_pSysInterface->m_pEngineData->GeomRefToPtr(reference.GetRef()));
    }

    namespace OverlayProperties
    {
        using namespace Glacier;
        using Class = ZHM3OverlayCameraClass;
        static ZEnumEntry BorderEntries[] = {{nullptr, 0, "eTop"}, {&BorderEntries[0], 1, "eLeft"}};
        static ZEnumInfo BorderInfo{&BorderEntries[1], "EBorderType", 4};
        static ZEnumEntry OverlayEntries[] = {
            {nullptr, 0, "eNone"}, {&OverlayEntries[0], 1, "eSniper"},
            {&OverlayEntries[1], 2, "eBinoculars"}, {&OverlayEntries[2], 3, "eKeyhole"},
            {&OverlayEntries[3], 4, "eCloset"}, {&OverlayEntries[4], 5, "eEventCameraOverlay"}};
        static ZEnumInfo OverlayInfo{&OverlayEntries[5], "EOverlayType", 4};

        static RTP::ZVirtualProperty<ZGEOMREF> Closet{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &Class::RejectOverlayReferenceRead, .m_Set = &Class::SetClosetOverlay};
        static RTP::ZVirtualProperty<ZGEOMREF> EventCamera{
            .m_Node = {.m_Next = Closet, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &Class::RejectOverlayReferenceRead, .m_Set = &Class::SetEventCameraOverlay};
        static RTP::ZVirtualProperty<ZGEOMREF> Sniper{
            .m_Node = {.m_Next = EventCamera, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &Class::RejectOverlayReferenceRead, .m_Set = &Class::SetSniperOverlay};
        static RTP::ZVirtualProperty<ZGEOMREF> Keyhole{
            .m_Node = {.m_Next = Sniper, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &Class::RejectOverlayReferenceRead, .m_Set = &Class::SetKeyholeOverlay};
        static RTP::ZVirtualProperty<ZGEOMREF> Binocular{
            .m_Node = {.m_Next = Keyhole, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &Class::RejectOverlayReferenceRead, .m_Set = &Class::SetBinocularOverlay};
        static RTP::ZDataProperty<int32_t> ChangeFOV{
            .m_Node = {.m_Next = Binocular, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int, .m_Offset = CLASS_PROPERTY(Class, m_iChangeFOVStatus)};
        static RTP::ZDataProperty<bool> ShutterActive{
            .m_Node = {.m_Next = ChangeFOV, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool, .m_Offset = CLASS_PROPERTY(Class, m_bZoomShutterActive)};
        static RTP::ZDataProperty<float[3]> ShutterPosition{
            .m_Node = {.m_Next = ShutterActive, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(Class, m_vShutterOffset))};
        static RTP::ZDataProperty<float[9]> ShutterMatrix{
            .m_Node = {.m_Next = ShutterPosition, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float(*)[9]>(CLASS_PROPERTY(Class, m_mShutterOffset))};
#define OVERLAY_GEOM_PROPERTY(Name, Next, Member) \
        static RTP::ZDataProperty<ZGEOM*> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = 2}, \
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOM_ptr, \
            .m_Offset = reinterpret_cast<ZGEOM**>(CLASS_PROPERTY(Class, Member))}
        OVERLAY_GEOM_PROPERTY(ZoomDigits, ShutterMatrix, m_pZoomDigitsGroup);
        OVERLAY_GEOM_PROPERTY(DistanceDigits, ZoomDigits, m_pDistanceDigitsGroup);
        OVERLAY_GEOM_PROPERTY(RotateGroup, DistanceDigits, m_pRotateGroup);
        OVERLAY_GEOM_PROPERTY(SniperShutter, RotateGroup, m_pSniperShutter);
        OVERLAY_GEOM_PROPERTY(Shutter, SniperShutter, m_pShutter);
        static RTP::ZEnumProperty OverlayType{
            .m_Node = {.m_Next = Shutter, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(Class, m_eOverlayType), .m_Info = &OverlayInfo};
        static RTP::ZEnumProperty BorderType{
            .m_Node = {.m_Next = OverlayType, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(Class, m_eBorderType), .m_Info = &BorderInfo};
        static RTP::ZDataProperty<uint32_t[4]> ViewSize{
            .m_Node = {.m_Next = BorderType, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint_4, .m_Offset = CLASS_PROPERTY(Class, m_ViewSize)};
        static RTP::ZDataProperty<float> BumpDistance{
            .m_Node = {.m_Next = ViewSize, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float, .m_Offset = CLASS_PROPERTY(Class, m_fOverlayBumpDistance)};
        static RTP::ZDataProperty<float> EaseDistance{
            .m_Node = {.m_Next = BumpDistance, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float, .m_Offset = CLASS_PROPERTY(Class, m_fOverlayEaseInDistance)};
        static RTP::ZDataProperty<float> Distance{
            .m_Node = {.m_Next = EaseDistance, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float, .m_Offset = CLASS_PROPERTY(Class, m_fOverlayDistance)};
        static RTP::ZDataProperty<bool> EaseIn{
            .m_Node = {.m_Next = Distance, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool, .m_Offset = CLASS_PROPERTY(Class, m_bUseEaseIn)};
        OVERLAY_GEOM_PROPERTY(ActiveOverlay, EaseIn, m_pActiveOverlay);
#undef OVERLAY_GEOM_PROPERTY
    }

    const char* ZHM3OverlayCameraClass::FactoryName = "ZHM3OverlayCameraClass";
    STATIC_CLASS_VAR_IMPL(ZHM3OverlayCameraClass, Glacier::RTP::ZPropertyInfo, Info, 0x80A6D0,
        (Glacier::RTP::ZPropertyInfo{.First = OverlayProperties::ActiveOverlay, .Super = &Glacier::ZCAMERA::Info, .Name = nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZHM3OverlayCameraClass, 0x9B0CA0, 0x9B0CA4);
    REGISTER_GLACIER_GEOM_CLASS(ZHM3OverlayCameraClass, ZCAMERA, 0x40041Bu, 0x9B0CF8);
}
