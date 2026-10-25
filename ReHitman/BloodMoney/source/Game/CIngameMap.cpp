#include <BloodMoney/Game/CIngameMap.h>

#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3OverlayCameraClass.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/Control/ZCONTROL.h>
#include <Glacier/GUI/Frame/ZFRAME.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZSTL/ZHash.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstring>

#ifdef PlaySound
#   undef PlaySound
#endif

namespace Glacier
{
    template <>
    void ZHash<int, Hitman::CMapIconDraw::SMatPos>::IntValue(
        const int* key, unsigned int* seed1, unsigned int* seed2)
    {
        // VERIFIED WITH PC AT 0x6AEC80
        const auto value = static_cast<unsigned int>(*key);
        *seed2 = value;
        *seed1 = value;
    }
}

namespace Hitman
{
    namespace
    {
        STATIC_GLOBAL_VAR(Glacier::EListenerMode, g_eIngameMapListenerMode, 0x009B2D90, static_cast<Glacier::EListenerMode>(3));

        template <typename T>
        T* ResolveRef(Glacier::ZREF ref)
        {
            return static_cast<T*>(Glacier::ZGEOM::RefToPtr(ref));
        }

        template <typename T>
        T* AddRecord(Glacier::REFTAB& table, Glacier::ZREF ref)
        {
            return reinterpret_cast<T*>(table.Add(ref) - 1);
        }

        template <typename T>
        T* NextRecord(Glacier::REFTAB& table, Glacier::RefRun& run)
        {
            return reinterpret_cast<T*>(table.RunNxtRefPtr(&run));
        }

        float Clamp(float value, float minimum, float maximum)
        {
            return value < minimum ? minimum : (value > maximum ? maximum : value);
        }

        float Minimum(float lhs, float rhs)
        {
            return lhs < rhs ? lhs : rhs;
        }

        float Maximum(float lhs, float rhs)
        {
            return lhs > rhs ? lhs : rhs;
        }

        bool IsMapMouseOverInterface(const Glacier::ZVector2& position, bool mapListOpen)
        {
            // VERIFIED WITH PC AT 0x6636E0
            if (mapListOpen)
                return true;
            const float x = static_cast<float>(position.x / static_cast<double>(Glacier::g_pSysInterface->m_lResolution[0]) * 800.0);
            const float y = static_cast<float>(position.y / static_cast<double>(Glacier::g_pSysInterface->m_lResolution[1]) * 600.0);
            constexpr int corners[4][2]{{800, 88}, {800, -92}, {70, 600}, {-70, 600}};
            for (int i = 3; i >= 0; --i)
            {
                const int edgeX = corners[i][0];
                if (edgeX > 0)
                {
                    if (static_cast<double>(edgeX) < x)
                        continue;
                }
                else if (static_cast<double>(edgeX + 800) > x)
                {
                    continue;
                }
                const int edgeY = corners[i][1];
                if (edgeY > 0)
                {
                    if (static_cast<double>(edgeY) >= y)
                        return true;
                }
                else if (static_cast<double>(edgeY + 600) <= y)
                {
                    return true;
                }
            }
            return false;
        }

        void SetMapButtonText(Glacier::ZBUTTON* button, const char* textId)
        {
            // Inlined in PC InitMapButtons at 0x665999-0x6659F6.
            for (auto* child = button->FirstChild(); child; child = child->Next())
            {
                auto* geom = child->GetGeom();
                if (geom->IsDerivedFrom<Glacier::ZFRAME>())
                    continue;
                ZASSERT(geom->IsDerivedFrom<Glacier::ZCHAROBJ>());
                static_cast<Glacier::ZCHAROBJ*>(geom)->SetTextId("", textId);
            }
        }

        void InsertMapIcons(Glacier::ZGROUP* group, const char* text)
        {
            // VERIFIED WITH PC AT 0x667BB0
            Glacier::zstring expandedText;
            if (text)
                Glacier::g_pGameData->InsertIconsInText(expandedText, text, false);
            for (auto* geom = group->BaseGeom(); geom; group->RecurGetNext(&geom))
            {
                if (!geom->IsDerivedFrom<Glacier::ZCHAROBJ>())
                    continue;
                auto* label = static_cast<Glacier::ZCHAROBJ*>(geom->GetGeom());
                if (!text)
                    Glacier::g_pGameData->InsertIconsInText(expandedText, label->m_szTextPtr.c_str(), false);
                label->SetText(expandedText.m_pData);
            }
        }

        void ExchangeReftabWithData(Glacier::ISerializerStream& stream, bool saving, Glacier::REFTAB& table)
        {
            // VERIFIED WITH PC AT 0x666AE0
            if (saving)
            {
                int32_t byteSize = static_cast<int32_t>(table.GetEleSize() * sizeof(uint32_t));
                int32_t count = table.Count();
                stream.Exchange("Size", byteSize);
                stream.Exchange("Count", count);
                Glacier::RefRun run;
                table.RunInitNxtRef(&run);
                for (uint32_t* data = table.RunNxtRefPtr(&run); data; data = table.RunNxtRefPtr(&run))
                    stream.ExchangeRaw(stream.GetToken("Data"), data, byteSize);
                return;
            }

            int32_t byteSize;
            int32_t count;
            stream.Exchange("Size", byteSize);
            stream.Exchange("Count", count);
            uint8_t raw[256];
            ZASSERT(static_cast<uint32_t>(byteSize) < sizeof(raw));
            ZASSERT(table.GetEleSize() * sizeof(uint32_t) == static_cast<uint32_t>(byteSize));
            table.Clear();
            for (int32_t i = 0; i < count; ++i)
            {
                stream.ExchangeRaw(stream.GetToken("Data"), raw, byteSize);
                uint32_t* destination = table.Add(0) - 1;
                std::memcpy(destination, raw, byteSize);
            }
        }
    }

    namespace cIngameMapProperties
    {
    Glacier::RTP::ZDataProperty<Glacier::ZGROUP*> CurSniperOverlay{
        .m_Node = {.m_Next = nullptr, .m_Name = "m_pCurSniperOverlay", .m_Filter = 2},
        .m_VirtualTable = reinterpret_cast<Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<Glacier::ZGROUP*>>*>(
            &Glacier::RTP::VirtualTables::Data_ZROOM_ptr),
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_pCurSniperOverlay)};

    Glacier::RTP::ZDataProperty<float[2]> MouseStartPosition{
        .m_Node = {.m_Next = CurSniperOverlay, .m_Name = "m_v2MouseStartPosition", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_2,
        .m_Offset = reinterpret_cast<float (*)[2]>(CLASS_PROPERTY(CIngameMap, m_v2MouseStartPosition))};

    Glacier::RTP::ZDataProperty<float[2]> SubScale{
        .m_Node = {.m_Next = MouseStartPosition, .m_Name = "m_v2SubScale", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_2,
        .m_Offset = reinterpret_cast<float (*)[2]>(CLASS_PROPERTY(CIngameMap, m_v2SubScale))};

    Glacier::RTP::ZDataProperty<float> ScalePul{
        .m_Node = {.m_Next = SubScale, .m_Name = "m_fScalePul", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_fScalePul)};

    Glacier::RTP::ZDataProperty<float> CurrentScale{
        .m_Node = {.m_Next = ScalePul, .m_Name = "m_fCurrentScale", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_fCurrentScale)};

    Glacier::RTP::ZDataProperty<float> ZoomBoxEndScale{
        .m_Node = {.m_Next = CurrentScale, .m_Name = "m_fZoomBoxEndScale", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_fZoomBoxEndScale)};

    Glacier::RTP::ZDataProperty<float> ZoomBoxStartScale{
        .m_Node = {.m_Next = ZoomBoxEndScale, .m_Name = "m_fZoomBoxStartScale", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_fZoomBoxStartScale)};

    Glacier::RTP::ZDataProperty<float[9]> BoxMat{
        .m_Node = {.m_Next = ZoomBoxStartScale, .m_Name = "m_mBoxMat", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_9,
        .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(CIngameMap, m_mBoxMat))};

    Glacier::RTP::ZDataProperty<float[3]> OldZoomBoxPos{
        .m_Node = {.m_Next = BoxMat, .m_Name = "m_vOldZoomBoxPos", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
        .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(CIngameMap, m_vOldZoomBoxPos))};

    Glacier::RTP::ZDataProperty<float[3]> OldCamPos{
        .m_Node = {.m_Next = OldZoomBoxPos, .m_Name = "m_vOldCamPos", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
        .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(CIngameMap, m_vOldCamPos))};

    Glacier::RTP::ZDataProperty<float[2]> MousePosition{
        .m_Node = {.m_Next = OldCamPos, .m_Name = "m_v2MousePosition", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_2,
        .m_Offset = reinterpret_cast<float (*)[2]>(CLASS_PROPERTY(CIngameMap, m_v2MousePosition))};

    Glacier::RTP::ZDataProperty<float[2]> MapPosition{
        .m_Node = {.m_Next = MousePosition, .m_Name = "m_v2MapPosition", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_2,
        .m_Offset = reinterpret_cast<float (*)[2]>(CLASS_PROPERTY(CIngameMap, m_v2MapPosition))};

    Glacier::RTP::ZDataProperty<Glacier::REFTAB> Texts{
        .m_Node = {.m_Next = MapPosition, .m_Name = "m_rtTexts", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_rtTexts)};

    Glacier::RTP::ZDataProperty<Glacier::REFTAB> Icons{
        .m_Node = {.m_Next = Texts, .m_Name = "m_rtIcons", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_rtIcons)};

    Glacier::RTP::ZDataProperty<int> CurrentMapIndexOffset{
        .m_Node = {.m_Next = Icons, .m_Name = "m_iCurrentMapIndexOffset", .m_Filter = 2},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_iCurrentMapIndexOffset)};

    Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF> LegendGroup{
        .m_Node = {.m_Next = CurrentMapIndexOffset, .m_Name = "LegendGroup", .m_Filter = 1},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF,
        .m_Get = &CIngameMap::GetLegendGroup,
        .m_Set = &CIngameMap::SetLegendGroup};

    Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Compass{
        .m_Node = {.m_Next = LegendGroup, .m_Name = "m_rCompass", .m_Filter = 1},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
        .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CIngameMap, m_rCompass))};

    Glacier::RTP::ZDataProperty<Glacier::REFTAB32> Buttons{
        .m_Node = {.m_Next = Compass, .m_Name = "m_rtButtons", .m_Filter = 1},
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB32,
        .m_Offset = CLASS_PROPERTY(CIngameMap, m_rtButtons)};

#define CINGAME_MAP_REF_PROPERTY(Property, Next, Member) \
    Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Property{ \
        .m_Node = {.m_Next = Next, .m_Name = #Member, .m_Filter = 1}, \
        .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF, \
        .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CIngameMap, Member))}

    CINGAME_MAP_REF_PROPERTY(LegendButton, Buttons, m_rLegendButton);
    CINGAME_MAP_REF_PROPERTY(CurrentMapTitle, LegendButton, m_rCurrentMapTitle);
    CINGAME_MAP_REF_PROPERTY(SelectionList, CurrentMapTitle, m_rSelectionList);
    CINGAME_MAP_REF_PROPERTY(ZoomBox, SelectionList, m_rZoomBox);
    CINGAME_MAP_REF_PROPERTY(OverlayGroup, ZoomBox, m_rOverlayGroup);
    CINGAME_MAP_REF_PROPERTY(BackgroundGroup, OverlayGroup, m_rBackgroundGroup);
    CINGAME_MAP_REF_PROPERTY(PanCursor, BackgroundGroup, m_rPanCursor);
    CINGAME_MAP_REF_PROPERTY(ZoomCursor, PanCursor, m_rZoomCursor);
    CINGAME_MAP_REF_PROPERTY(ReferenceCamera, ZoomCursor, m_rReferenceCamera);
    CINGAME_MAP_REF_PROPERTY(IconGroup, ReferenceCamera, m_rIconGroup);
    CINGAME_MAP_REF_PROPERTY(IconCamera, IconGroup, m_rIconCamera);
    CINGAME_MAP_REF_PROPERTY(OverlayCamera, IconCamera, m_rOverlayCamera);
    CINGAME_MAP_REF_PROPERTY(MapCamera, OverlayCamera, m_rMapCamera);
    CINGAME_MAP_REF_PROPERTY(BackgroundCamera, MapCamera, m_rBackgroundCamera);

#undef CINGAME_MAP_REF_PROPERTY
    }

    CIngameMap::CIngameMap()
        : m_ahLegend("MapLegend")
        , m_ahSelect("MapSelect")
        , m_ahCamLeft("MapCameraLeft")
        , m_ahCamRight("MapCameraRight")
        , m_ahCamUp("MapCameraUp")
        , m_ahCamDown("MapCameraDown")
        , m_ahMoveUp("MapMoveUp")
        , m_ahMoveDown("MapMoveDown")
        , m_ahPrev("MapPrev")
        , m_ahNext("MapNext")
        , m_ahMenu("Menu")
        , m_ahMap("Map")
        , m_rtGroups(8, 4)
        , m_rtIcons(256, 3)
        , m_rtTexts(64, 38)
        , m_iCurrentMapIndexOffset(0)
        , m_pDraw(nullptr)
        , m_fMouseDownTime(0.0f)
        , m_pCurSniperOverlay(nullptr)
        , m_bMapListOpen(false)
        , m_bShowingLegend(false)
        , m_bScopecameraDeactivatedOnWindowOpen(false)
        , m_bMouseInside(false)
        , m_bMouseMoving(false)
        , m_bLMouseDown(false)
        , m_bCrossHack(false)
        , m_bWasEnable4_3CutOff(false)
        , m_bZoom_Pressed(false)
        , m_bPan_Pressed(false)
        , m_sound_Moving(0)
        , m_lRemMaxFrameInterval(0)
        , m_pCurrentMap(nullptr)
        , m_pLastMap(nullptr)
        , m_rTmpMapGroup(0)
        , m_rTmpWorldGroup(0)
        , m_rHintObject(0)
        , m_fHintTimeout(0.0f)
    {
        m_v2MapPosition = {};
        m_v2MousePosition = {};
        m_vOldCamPos = Glacier::ZVector3 {};
        m_vOldZoomBoxPos = Glacier::ZVector3 {};
        m_vZoomPanMin = Glacier::ZVector3 {};
        m_vZoomPanMax = Glacier::ZVector3 {};
        Glacier::mreset(m_mBoxMat.data);
        m_fZoomBoxStartScale = 0.0f;
        m_fZoomBoxEndScale = 0.0f;
        m_fCurrentScale = 8000.0f;
        m_fScalePul = 0.0f;
        m_v2SubScale = {};
        m_v2MouseStartPosition = {};
        g_eIngameMapListenerMode = static_cast<Glacier::EListenerMode>(3);

        if (Glacier::g_pGameData)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_IngameMap = this;
    }

    CIngameMap::~CIngameMap()
    {
        // VERIFIED WITH PC AT 0x664B60
    }

    bool CIngameMap::PostLoad(Glacier::ISerializerStream& stream)
    {
        // VERIFIED WITH PC AT 0x6637C0
        const bool result = Glacier::ZEventBase::PostLoad(stream);
        m_rReferenceMap = 0;
        m_bMouseInside = false;

        if (auto* zoom = ResolveRef<Glacier::ZGEOM>(m_rZoomCursor))
        {
            zoom->CreateExData();
            zoom->m_pExData->_lControl |= 2;
        }
        if (auto* pan = ResolveRef<Glacier::ZGEOM>(m_rPanCursor))
        {
            pan->CreateExData();
            pan->m_pExData->_lControl |= 2;
        }
        if (auto* selection = ResolveRef<Glacier::ZGEOM>(m_rSelectionList))
            selection->Hide(true);

        m_rHintObject = 0;
        m_fHintTimeout = 0.0f;
        return result;
    }

    const Glacier::RTP::ZPropertyInfo& CIngameMap::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x664C90
        return Info;
    }

    void CIngameMap::CopyData(const Glacier::ZEventBase*)
    {
        // VERIFIED WITH PC AT 0x6F7550
    }

    void CIngameMap::PostInit()
    {
        // VERIFIED WITH PC AT 0x6637A0
        Glacier::Action::instance->AddBindings("IngameMap={MapLegend=tap(gc,square);MapSelect=tap(gc,cross);MapCameraRight=ana(gc,leftx);MapCameraDown=ana(gc,righty);MapMoveUp=holddown(kb,w);MapMoveDown=holddown(kb,s);MapPrev=tap(ms,wheelup);MapNext=tap(ms,wheeldown);};");
    }

    void CIngameMap::Init2()
    {
        // VERIFIED WITH PC AT 0x6673E0
        m_v2MousePosition = {};
        auto* background = ResolveRef<Glacier::ZGROUP>(m_rBackgroundGroup);
        ZASSERT(background->IsDerivedFrom<Glacier::ZGROUP>());
        background->m_lGroupCon |= 0x400u;
        auto* overlay = ResolveRef<Glacier::ZGROUP>(m_rOverlayGroup);
        ZASSERT(overlay->IsDerivedFrom<Glacier::ZGROUP>());
        overlay->m_lGroupCon |= 0x400u;

        HideAll();
        InitMapButtons();
        auto* zoomBox = ResolveRef<Glacier::ZGEOM>(m_rZoomBox);
        ZASSERT(zoomBox);
        zoomBox->Hide(true);
        zoomBox->SetMoving(true);
        m_v2SubScale.x = 1.0f;
        m_v2SubScale.y = 1.0f;
        ScaleSubs();

        int drawRef = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("rmapicondraw", &drawRef);
        m_pDraw = ResolveRef<CMapIconDraw>(static_cast<Glacier::ZREF>(drawRef));
        ZASSERT(m_pDraw && m_pDraw->IsDerivedFrom<CMapIconDraw>());
        const Glacier::ZVector3 origin{};
        Glacier::ZMat3x3 identity;
        Glacier::mreset(identity.data);
        m_pDraw->SetMatPos(identity, origin);
        if (m_pDraw)
        {
            m_pDraw->CreateExData();
            m_pDraw->m_pExData->_lControl |= 2;
        }
    }

    void CIngameMap::LoadSave(Glacier::ISerializerStream&, bool)
    {
        // VERIFIED WITH PC AT 0x463710
        ZASSERT(false);
    }

    void CIngameMap::FrameUpdate()
    {
        // VERIFIED WITH PC AT 0x668080
        if (m_ahMenu.Digital())
        {
            CloseMapList();
            GetSystem()->PopWindow();
            return;
        }
        if (m_ahMap.Digital())
        {
            GetSystem()->PopWindow();
            return;
        }

        if (Glacier::g_pSysInterface->m_bUseGameController)
        {
            ShowMouse(false);
            auto* panCursor = ResolveRef<Glacier::ZGEOM>(m_rPanCursor);
            auto* zoomCursor = ResolveRef<Glacier::ZGEOM>(m_rZoomCursor);
            ZASSERT(panCursor && zoomCursor);
            panCursor->Hide(true);
            zoomCursor->Hide(true);
            if (!m_bShowingLegend)
            {
                const float step = static_cast<float>(static_cast<double>(m_fCurrentScale) * 0.016666668f);
                const float up = m_ahCamUp.Analog();
                const float deltaY = static_cast<float>((static_cast<double>(up) - m_ahCamDown.Analog()) * step);
                const float right = m_ahCamRight.Analog();
                const float deltaX = static_cast<float>((static_cast<double>(right) - m_ahCamLeft.Analog()) * step);
                const float moveUp = m_ahMoveUp.Analog();
                const double scaleDelta = (static_cast<double>(moveUp) - m_ahMoveDown.Analog()) * step;
                const float scale = static_cast<float>(m_fCurrentScale - scaleDelta);
                const float y = static_cast<float>(static_cast<double>(deltaY) + m_v2MapPosition.y);
                const float x = static_cast<float>(static_cast<double>(deltaX) + m_v2MapPosition.x);
                UpdateMapPosition(x, y, scale, true);
                m_fScalePul = 0.99999f;
            }

            if (m_ahLegend.Digital())
            {
                OnCommand(2);
            }
            else if (!m_ahSelect.Digital() || m_bCrossHack)
            {
                m_bCrossHack = false;
            }
            else if (m_bMapListOpen)
            {
                CloseMapList();
            }
            else
            {
                OpenMapList();
                m_bCrossHack = true;
            }
        }
        else
        {
            m_bCrossHack = false;
            Glacier::ZVector2 mousePosition;
            GetSystem()->GetMousePos(mousePosition);
            auto* panCursor = ResolveRef<Glacier::ZGEOM>(m_rPanCursor);
            auto* zoomCursor = ResolveRef<Glacier::ZGEOM>(m_rZoomCursor);
            zoomCursor->Hide(true);
            auto* mouse = ResolveRef<Glacier::ZGEOM>(GetSystem()->GetMouseGeom());
            MapMove(mousePosition);
            ShowMouse(true);
            if (m_bShowingLegend || (!m_bMouseMoving && IsMapMouseOverInterface(mousePosition, m_bMapListOpen)))
            {
                ShowMouse(true);
                mouse->Hide(false);
                panCursor->Hide(true);
                m_bMouseInside = false;
            }
            else
            {
                ShowMouse(false);
                panCursor->Hide(false);
                mouse->Hide(true);
                Glacier::ZVector3 position;
                panCursor->GetPos(position);
                position.z = 0.0f;
                m_v2MousePosition.x = static_cast<float>((mousePosition.x / static_cast<double>(Glacier::g_pSysInterface->m_lResolution[0]) - 0.5) * 640.0);
                position.x = m_v2MousePosition.x;
                m_v2MousePosition.y = static_cast<float>((mousePosition.y / static_cast<double>(Glacier::g_pSysInterface->m_lResolution[1]) - 0.5) * -480.0);
                position.y = m_v2MousePosition.y;
                panCursor->SetPos(position);
                m_bMouseInside = true;
            }
        }

        if (!m_bShowingLegend && !m_bMouseMoving && !m_bMapListOpen && m_iCurrentMapIndexOffset != 0)
        {
            int mapIndex = static_cast<int>(m_pCurrentMap->iIndex);
            if (m_ahPrev.Digital())
            {
                --mapIndex;
                m_bCrossHack = false;
                OnCommand(101 + (m_iCurrentMapIndexOffset + mapIndex) % m_iCurrentMapIndexOffset);
            }
            else if (m_ahNext.Digital())
            {
                ++mapIndex;
                m_bCrossHack = false;
                OnCommand(101 + (m_iCurrentMapIndexOffset + mapIndex) % m_iCurrentMapIndexOffset);
            }
        }

        PositionUpdate();
    }

    void CIngameMap::End()
    {
        // VERIFIED WITH PC AT 0x4715C0
    }

    bool CIngameMap::OnCommand(uint32_t command)
    {
        // VERIFIED WITH PC AT 0x668DC0
        m_bLMouseDown = false;
        if (command == 1)
        {
            m_bMapListOpen ? CloseMapList() : OpenMapList();
            return false;
        }
        if (command == 2)
        {
            if (m_bShowingLegend && m_pLastMap)
            {
                SetCurrentMap(m_pLastMap, false);
                m_pLastMap = nullptr;
            }
            else
            {
                m_pLastMap = m_pCurrentMap;
                SetCurrentMap(m_pLegendGroup, true);
            }
            return false;
        }
        if (command == 4)
        {
            GetSystem()->PopWindow();
            return false;
        }
        if (command < 101 || command > 114 || m_bCrossHack)
            return false;

        m_bCrossHack = true;
        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
        {
            if (group->iIndex == command - 101)
            {
                SetCurrentMap(group, false);
                break;
            }
        }
        return false;
    }

    bool CIngameMap::OnWindowOpen(uint32_t, bool push)
    {
        // VERIFIED WITH PC AT 0x668540
        if (push)
        {
            GetSystem()->EnableClassCall(0x110);
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            gameData->m_pMenuElements->m_pXMLGUISystem->AddOtherWindowCount(1);
            if (auto* sound = Glacier::g_pSysInterface->GetSoundDll())
            {
                g_eIngameMapListenerMode = sound->GetListenerMode();
                Glacier::g_pSysInterface->GetSoundDll()->SetPlayerListener(*gameData->m_Hitman3);
            }
            gameData->m_OSD->ClearSubtitle();
            gameData->m_Gui->MenuOpened(true, Map);
            m_lRemMaxFrameInterval = Glacier::g_pSysInterface->WindowFirst->SetMaxFrameInterval(1);
            if (auto* camera = GetSystem()->m_pMainCamera)
                camera->ActivateCam();

            InitZoomPanLimits();
            m_bMapListOpen = false;
            gameData->m_Hitman3->ResetFireWeapon();
            gameData->m_Hitman3->DisableControls(true);
            auto* cameraControl = gameData->m_Hitman3->m_pCameraControl;
            switch (cameraControl->m_eActiveMode)
            {
            case eCameraMode_HideCloset:
            case eCameraMode_Binocular:
            case eCameraMode_Keyhole:
                cameraControl->DeactivateOverlay();
                break;
            case eCameraMode_Scope:
                m_pCurSniperOverlay = cameraControl->m_pOverlayCamera
                    ? cameraControl->m_pOverlayCamera->m_pActiveOverlay : nullptr;
                cameraControl->DeactivateOverlay();
                break;
            default:
                break;
            }
            Glacier::ZGEOM* focus = nullptr;
            if (m_rHintObject && m_fHintTimeout > Glacier::g_pSysInterface->FrameTime)
            {
                focus = Glacier::ZGEOM::RefToPtr(m_rHintObject);
                m_rHintObject = 0;
            }
            if (!focus)
                focus = gameData->m_Hitman3;
            SMapGroup* map = FindMapGroup(focus);
            bool legend = false;
            if (!map)
                map = reinterpret_cast<SMapGroup*>(m_rtGroups.GetRefPtrNr(0));
            if (!map)
            {
                map = m_pLegendGroup;
                legend = true;
            }
            SetCurrentMap(map, legend);

            m_bMouseMoving = false;
            m_bWasEnable4_3CutOff = Glacier::g_pSysInterface->WindowFirst->m_bEnable4_3CutOff;
            Glacier::g_pSysInterface->WindowFirst->m_bEnable4_3CutOff = true;
            m_fScalePul = 0.1f;
            ShowMouse(true);

            auto* backgroundCamera = ResolveRef<Glacier::ZCAMERA>(m_rBackgroundCamera);
            ZASSERT(backgroundCamera && backgroundCamera->IsDerivedFrom<Glacier::ZCAMERA>());
            Glacier::g_pSysInterface->WindowFirst->AddCamera(backgroundCamera, 0, static_cast<float>(backgroundCamera->CameraListPri));
            ResolveRef<Glacier::ZGROUP>(m_rBackgroundGroup)->m_lGroupCon |= 0x400u;
            backgroundCamera->SetCameraRoot(m_rBackgroundGroup);
            backgroundCamera->ActivateCam();
            backgroundCamera->CameraCon = (backgroundCamera->CameraCon & ~0x8000) | 0x280000;
            backgroundCamera->CameraType = 0;

            if (m_rReferenceMap)
            {
                auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rReferenceCamera);
                ZASSERT(camera && camera->IsDerivedFrom<Glacier::ZCAMERA>());
                Glacier::g_pSysInterface->WindowFirst->AddCamera(camera, 0, static_cast<float>(camera->CameraListPri));
                camera->SetCameraRoot(m_rReferenceMap);
                camera->ActivateCam();
                camera->CameraCon = (camera->CameraCon & ~0x8000) | 0x80000;
                camera->CameraType = 5;
            }

            auto* mapCamera = ResolveRef<Glacier::ZCAMERA>(m_rMapCamera);
            ZASSERT(mapCamera && mapCamera->IsDerivedFrom<Glacier::ZCAMERA>());
            Glacier::g_pSysInterface->WindowFirst->AddCamera(mapCamera, 0, static_cast<float>(mapCamera->CameraListPri));
            mapCamera->ActivateCam();
            mapCamera->CameraCon = (mapCamera->CameraCon & ~0x8000u) | 0x80000u;
            mapCamera->CameraType = 5;
            mapCamera->SetFOV(11.25f);
            mapCamera->SetNear(100.0f);
            m_fScalePul = 0.99999f;

            auto* iconCamera = ResolveRef<Glacier::ZCAMERA>(m_rIconCamera);
            ZASSERT(iconCamera && iconCamera->IsDerivedFrom<Glacier::ZCAMERA>());
            Glacier::g_pSysInterface->WindowFirst->AddCamera(iconCamera, 0, static_cast<float>(iconCamera->CameraListPri));
            iconCamera->ActivateCam();
            iconCamera->CameraCon = (iconCamera->CameraCon & ~0x8000u) | 0x80000u;
            iconCamera->CameraType = 5;
            iconCamera->SetFOV(11.25f);
            iconCamera->SetNear(100.0f);
            m_fScalePul = 0.99999f;
            auto* iconRoot = m_pDraw->BaseGeom()->ParentGroup();
            iconRoot->SetGroupControl(0x400, 0);
            iconCamera->SetCameraRoot(iconRoot->GetRef());

            auto* overlayCamera = ResolveRef<Glacier::ZCAMERA>(m_rOverlayCamera);
            ZASSERT(overlayCamera && overlayCamera->IsDerivedFrom<Glacier::ZCAMERA>());
            Glacier::g_pSysInterface->WindowFirst->AddCamera(overlayCamera, 0, static_cast<float>(overlayCamera->CameraListPri));
            overlayCamera->SetCameraRoot(m_rOverlayGroup);
            overlayCamera->ActivateCam();
            overlayCamera->CameraCon |= 0x88000;

            if (gameData->m_Hitman3 && gameData->m_Hitman3->m_pCameraControl)
            {
                auto* camera = static_cast<Glacier::ZCAMERA*>(gameData->m_Hitman3->m_pCameraControl->m_pBaseGeom);
                ZASSERT(camera);
                camera->DeactivateCam();
                const auto message = Glacier::g_pEngineData->RegisterZMsg(
                    "MainCameraControl_DectivateCamera", false, __FILE__, __LINE__);
                camera->SendCommand(message, nullptr, nullptr);
            }
            else
            {
                GetSystem()->SetClearScreen(false);
            }

            m_bScopecameraDeactivatedOnWindowOpen = false;
            int scopeCameraRef = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal("ScopeCamera", &scopeCameraRef);
            if (auto* scopeCamera = ResolveRef<Glacier::ZGEOM>(static_cast<Glacier::ZREF>(scopeCameraRef)))
            {
                float quality = 0.0f;
                auto message = Glacier::g_pEngineData->RegisterZMsg("Camera_RequestQuality", false, __FILE__, __LINE__);
                scopeCamera->SendCommand(message, &quality, nullptr);
                if (quality == 6666.666f)
                {
                    message = Glacier::g_pEngineData->RegisterZMsg("MainCameraControl_DeactivateCamera", false, __FILE__, __LINE__);
                    scopeCamera->SendCommand(message, nullptr, nullptr);
                    m_bScopecameraDeactivatedOnWindowOpen = true;
                }
            }

            const uint32_t keys[]{136, 137, 32, 134};
            for (uint32_t key : keys)
            {
                auto* system = GetSystem();
                ZASSERT(m_pBaseGeom);
                system->AddSubscriber(4, key, static_cast<Glacier::ZWINDOW*>(m_pBaseGeom), 10.0f, true);
            }
            const Glacier::ZVector2 mousePosition{
                static_cast<float>(Glacier::g_pSysInterface->m_lResolution[0] >> 1),
                static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1] >> 1)};
            GetSystem()->SetMousePos(mousePosition);
            Glacier::ZVector3 position{};
            focus->GetRootPoint(position);
            UpdateMapPosition(position.x, position.z, 10000.0f, true);
            m_bLMouseDown = false;
            ActivateFrameUpdate(false);
            if (Glacier::g_pSysInterface->m_bUseGameController)
            {
                ZASSERT(m_pBaseGeom);
                for (auto* child = static_cast<Glacier::ZWINDOW*>(m_pBaseGeom)->FirstChild(); child; child = child->Next())
                {
                    if (!child->IsDerivedFrom<Glacier::ZBUTTON>())
                        continue;
                    auto* button = static_cast<Glacier::ZBUTTON*>(child->GetGeom());
                    switch (button->GetControlId())
                    {
                    case 3:
                        button->Disable();
                        button->Hide(true);
                        [[fallthrough]];
                    case 1:
                    case 2:
                    case 4:
                        InsertMapIcons(button, nullptr);
                        break;
                    default:
                        break;
                    }
                }
            }
            if (auto* title = ResolveRef<Glacier::ZGEOM>(m_rCurrentMapTitle))
                title->Hide(false);
        }

        ActivateIcons(true);
        m_pDraw->m_Icons.Clear();
        m_pDraw->m_Texts.Clear();
        return false;
    }

    bool CIngameMap::OnWindowClose(uint32_t, bool pop)
    {
        // VERIFIED WITH PC AT 0x6650F0
        if (!pop)
        {
            CloseMapList();
            ActivateIcons(false);
            return false;
        }

        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        gameData->m_pMenuElements->m_pXMLGUISystem->AddOtherWindowCount(-1);
        gameData->GetAudioOSDInterface().PlaySound(13);
        if (m_lRemMaxFrameInterval)
            Glacier::g_pSysInterface->WindowFirst->SetMaxFrameInterval(m_lRemMaxFrameInterval);
        m_lRemMaxFrameInterval = 0;
        gameData->m_Hitman3->EnableControls();
        auto* cameraControl = gameData->m_Hitman3->m_pCameraControl;
        switch (cameraControl->m_eActiveMode)
        {
        case eCameraMode_HideCloset:
            cameraControl->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Closet);
            gameData->m_Hitman3->m_bUseAction = true;
            break;
        case eCameraMode_Binocular:
            cameraControl->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Binocular);
            gameData->m_Hitman3->m_bUseAction = true;
            break;
        case eCameraMode_Scope:
            if (cameraControl->m_pOverlayCamera && cameraControl->m_eActiveMode == eCameraMode_Scope)
                cameraControl->m_pOverlayCamera->m_pActiveOverlay = m_pCurSniperOverlay;
            cameraControl->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Sniper);
            gameData->m_Hitman3->m_bUseAction = true;
            break;
        case eCameraMode_Keyhole:
            cameraControl->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Keyhole);
            gameData->m_Hitman3->m_bUseAction = true;
            break;
        default:
            break;
        }

        Glacier::g_pSysInterface->WindowFirst->m_bEnable4_3CutOff = m_bWasEnable4_3CutOff;
        gameData->m_Gui->MenuOpened(false, Map);
        ShowMouse(false);
        if (auto* camera = GetSystem()->m_pMainCamera)
            camera->DeactivateCam();

        const Glacier::ZREF cameras[]{m_rBackgroundCamera, m_rMapCamera, m_rIconCamera, m_rOverlayCamera};
        for (Glacier::ZREF ref : cameras)
        {
            auto* camera = ResolveRef<Glacier::ZCAMERA>(ref);
            Glacier::g_pSysInterface->WindowFirst->RemoveCamera(camera, 0);
            camera->DeactivateCam();
        }
        if (m_rReferenceMap)
        {
            auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rReferenceCamera);
            Glacier::g_pSysInterface->WindowFirst->RemoveCamera(camera, 0);
            camera->DeactivateCam();
        }
        if (gameData->m_Hitman3 && gameData->m_Hitman3->m_pCameraControl)
        {
            auto* camera = static_cast<Glacier::ZCAMERA*>(gameData->m_Hitman3->m_pCameraControl->m_pBaseGeom);
            ZASSERT(camera);
            camera->ActivateCam();
        }
        else
        {
            GetSystem()->SetClearScreen(true);
        }
        if (m_bScopecameraDeactivatedOnWindowOpen)
        {
            int scopeCameraRef = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal("ScopeCamera", &scopeCameraRef);
            if (auto* scopeCamera = ResolveRef<Glacier::ZGEOM>(static_cast<Glacier::ZREF>(scopeCameraRef)))
            {
                const auto message = Glacier::g_pEngineData->RegisterZMsg("MainCameraControl_ActivateCamera", false, __FILE__, __LINE__);
                scopeCamera->SendCommand(message, nullptr, nullptr);
            }
        }
        const uint32_t keys[]{136, 137, 32, 134};
        for (uint32_t key : keys)
        {
            auto* system = GetSystem();
            ZASSERT(m_pBaseGeom);
            system->RemoveSubscriber(4, key, static_cast<Glacier::ZWINDOW*>(m_pBaseGeom));
        }

        DeactivateFrameUpdate();
        HideAll();
        m_pDraw->Hide(true);
        CloseMapList();
        GetSystem()->DisableClassCall(0x110);
        ActivateIcons(false);
        return false;
    }

    bool CIngameMap::OnKeyDown(uint32_t key)
    {
        // VERIFIED WITH PC AT 0x666F10
        if (key == 136)
        {
            m_v2MouseStartPosition = m_v2MousePosition;
            m_bMouseMoving = false;
            m_bLMouseDown = true;
            if (m_bMouseInside)
            {
                auto* system = GetSystem();
                ZASSERT(m_pBaseGeom);
                system->AddSubscriber(16, 136, static_cast<Glacier::ZWINDOW*>(m_pBaseGeom), 10.0f, true);
            }
            return true;
        }
        if (key == 137)
        {
            MapZoomIn();
            return true;
        }
        return key == 32;
    }

    bool CIngameMap::OnKeyUp(uint32_t key)
    {
        // VERIFIED WITH PC AT 0x667010
        if (key != 136)
            return false;
        m_bLMouseDown = false;
        if (!m_bMouseMoving)
            MapZoomOut();
        m_bMouseMoving = false;
        return true;
    }

    void CIngameMap::AddMapGroup(uint32_t worldGroup, const char* name, uint32_t mapGroup)
    {
        // VERIFIED WITH PC AT 0x663AD0
        if (_stricmp(name, "REFERENCE") == 0)
        {
            m_rReferenceMap = worldGroup;
            return;
        }

        uint32_t index = static_cast<uint32_t>(m_iCurrentMapIndexOffset++);
        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
        {
            if (group->rMapGroup == worldGroup)
            {
                index = group->iIndex;
                --m_iCurrentMapIndexOffset;
                break;
            }
        }

        Glacier::ZGEOM::RefToPtr(worldGroup);
        SMapGroup* group = AddRecord<SMapGroup>(m_rtGroups, mapGroup);
        group->rMapGroup = worldGroup;
        group->szName = name;
        group->iIndex = index;
        ZASSERT(m_rtGroups.GetRefNr(m_rtGroups.Count() - 1) == mapGroup);
    }

    void CIngameMap::OpenMap()
    {
        // VERIFIED WITH PC AT 0x663BB0
        auto* system = GetSystem();
        ZASSERT(m_pBaseGeom);
        system->PushWindow(static_cast<Glacier::ZWINDOW*>(m_pBaseGeom));
    }

    void CIngameMap::CloseMap()
    {
        // VERIFIED WITH PC AT 0x663BE0
        GetSystem()->PopWindow();
    }

    void CIngameMap::AddIcon(SIconInstance* icon, bool ignoreDifficulty)
    {
        // VERIFIED WITH PC AT 0x663CA0
        RemoveIcon(icon);
        auto* geom = Glacier::ZBaseGeom::RefToPtr(icon->rGeomObj);
        if (!ignoreDifficulty)
        {
            // Difficulty bytes from PC g_IconDefs (0x7A0398); the draw table is TU-local.
            static constexpr uint8_t maxDifficulty[] = {
                3, 3, 2, 2, 3, 3, 0, 0, 4, 4, 4, 2, 3, 4, 0,
                3, 2, 3, 4, 3, 2, 2, 3, 4, 4, 3, 4, 3, 4, 2
            };
            const char* parentName = geom->m_pParent->m_Name;
            if (!parentName)
                parentName = "<NONAME>";
            if (_stricmp(parentName, "Map_Legend_01") != 0
                && static_cast<uint32_t>(static_cast<ZHM3GameData*>(Glacier::g_pGameData)->GetDifficulty()) >= maxDifficulty[icon->iIconIndex])
                return;
        }

        SIconInstance* destination = AddRecord<SIconInstance>(m_rtIcons, icon->rGeomObj);
        destination->iIconIndex = icon->iIconIndex;
        destination->bVisible = icon->bVisible;
        if (icon->iIconIndex == 2 && Glacier::g_pSysInterface->FrameTime.secs > 1024)
            NotifyUpdate(geom->GetRef());
    }

    SIconInstance* CIngameMap::GetIcon(uint32_t geomRef)
    {
        // VERIFIED WITH PC AT 0x663D70
        Glacier::RefRun run;
        m_rtIcons.RunInitNxtRef(&run);
        for (SIconInstance* icon = NextRecord<SIconInstance>(m_rtIcons, run); icon; icon = NextRecord<SIconInstance>(m_rtIcons, run))
            if (icon->rGeomObj == geomRef)
                return icon;
        return nullptr;
    }

    void CIngameMap::RemoveIcon(SIconInstance* icon)
    {
        // VERIFIED WITH PC AT 0x663DC0
        Glacier::RefRun run;
        m_rtIcons.RunInitNxtRef(&run);
        for (SIconInstance* current = NextRecord<SIconInstance>(m_rtIcons, run); current; current = NextRecord<SIconInstance>(m_rtIcons, run))
        {
            if (current->rGeomObj == icon->rGeomObj)
            {
                m_rtIcons.RunDelRef(&run);
                return;
            }
        }
    }

    SMapText* CIngameMap::AddText(const SMapText* text)
    {
        // VERIFIED WITH PC AT 0x663E20
        RemoveText(text);
        SMapText* destination = AddRecord<SMapText>(m_rtTexts, text->rGeomObj);
        std::memcpy(destination, text, sizeof(*text));
        return destination;
    }

    void CIngameMap::RemoveText(const SMapText* text)
    {
        // VERIFIED WITH PC AT 0x663E60
        Glacier::RefRun run;
        m_rtTexts.RunInitNxtRef(&run);
        for (SMapText* current = NextRecord<SMapText>(m_rtTexts, run); current; current = NextRecord<SMapText>(m_rtTexts, run))
        {
            if (current->rGeomObj == text->rGeomObj)
            {
                m_rtTexts.RunDelRef(&run);
                return;
            }
        }
    }

    void CIngameMap::NotifyUpdate(uint32_t hintObject)
    {
        // VERIFIED WITH PC AT 0x663C00
        m_fHintTimeout.secs = Glacier::g_pSysInterface->FrameTime.secs + 6 * 1024;
        m_rHintObject = hintObject;
        int osdRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rOSD", &osdRef);
        ZASSERT(m_pBaseGeom);
        auto* geom = m_pBaseGeom;
        const Glacier::ZMSGID message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("MSG_DISPLAYINFO", 0, __FILE__, __LINE__);
        geom->SendCommand(static_cast<Glacier::ZREF>(osdRef), message, const_cast<char*>("AllLevels/Info/MapUpdated"));
    }

    void CIngameMap::LoadSaveSelfOnly(Glacier::ISerializerStream& stream, bool saving)
    {
        // VERIFIED WITH PC AT 0x669010
        ExchangeReftabWithData(stream, saving, m_rtIcons);
        ExchangeReftabWithData(stream, saving, m_rtTexts);
        if (saving)
        {
            if (m_pCurrentMap)
            {
                stream.Exchange("rMapGroup", m_pCurrentMap->rMapGroup);
                stream.Exchange("rWorldGroup", m_pCurrentMap->rWorldGroup);
            }
            else
            {
                uint32_t group = 0;
                stream.Exchange("rMapGroup", group);
                stream.Exchange("rWorldGroup", group);
            }
        }
        else
        {
            stream.Exchange("rMapGroup", m_rTmpMapGroup);
            stream.Exchange("rWorldGroup", m_rTmpWorldGroup);
            ReassignCurrentMapAfterLoad();
        }
    }

    void CIngameMap::ReassignCurrentMapAfterLoad()
    {
        // VERIFIED WITH PC AT 0x667FE0
        if (!m_rTmpMapGroup || !m_rTmpWorldGroup)
            return;
        InitZoomPanLimits();
        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
        {
            if (group->rMapGroup == m_rTmpMapGroup && group->rWorldGroup == m_rTmpWorldGroup)
            {
                SetCurrentMap(group, false);
                m_rTmpWorldGroup = 0;
                m_rTmpMapGroup = 0;
                return;
            }
        }
    }

    void CIngameMap::GetLegendGroup(Glacier::ZGEOMREF&)
    {
        // VERIFIED WITH PC AT 0x4636F0
        ZASSERT(false);
    }

    void CIngameMap::SetLegendGroup(const Glacier::ZGEOMREF& groupRef)
    {
        // VERIFIED WITH PC AT 0x664CA0
        m_pLegendGroup = AddRecord<SMapGroup>(m_rtGroups, 0);
        auto* geom = ResolveRef<Glacier::ZGEOM>(groupRef.m_Value);
        if (!geom)
        {
            m_pLegendGroup->rMapGroup = 0;
            return;
        }
        ZASSERT(geom->IsDerivedFrom<Glacier::ZGROUP>());
        auto* group = static_cast<Glacier::ZGROUP*>(geom);
        const EDifficulty difficulty = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->GetDifficulty();
        const char* name = difficulty == eEXPERT ? "Icons_Diff3" : (difficulty == ePROFESSIONAL ? "Icons_Diff4" : "Icons_Diff1");
        auto* icons = group->FindGeom(name, nullptr);
        if (!icons)
            icons = group;
        m_pLegendGroup->rMapGroup = icons->GetRef();
        m_pLegendGroup->rWorldGroup = 0;
        m_pLegendGroup->iIndex = static_cast<uint32_t>(-1);
        m_pLegendGroup->szName = "AllLevels/Map/Legend";
    }


    void CIngameMap::PositionUpdate()
    {
        // VERIFIED WITH PC AT 0x667930
        float height = m_fCurrentScale * 8.0f;
        if (m_fScalePul != 1.0f)
        {
            auto* mapCamera = ResolveRef<Glacier::ZGEOM>(m_rMapCamera);
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 currentPosition;
            mapCamera->GetRootTM(matrix, currentPosition);
            const Glacier::ZVector3 target{m_v2MapPosition.x, height, m_v2MapPosition.y};
            m_fScalePul = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->ActualFrameTimeDelta()) * 3.0f + m_fScalePul);
            auto* zoomBox = ResolveRef<Glacier::ZGEOM>(m_rZoomBox);
            const Glacier::ZVector3 difference = currentPosition - target;
            const double distance = std::sqrt(static_cast<double>(difference.z) * difference.z
                + static_cast<double>(difference.y) * difference.y + static_cast<double>(difference.x) * difference.x);
            if (m_fScalePul > 1.0f || distance < 1.0f)
            {
                m_fScalePul = 1.0f;
                zoomBox->Hide(true);
            }
            const Glacier::ZVector3 position{
                static_cast<float>(m_vOldCamPos.x + (static_cast<double>(target.x) - m_vOldCamPos.x) * m_fScalePul),
                static_cast<float>(m_vOldCamPos.y + (static_cast<double>(target.y) - m_vOldCamPos.y) * m_fScalePul),
                static_cast<float>(m_vOldCamPos.z + (static_cast<double>(target.z) - m_vOldCamPos.z) * m_fScalePul)};
            height = position.y;
            mapCamera->SetRootTM(matrix, position);
            ResolveRef<Glacier::ZGEOM>(m_rIconCamera)->SetRootTM(matrix, position);
            if (m_rReferenceMap)
                ResolveRef<Glacier::ZGEOM>(m_rReferenceCamera)->SetRootTM(matrix, position);
            const Glacier::ZVector3 boxPosition{
                static_cast<float>(-static_cast<double>(m_vOldZoomBoxPos.x) * m_fScalePul + m_vOldZoomBoxPos.x),
                static_cast<float>(-static_cast<double>(m_vOldZoomBoxPos.y) * m_fScalePul + m_vOldZoomBoxPos.y),
                static_cast<float>(-static_cast<double>(m_vOldZoomBoxPos.z) * m_fScalePul + m_vOldZoomBoxPos.z)};
            matrix = zoomBox->Mat();
            const float scale = static_cast<float>((static_cast<double>(m_fZoomBoxEndScale) - m_fZoomBoxStartScale)
                * m_fScalePul + m_fZoomBoxStartScale);
            matrix = m_mBoxMat;
            for (int row = 2; row >= 0; --row)
                Glacier::vsetlen(matrix.Row(row).Get(), scale);
            zoomBox->SetMatPos(matrix, boxPosition);
        }
        UpdateIconPositions(static_cast<float>(std::pow(static_cast<double>(height), static_cast<double>(0.65f)) * 0.083333336f * 0.125f));
    }

    void CIngameMap::ActivateIcons(bool active)
    {
        // VERIFIED WITH PC AT 0x665060
        auto* group = ResolveRef<Glacier::ZGROUP>(m_rIconGroup);
        ZASSERT(group && group->IsDerivedFrom<Glacier::ZGROUP>());
        active ? group->MakeActive() : group->MakeInactive();
        for (auto* child = group->FirstChild(); child; child = child->Next())
        {
            if (child->WantCameraMsg())
                child->GetGeom()->SendCommand(static_cast<Glacier::ZMSGID>(2053 + active), nullptr, nullptr);
        }
    }

    void CIngameMap::InitMapButtons()
    {
        // VERIFIED WITH PC AT 0x6658A0
        int buttonIndex = 0;
        Glacier::REFTAB32 maps;
        Glacier::RefRun run;
        m_rtGroups.RunInitPrevRef(&run);
        for (SMapGroup* group = reinterpret_cast<SMapGroup*>(m_rtGroups.RunPrevRefPtr(&run)); group;
             group = reinterpret_cast<SMapGroup*>(m_rtGroups.RunPrevRefPtr(&run)))
        {
            if (maps.Find(group->rMapGroup) || group == m_pLegendGroup)
                continue;
            maps.Add(group->rMapGroup);
            const Glacier::ZREF ref = m_rtButtons.GetRefNr(buttonIndex);
            if (!ref)
                break;
            auto* button = ResolveRef<Glacier::ZBUTTON>(ref);
            ZASSERT(button && button->IsDerivedFrom<Glacier::ZBUTTON>());
            if (group == m_pCurrentMap)
                button->GrabFocus();
            button->SetControlId(group->iIndex + 101);
            SetMapButtonText(button, group->szName);
            ++buttonIndex;
        }
        for (; buttonIndex < m_rtButtons.Count(); ++buttonIndex)
        {
            auto* button = ResolveRef<Glacier::ZBUTTON>(m_rtButtons.GetRefNr(buttonIndex));
            ZASSERT(button && button->IsDerivedFrom<Glacier::ZBUTTON>());
            button->Hide(true);
        }
    }

    void CIngameMap::MapZoomIn()
    {
        // Inlined in PC OnKeyDown; zoom calculation at 0x666F97-0x666FFF.
        if (!m_bMouseInside || !(static_cast<double>(m_vZoomPanMax.y) - 0.00012207031f > m_fCurrentScale))
            return;
        UpdateMapPosition(
            static_cast<float>(static_cast<double>(m_v2MousePosition.x) * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.x),
            static_cast<float>(static_cast<double>(m_v2MousePosition.y) * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.y),
            m_fCurrentScale + m_fCurrentScale,
            true);
    }

    void CIngameMap::MapZoomOut()
    {
        // Inlined in PC OnKeyUp at 0x667042-0x6670B6.
        if (!m_bMouseInside || !(static_cast<double>(m_vZoomPanMin.y) + 0.00012207031f < m_fCurrentScale))
            return;
        UpdateMapPosition(
            static_cast<float>(static_cast<double>(m_v2MousePosition.x) * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.x),
            static_cast<float>(static_cast<double>(m_v2MousePosition.y) * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.y),
            m_fCurrentScale * 0.5f,
            true);
    }

    void CIngameMap::MapMove(const Glacier::ZVector2& mousePosition)
    {
        // Inlined in PC FrameUpdate; reuse its one GUI mouse-position snapshot.
        if (!m_bLMouseDown)
            return;
        const Glacier::ZVector2 previousPosition = m_v2MousePosition;
        const double deltaY = static_cast<double>(m_v2MouseStartPosition.y) - m_v2MousePosition.y;
        const double deltaX = static_cast<double>(m_v2MouseStartPosition.x) - m_v2MousePosition.x;
        const double distance = std::sqrt(deltaY * deltaY + deltaX * deltaX);
        if (!(distance > 1.0f))
            return;
        if (!m_bMouseMoving)
            ResolveRef<Glacier::ZGEOM>(m_rZoomBox)->Hide(true);
        m_bMouseMoving = true;
        const float scale = m_fCurrentScale;
        m_v2MousePosition.x = static_cast<float>((mousePosition.x / static_cast<double>(Glacier::g_pSysInterface->m_lResolution[0]) - 0.5) * 640.0);
        const double mouseY = (mousePosition.y / static_cast<double>(Glacier::g_pSysInterface->m_lResolution[1]) - 0.5) * -480.0;
        m_v2MousePosition.y = static_cast<float>(mouseY);
        const float mapY = static_cast<float>((mouseY - previousPosition.y) * m_fCurrentScale * -0.0023809525f + m_v2MapPosition.y);
        const float mapX = static_cast<float>((static_cast<double>(m_v2MousePosition.x) - previousPosition.x) * m_fCurrentScale * -0.0023809525f + m_v2MapPosition.x);
        UpdateMapPosition(mapX, mapY, scale, true);
    }

    void CIngameMap::CloseMapList()
    {
        // VERIFIED WITH PC AT 0x6639D0
        if (!m_bMapListOpen)
            return;
        Glacier::RefRun run;
        m_rtButtons.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_rtButtons.RunNxtRef(&run); run; ref = m_rtButtons.RunNxtRef(&run))
        {
            auto* button = ResolveRef<Glacier::ZGEOM>(ref);
            ZASSERT(button);
            button->Hide(true);
        }
        ResolveRef<Glacier::ZCAMERA>(m_rMapCamera)->ActivateCam();
        ResolveRef<Glacier::ZCAMERA>(m_rIconCamera)->ActivateCam();
        m_bMapListOpen = false;
        ResolveRef<Glacier::ZGEOM>(m_rSelectionList)->Hide(true);
        ZASSERT(m_pBaseGeom);
        GetSystem()->SetFocusedControl(static_cast<Glacier::ZWINDOW*>(m_pBaseGeom)->GetDefaultFocus());
    }

    void CIngameMap::OpenMapList()
    {
        // VERIFIED WITH PC AT 0x666D00
        InitMapButtons();
        int buttonIndex = 0;
        bool chooseFocus = true;
        Glacier::RefRun buttons;
        m_rtButtons.RunInitNxtRef(&buttons);
        for (Glacier::ZREF ref = m_rtButtons.RunNxtRef(&buttons); buttons; ref = m_rtButtons.RunNxtRef(&buttons))
        {
            auto* button = ResolveRef<Glacier::ZCONTROL>(ref);
            bool found = false;
            Glacier::RefRun groups;
            m_rtGroups.RunInitNxtRef(&groups);
            for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, groups); group;
                 group = NextRecord<SMapGroup>(m_rtGroups, groups))
            {
                if (group->iIndex == button->GetControlId() - 101)
                {
                    found = true;
                    break;
                }
            }
            ZASSERT(button->IsDerivedFrom<Glacier::ZCONTROL>());
            if (found)
            {
                button->Hide(false);
                button->Enable();
                if (chooseFocus && buttonIndex < m_rtGroups.Count() && button->IsDerivedFrom<Glacier::ZCONTROL>())
                {
                    GetSystem()->SetFocusedControl(button);
                    button->UpdateStateGraphics(8);
                    if (m_pCurrentMap->iIndex == button->GetControlId() - 101)
                        chooseFocus = false;
                }
            }
            else
            {
                button->Hide(true);
                button->Disable();
            }
            ++buttonIndex;
        }
        ResolveRef<Glacier::ZGEOM>(m_rSelectionList)->Hide(false);
        ResolveRef<Glacier::ZCAMERA>(m_rMapCamera)->DeactivateCam();
        ResolveRef<Glacier::ZCAMERA>(m_rIconCamera)->DeactivateCam();
        m_bMapListOpen = true;
    }

    void CIngameMap::UpdateMapPosition(float x, float y, float scale, bool centerMouse)
    {
        // VERIFIED WITH PC AT 0x665550
        auto* mapCamera = ResolveRef<Glacier::ZGEOM>(m_rMapCamera);
        auto* iconCamera = ResolveRef<Glacier::ZGEOM>(m_rIconCamera);
        auto* referenceCamera = ResolveRef<Glacier::ZGEOM>(m_rReferenceCamera);
        if (!m_bShowingLegend)
        {
            if (x < m_vZoomPanMin.x) x = m_vZoomPanMin.x;
            if (y < m_vZoomPanMin.z) y = m_vZoomPanMin.z;
            if (x > m_vZoomPanMax.x) x = m_vZoomPanMax.x;
            if (y > m_vZoomPanMax.z) y = m_vZoomPanMax.z;
            if (scale < m_vZoomPanMin.y) scale = m_vZoomPanMin.y;
            if (scale > m_vZoomPanMax.y) scale = m_vZoomPanMax.y;
        }

        Glacier::ZVector3 position{x, scale * 8.0f, y};
        const Glacier::ZMat3x3 orientation{
            0.0f, -1.0f, 0.0f,
            0.0f, 0.0f, 1.0f,
            1.0f, 0.0f, 0.0f};
        mapCamera->SetMat(orientation);
        iconCamera->SetMat(orientation);
        if (m_rReferenceMap)
            referenceCamera->SetMat(orientation);
        Glacier::g_pGameData->m_pSoundDef_OSD->m_bEnsureOneChannel = false;
        m_v2MapPosition = {x, y};
        if (scale == m_fCurrentScale)
        {
            mapCamera->SetPos(position);
            iconCamera->SetPos(position);
            if (m_rReferenceMap)
                referenceCamera->SetPos(position);
            m_fScalePul = 1.0f;
        }
        else
        {
            Glacier::g_pGameData->m_pSoundDef_OSD->PlaySound(6);
            mapCamera->GetLocalPoint(position);
            m_vOldCamPos = Glacier::ZVector3{};
            mapCamera->GetRootPoint(m_vOldCamPos);
            if (centerMouse)
            {
                const Glacier::ZVector2 mousePosition{
                    static_cast<float>(Glacier::g_pSysInterface->m_lResolution[0] >> 1),
                    static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1] >> 1)};
                GetSystem()->SetMousePos(mousePosition);
            }
            auto* zoomBox = ResolveRef<Glacier::ZGEOM>(m_rZoomBox);
            m_vOldZoomBoxPos = {
                m_v2MousePosition.x + zoomBox->Cen().x,
                m_v2MousePosition.y + zoomBox->Cen().y,
                zoomBox->Pos().z};
            zoomBox->Hide(false);
            zoomBox->SetPos(m_vOldZoomBoxPos);
            m_fScalePul = 0.0f;
            m_fZoomBoxStartScale = 0.0f;
            m_fZoomBoxEndScale = 5.7599998f;
            if (scale > m_fCurrentScale)
            {
                const float startScale = m_fZoomBoxStartScale;
                m_fZoomBoxStartScale = m_fZoomBoxEndScale;
                m_fZoomBoxEndScale = startScale;
            }
            m_fCurrentScale = scale;
        }
        if (Glacier::g_pGameData->m_pSoundDef_OSD)
            Glacier::g_pGameData->m_pSoundDef_OSD->m_bEnsureOneChannel = true;
    }

    void CIngameMap::UpdateIconPositions(float scale)
    {
        // VERIFIED WITH PC AT 0x667570
        m_pDraw->m_fScale = scale;
        Glacier::ZHash<int, CMapIconDraw::SMatPos> history(256);
        for (uint32_t i = 0; i < m_pDraw->m_Icons.Count(); ++i)
        {
            const auto* icon = m_pDraw->m_Icons.Get(i);
            history.Put(static_cast<int>(icon->m_rBaseGeom), icon->m_sLastPos, true);
        }
        m_pDraw->Clear();
        auto* map = m_pCurrentMap;

        Glacier::RefRun run;
        m_rtIcons.RunInitNxtRef(&run);
        for (SIconInstance* icon = NextRecord<SIconInstance>(m_rtIcons, run); icon; icon = NextRecord<SIconInstance>(m_rtIcons, run))
        {
            if (!IsIconVisible(icon, map))
                continue;
            auto ref = icon->rGeomObj;
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (geom && geom->IsDerivedFrom<Glacier::ZItem>())
            {
                auto* owner = static_cast<Glacier::ZItem*>(geom)->GetItemOwner();
                const auto ownerRef = Glacier::ZGeomBuffer::Instance().GeomPtrToRef(owner);
                if (ownerRef)
                    ref = ownerRef;
            }
            auto* destination = m_pDraw->AddIcon(icon->iIconIndex, ref);
            if (const auto* previous = history.Get(static_cast<int>(ref)))
                destination->m_sLastPos = *previous;
            else
                Glacier::ZGEOM::RefToPtr(ref)->GetRootTM(destination->m_sLastPos.mPos, destination->m_sLastPos.vPos);
        }

        m_rtTexts.RunInitNxtRef(&run);
        for (SMapText* text = NextRecord<SMapText>(m_rtTexts, run); text; text = NextRecord<SMapText>(m_rtTexts, run))
        {
            if (IsIconVisible(text, map))
                m_pDraw->AddText(text);
        }
    }

    bool CIngameMap::IsIconVisible(const SIconBase* icon, SMapGroup* mapGroup)
    {
        // VERIFIED WITH PC AT 0x6670E0
        auto* geom = Glacier::ZGEOM::RefToPtr(icon->rGeomObj);
        if (!geom)
            return false;
        if (geom->IsDerivedFrom<Glacier::ZItem>() || geom->IsDerivedFrom<Glacier::ZItemWeapon>())
        {
            if (auto* owner = static_cast<Glacier::ZItem*>(geom)->GetItemOwner())
                geom = owner;
        }
        if ((geom->Control() & 0x400) != 0 || !icon->bVisible)
            return false;
        auto* iconMap = FindMapGroup(geom);
        return iconMap && iconMap->rMapGroup == mapGroup->rMapGroup;
    }

    SMapGroup* CIngameMap::GetCurrentMap() const
    {
        return m_pCurrentMap;
    }

    void CIngameMap::SetCurrentMap(SMapGroup* mapGroup, bool legend)
    {
        // VERIFIED WITH PC AT 0x667CC0
        Glacier::g_pGameData->GetAudioOSDInterface().StopCurrentSound();
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(6);
        CloseMapList();
        m_pCurrentMap = mapGroup;
        auto* group = ResolveRef<Glacier::ZGROUP>(mapGroup->rMapGroup);
        ZASSERT(group && group->IsDerivedFrom<Glacier::ZGROUP>());
        m_pDraw->Hide(false);
        Glacier::ZVector3 center;
        Glacier::ZVector3 size;
        group->GetCen(center);
        group->GetRootPoint(center);
        group->GetSize(size);
        group->GetRootVect(size);
        if (auto* legendButton = ResolveRef<Glacier::ZGROUP>(m_rLegendButton))
        {
            ZASSERT(legendButton->IsDerivedFrom<Glacier::ZGROUP>());
            const char* text = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                "/AllLevels/Map", legend ? "Legend_Back_PC" : "Legend_PC");
            InsertMapIcons(legendButton, text);
        }
        if (mapGroup->rMapGroup)
        {
            ResolveRef<Glacier::ZCAMERA>(m_rMapCamera)->SetCameraRoot(mapGroup->rMapGroup);
            ResolveRef<Glacier::ZGEOM>(m_rIconCamera);
        }
        auto* referenceCamera = ResolveRef<Glacier::ZCAMERA>(m_rReferenceCamera);
        m_bShowingLegend = legend;
        legend ? referenceCamera->DeactivateCam() : referenceCamera->ActivateCam();
        const double length = std::sqrt(
            static_cast<double>(size.z) * size.z + static_cast<double>(size.x) * size.x + static_cast<double>(size.y) * size.y);
        UpdateMapPosition(center.x, center.z, static_cast<float>(legend ? length * 1.3f : length + length), false);
        m_fScalePul = 0.9999f;
        ResolveRef<Glacier::ZGEOM>(m_rZoomBox)->Hide(true);
        auto* title = ResolveRef<Glacier::ZCHAROBJ>(m_rCurrentMapTitle);
        ZASSERT(title && title->IsDerivedFrom<Glacier::ZCHAROBJ>());
        title->SetTextId("", mapGroup->szName);
        PositionUpdate();
    }

    SMapGroup* CIngameMap::FindMapGroup(Glacier::ZGEOM* geom)
    {
        // VERIFIED WITH PC AT 0x665AB0
        Glacier::ZGEOM* owner = geom->BaseGeom()->GetOwnerRoom();
        if (owner == Glacier::g_pSysInterface->m_pEngineData->m_pRoot)
            owner = geom->BaseGeom()->ParentGroup();
        SMapGroup* fallback = nullptr;
        while (owner)
        {
            const Glacier::ZREF ref = owner->GetRef();
            Glacier::RefRun run;
            m_rtGroups.RunInitNxtRef(&run);
            for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
            {
                if (group->rMapGroup == ref)
                    return group;
                if (group->rWorldGroup == ref)
                {
                    fallback = group;
                    break;
                }
            }
            if (fallback)
                break;
            owner = owner->BaseGeom()->ParentGroup();
        }

        Glacier::ZVector3 position{};
        geom->GetRootPoint(position);
        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
        {
            auto* world = ResolveRef<Glacier::ZGEOM>(group->rWorldGroup);
            if (!world)
                continue;
            if (Glacier::cstrcmp(world->Name(), "MapBoxGroup"))
            {
                for (auto* cursor = world->BaseGeom(); cursor; world->RecurGetNext(&cursor))
                {
                    if (!cursor->IsDerivedFrom<Glacier::ZBoxPrimitive>())
                        continue;
                    auto* box = cursor->GetGeom();
                    auto point = position;
                    box->GetLocalPoint(point);
                    if (box->CheckPointInside(point, 0.0f))
                        return group;
                }
            }
            else if (world->IsDerivedFrom<Glacier::ZBoxPrimitive>())
            {
                auto point = position;
                world->GetLocalPoint(point);
                if (world->CheckPointInside(point, 0.0f))
                    return group;
            }
        }
        return fallback;
    }

    void CIngameMap::HideAll()
    {
        // VERIFIED WITH PC AT 0x663870
        if (auto* zoomCursor = ResolveRef<Glacier::ZGEOM>(m_rZoomCursor))
            zoomCursor->Hide(true);
        if (auto* panCursor = ResolveRef<Glacier::ZGEOM>(m_rPanCursor))
            panCursor->Hide(true);
        if (auto* zoomBox = ResolveRef<Glacier::ZGEOM>(m_rZoomBox))
        {
            zoomBox->Hide(true);
            m_mBoxMat = zoomBox->Mat();
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->Hide(true);
        }
        else
        {
            Glacier::mreset(m_mBoxMat.data);
        }

        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
        {
            if (auto* geom = ResolveRef<Glacier::ZGEOM>(group->rMapGroup))
                geom->Hide(true);
            else
                m_rtGroups.RunDelRef(&run);
        }

        m_rtButtons.RunInitNxtRef(&run);
        for (auto* ref = m_rtButtons.RunNxtRefPtr(&run); ref; ref = m_rtButtons.RunNxtRefPtr(&run))
        {
            auto* button = ResolveRef<Glacier::ZGEOM>(*ref);
            ZASSERT(button);
            button->Hide(true);
        }
    }

    void CIngameMap::SetButtonTextId(uint32_t buttonIndex, const char* textId)
    {
        // Source-level wrapper for the label loop in PC InitMapButtons.
        SetMapButtonText(ResolveRef<Glacier::ZBUTTON>(m_rtButtons.GetRefNr(buttonIndex)), textId);
    }

    void CIngameMap::InitZoomPanLimits()
    {
        // VERIFIED WITH PC AT 0x664DA0
        Glacier::ZVector3 minimum{1.0e38f, 1.0e38f, 1.0e38f};
        Glacier::ZVector3 maximum{-1.0e38f, -1.0e38f, -1.0e38f};
        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
        {
            auto* geom = ResolveRef<Glacier::ZGEOM>(group->rMapGroup);
            if (!geom)
            {
                m_rtGroups.RunDelRef(&run);
                continue;
            }
            const auto matrix = geom->Mat();
            geom->SetMat(matrix);
            Glacier::ZVector3 center;
            Glacier::ZVector3 size;
            geom->GetCen(center);
            geom->GetSize(size);
            geom->GetRootPoint(center);
            geom->GetRootVect(size);
            const Glacier::ZVector3 upper = center + size;
            const Glacier::ZVector3 lower = center - size;
            if (maximum.x < upper.x) maximum.x = upper.x;
            if (maximum.y < upper.y) maximum.y = upper.y;
            if (maximum.z < upper.z) maximum.z = upper.z;
            if (minimum.x > lower.x) minimum.x = lower.x;
            if (minimum.y > lower.y) minimum.y = lower.y;
            if (minimum.z > lower.z) minimum.z = lower.z;
        }

        const double width = static_cast<double>(maximum.x) - minimum.x;
        const double depth = static_cast<double>(maximum.z) - minimum.z;
        m_vZoomPanMin = {minimum.x, 2000.0f, minimum.z};
        m_vZoomPanMax.x = static_cast<float>(minimum.x + width);
        m_vZoomPanMax.z = static_cast<float>(minimum.z + depth);
        m_vZoomPanMax.y = static_cast<float>(width);
        if (depth > width)
            m_vZoomPanMax.y = static_cast<float>(depth);
        if (width > m_vZoomPanMax.y)
            m_vZoomPanMax.y = static_cast<float>(width);
        if (m_vZoomPanMax.y < 8000.0f)
            m_vZoomPanMax.y = 8000.0f;
        ResolveRef<Glacier::ZCAMERA>(m_rMapCamera)->SetFar(m_vZoomPanMax.y * 32.0f);
        auto* iconCamera = ResolveRef<Glacier::ZCAMERA>(m_rIconCamera);
        ZASSERT(iconCamera && iconCamera->IsDerivedFrom<Glacier::ZCAMERA>());
        iconCamera->SetFar(m_vZoomPanMax.y * 32.0f);
    }

    void CIngameMap::ScaleSubs()
    {
        // VERIFIED WITH PC AT 0x666720
        const Glacier::ZVector2 previousScale = m_v2SubScale;
        m_v2SubScale.x = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->m_lResolution[0]) * 0.0015625f);
        const double scaledHeight = static_cast<double>(Glacier::g_pSysInterface->m_lResolution[1]) * 0.002232143f;
        m_v2SubScale.y = static_cast<float>(scaledHeight);
        const float scaleX = static_cast<float>(static_cast<double>(m_v2SubScale.x) / previousScale.x);
        const float scaleY = static_cast<float>(scaledHeight / previousScale.y);

        ZASSERT(m_pBaseGeom);
        auto* geom = m_pBaseGeom->BaseGeom();
        while (geom)
        {
            if (geom->IsDerivedFrom<Glacier::ZWINGROUP>()
                && !Glacier::cstrcmp(geom->m_Name ? geom->m_Name : "<NONAME>", "NOMOVE"))
            {
                Glacier::ZVector3 position;
                geom->GetPos(position);
                position.x = static_cast<float>(std::floor(static_cast<double>(position.x) * scaleX));
                position.y = static_cast<float>(std::floor(static_cast<double>(position.y) * scaleY));
                if (geom->IsDerivedFrom<Glacier::ZCONTROL>())
                {
                    const int id = static_cast<Glacier::ZCONTROL*>(geom->GetGeom())->GetControlId();
                    if (id > 0 && (id <= 2 || id == 4))
                        position.y = static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1] - 36);
                }
                geom->SetPos(position.Get());
            }
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->RecurGetNext(&geom);
        }

        const int height = Glacier::g_pSysInterface->m_lResolution[1];
        const int width = Glacier::g_pSysInterface->m_lResolution[0];
        ZASSERT(m_pBaseGeom);
        auto* backLightGeom = static_cast<Glacier::ZWINDOW*>(m_pBaseGeom)->FindGeom("BackLight", nullptr);
        ZASSERT(m_pBaseGeom);
        auto* borderGeom = static_cast<Glacier::ZWINDOW*>(m_pBaseGeom)->FindGeom("Border", nullptr);
        ZASSERT(m_pBaseGeom);
        auto* selectionList = static_cast<Glacier::ZWINDOW*>(m_pBaseGeom)->FindGeom("MapSelectionList", nullptr);
        if (backLightGeom && borderGeom)
        {
            ZASSERT(backLightGeom->IsDerivedFrom<Glacier::ZFRAME>());
            ZASSERT(borderGeom->IsDerivedFrom<Glacier::ZFRAME>());
            ZASSERT(selectionList);
            auto* backLight = static_cast<Glacier::ZFRAME*>(backLightGeom);
            auto* border = static_cast<Glacier::ZFRAME*>(borderGeom);
            backLight->SetSize(width - 60, 0);
            border->SetSize(width - 60, 0);
            const float frameY = static_cast<float>(static_cast<uint32_t>(height - 48));
            backLight->SetPos(0.0f, frameY, 0.0f);
            border->SetPos(0.0f, frameY, 0.0f);
        }
        if (selectionList)
        {
            Glacier::ZVector3 position;
            selectionList->GetPos(position);
            position.y = static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1] - 448);
            selectionList->SetPos(position);
        }

        auto* compass = ResolveRef<Glacier::ZGEOM>(m_rCompass);
        if (compass && compass->IsDerivedFrom<Glacier::ZWINGROUP>())
        {
            const float compassX = static_cast<float>(std::ceil(static_cast<double>(Glacier::g_pSysInterface->m_lResolution[0]) * 0.89f));
            const double compassY = std::ceil(static_cast<double>(Glacier::g_pSysInterface->m_lResolution[1]) * 0.18f);
            const Glacier::ZVector3 position{compassX - 44.0f, static_cast<float>(compassY + 44.0), 0.0f};
            compass->SetPos(position);
        }
    }

    void CIngameMap::ShowMouse(bool show)
    {
        // VERIFIED WITH PC AT 0x664FD0
        GetSystem()->SetShowMouse(true);
        int mouseCameraRef = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("Mousecam", &mouseCameraRef);
        auto* camera = ResolveRef<Glacier::ZCAMERA>(static_cast<Glacier::ZREF>(mouseCameraRef));
        if (!camera)
            return;
        ZASSERT(camera->IsDerivedFrom<Glacier::ZCAMERA>());
        show ? camera->ActivateCam() : camera->DeactivateCam();
    }

    DEFINE_ROUT_CLASS(
        CIngameMap,
        ZWINDOW,
        IngameMap,
        32,
        0,
        0x00810894,
        cIngameMapProperties::BackgroundCamera,
        Glacier::ZEventBase);
}
