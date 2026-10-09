#include <BloodMoney/Game/CIngameMap.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace
    {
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

        void ExchangeReftabWithData(Glacier::ISerializerStream& stream, bool saving, Glacier::REFTAB& table)
        {
            uint32_t byteSize = table.GetEleSize() * sizeof(uint32_t);
            uint32_t count = static_cast<uint32_t>(table.Count());
            stream.Exchange("Size", byteSize);
            stream.Exchange("Count", count);

            if (saving)
            {
                Glacier::RefRun run;
                table.RunInitNxtRef(&run);
                for (uint32_t* data = table.RunNxtRefPtr(&run); data; data = table.RunNxtRefPtr(&run))
                    stream.ExchangeRaw(stream.GetToken("Data"), data, byteSize);
                return;
            }

            ZASSERT(byteSize == table.GetEleSize() * sizeof(uint32_t));
            table.Clear();
            for (uint32_t i = 0; i < count; ++i)
            {
                uint8_t raw[256]{};
                ZASSERT(byteSize < sizeof(raw));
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
        , m_fMouseDownTime(8000.0f)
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
        m_fCurrentScale = 0.0f;
        m_fScalePul = 0.0f;
        m_v2SubScale = {};
        m_v2MouseStartPosition = {};

        if (Glacier::g_pGameData)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_IngameMap = this;
    }

    CIngameMap::~CIngameMap()
    {
        if (Glacier::g_pGameData)
        {
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (gameData->m_IngameMap == this)
                gameData->m_IngameMap = nullptr;
        }
    }

    bool CIngameMap::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZSerializable::PostLoad(stream);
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
        return Info;
    }

    void CIngameMap::CopyData(const Glacier::ZEventBase*)
    {
    }

    void CIngameMap::PostInit()
    {
        if (Glacier::Action::instance)
            Glacier::Action::instance->AddBindings("MapLegend,MapSelect,MapCameraLeft,MapCameraRight,MapCameraUp,MapCameraDown,MapMoveUp,MapMoveDown,MapPrev,MapNext,Menu,Map");
    }

    void CIngameMap::Init2()
    {
        m_v2MousePosition = {};
        if (auto* background = ResolveRef<Glacier::ZGROUP>(m_rBackgroundGroup))
            background->SetGroupControl(0x400, 0);
        if (auto* overlay = ResolveRef<Glacier::ZGROUP>(m_rOverlayGroup))
            overlay->SetGroupControl(0x400, 0);

        HideAll();
        InitMapButtons();
        if (auto* zoomBox = ResolveRef<Glacier::ZGEOM>(m_rZoomBox))
        {
            zoomBox->Hide(true);
            zoomBox->SetMoving(true);
        }

        m_v2SubScale.x = 1.0f;
        m_v2SubScale.y = 1.0f;
        ScaleSubs();

        int drawRef = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("rmapicondraw", &drawRef);
        m_pDraw = ResolveRef<CMapIconDraw>(static_cast<Glacier::ZREF>(drawRef));
        ZASSERT(m_pDraw);
        if (m_pDraw)
        {
            Glacier::ZMat3x3 identity;
            Glacier::mreset(identity.data);
            const Glacier::ZVector3 origin{};
            m_pDraw->SetRootTM(identity, origin);
            m_pDraw->MakeActive();
            m_pDraw->SetGeomControl(2, 0);
        }
    }

    void CIngameMap::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        Glacier::ZSerializable::LoadSave(stream, saving);
    }

    void CIngameMap::FrameUpdate()
    {
        if (m_ahMenu.Digital() || m_ahMap.Digital())
        {
            CloseMapList();
            CloseMap();
            return;
        }

        if (Glacier::g_pSysInterface->m_bUseGameController)
        {
            ShowMouse(false);
            if (!m_bShowingLegend)
            {
                const float step = m_fMouseDownTime * (1.0f / 60.0f);
                const float x = m_v2MapPosition.x + (m_ahCamUp.Analog() - m_ahCamDown.Analog()) * step;
                const float y = m_v2MapPosition.y + (m_ahCamRight.Analog() - m_ahCamLeft.Analog()) * step;
                const float scale = m_fCurrentScale - (m_ahMoveUp.Analog() - m_ahMoveDown.Analog()) * step;
                UpdateMapPosition(x, y, scale, true);
                m_fScalePul = 0.9999995f;
            }

            if (m_ahLegend.Digital())
                OnCommand(2);
            if (m_ahSelect.Digital() && !m_bZoom_Pressed)
            {
                m_bMapListOpen ? CloseMapList() : OpenMapList();
                m_bZoom_Pressed = true;
            }
            else if (!m_ahSelect.Digital())
            {
                m_bZoom_Pressed = false;
            }
        }
        else
        {
            ShowMouse(true);
        }

        if (!m_bShowingLegend && !m_bMouseMoving && !m_bMapListOpen && m_iCurrentMapIndexOffset > 0)
        {
            if (m_ahPrev.Digital())
                OnCommand(101 + (m_pCurrentMap->iIndex + m_iCurrentMapIndexOffset - 1) % m_iCurrentMapIndexOffset);
            else if (m_ahNext.Digital())
                OnCommand(101 + (m_pCurrentMap->iIndex + 1) % m_iCurrentMapIndexOffset);
        }

        PositionUpdate();
    }

    void CIngameMap::End()
    {
    }

    bool CIngameMap::OnCommand(uint32_t command)
    {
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
            else if (m_pLegendGroup)
            {
                m_pLastMap = m_pCurrentMap;
                SetCurrentMap(m_pLegendGroup, true);
            }
            return false;
        }
        if (command == 4)
        {
            CloseMap();
            return false;
        }
        if (command < 101 || command > 114 || m_bPan_Pressed)
            return false;

        m_bPan_Pressed = true;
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
        if (push)
        {
            InitZoomPanLimits();
            m_bMapListOpen = false;
            m_bMouseMoving = false;
            m_bPan_Pressed = false;
            m_fScalePul = 0.1f;

            SMapGroup* map = nullptr;
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (m_rHintObject && m_fHintTimeout > Glacier::g_pSysInterface->FrameTime)
                map = FindMapGroup(Glacier::ZGEOM::RefToPtr(m_rHintObject));
            if (!map && gameData && gameData->m_Hitman3)
                map = FindMapGroup(reinterpret_cast<Glacier::ZGEOM*>(gameData->m_Hitman3));
            if (!map)
                map = m_pLegendGroup;
            if (map)
                SetCurrentMap(map, map == m_pLegendGroup);

            if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rBackgroundCamera)) camera->ActivateCam();
            if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rMapCamera)) camera->ActivateCam();
            if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rOverlayCamera)) camera->ActivateCam();
            if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rIconCamera)) camera->ActivateCam();
            if (m_rReferenceMap)
                if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rReferenceCamera)) camera->ActivateCam();

            ActivateFrameUpdate(false);
        }

        ActivateIcons(true);
        if (m_pDraw)
        {
            m_pDraw->m_Icons.Clear();
            m_pDraw->m_Texts.Clear();
        }
        return false;
    }

    bool CIngameMap::OnWindowClose(uint32_t, bool pop)
    {
        if (!pop)
        {
            CloseMapList();
            ActivateIcons(false);
            return false;
        }

        if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rBackgroundCamera)) camera->DeactivateCam();
        if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rMapCamera)) camera->DeactivateCam();
        if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rOverlayCamera)) camera->DeactivateCam();
        if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rIconCamera)) camera->DeactivateCam();
        if (m_rReferenceMap)
            if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rReferenceCamera)) camera->DeactivateCam();

        DeactivateFrameUpdate();
        HideAll();
        CloseMapList();
        ActivateIcons(false);
        ShowMouse(false);
        if (m_pDraw)
            m_pDraw->Hide(true);
        return false;
    }

    bool CIngameMap::OnKeyDown(uint32_t key)
    {
        if (key == 136)
        {
            m_v2MouseStartPosition = m_v2MousePosition;
            m_bMouseMoving = false;
            m_bLMouseDown = true;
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
        if (name && _stricmp(name, "REFERENCE") == 0)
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

        SMapGroup* group = AddRecord<SMapGroup>(m_rtGroups, mapGroup);
        group->rWorldGroup = mapGroup;
        group->rMapGroup = worldGroup;
        group->szName = name;
        group->iIndex = index;
        ZASSERT(m_rtGroups.GetRefNr(m_rtGroups.Count() - 1) == mapGroup);
    }

    void CIngameMap::OpenMap()
    {
        ZASSERT(m_pBaseGeom);
        GetSystem()->PushWindow(static_cast<Glacier::ZWINDOW*>(m_pBaseGeom));
    }

    void CIngameMap::CloseMap()
    {
        GetSystem()->PopWindow();
    }

    void CIngameMap::AddIcon(SIconInstance* icon, bool)
    {
        if (!icon || GetIcon(icon->rGeomObj))
            return;
        SIconInstance* destination = AddRecord<SIconInstance>(m_rtIcons, icon->rGeomObj);
        *destination = *icon;
    }

    SIconInstance* CIngameMap::GetIcon(uint32_t geomRef)
    {
        Glacier::RefRun run;
        m_rtIcons.RunInitNxtRef(&run);
        for (SIconInstance* icon = NextRecord<SIconInstance>(m_rtIcons, run); icon; icon = NextRecord<SIconInstance>(m_rtIcons, run))
            if (icon->rGeomObj == geomRef)
                return icon;
        return nullptr;
    }

    void CIngameMap::RemoveIcon(SIconInstance* icon)
    {
        if (!icon)
            return;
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
        if (!text)
            return nullptr;
        RemoveText(text);
        SMapText* destination = AddRecord<SMapText>(m_rtTexts, text->rGeomObj);
        *destination = *text;
        return destination;
    }

    void CIngameMap::RemoveText(const SMapText* text)
    {
        if (!text)
            return;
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
        m_rHintObject = hintObject;
        m_fHintTimeout.secs = Glacier::g_pSysInterface->FrameTime.secs + 3 * 1024;
        if (m_pBaseGeom)
        {
            const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("MSG_DISPLAYINFO", 0, __FILE__, __LINE__);
            m_pBaseGeom->SendCommand(message, nullptr, nullptr);
        }
    }

    void CIngameMap::LoadSaveSelfOnly(Glacier::ISerializerStream& stream, bool saving)
    {
        ExchangeReftabWithData(stream, saving, m_rtIcons);
        ExchangeReftabWithData(stream, saving, m_rtTexts);

        uint32_t mapGroup = saving && m_pCurrentMap ? m_pCurrentMap->rMapGroup : 0;
        uint32_t worldGroup = saving && m_pCurrentMap ? m_pCurrentMap->rWorldGroup : 0;
        stream.Exchange("rMapGroup", mapGroup);
        stream.Exchange("rWorldGroup", worldGroup);
        if (!saving)
        {
            m_rTmpMapGroup = mapGroup;
            m_rTmpWorldGroup = worldGroup;
            ReassignCurrentMapAfterLoad();
        }
    }

    void CIngameMap::ReassignCurrentMapAfterLoad()
    {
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
                m_rTmpMapGroup = 0;
                m_rTmpWorldGroup = 0;
                return;
            }
        }
    }

    void CIngameMap::GetLegendGroup(Glacier::ZGEOMREF& group)
    {
        group.m_Value = m_pLegendGroup ? m_pLegendGroup->rMapGroup : 0;
    }

    void CIngameMap::SetLegendGroup(const Glacier::ZGEOMREF& groupRef)
    {
        m_pLegendGroup = AddRecord<SMapGroup>(m_rtGroups, 0);
        std::memset(m_pLegendGroup, 0, sizeof(*m_pLegendGroup));
        m_pLegendGroup->iIndex = static_cast<uint32_t>(-1);
        m_pLegendGroup->szName = "AllLevels/Map/Legend";

        auto* group = ResolveRef<Glacier::ZGROUP>(groupRef.m_Value);
        if (!group)
            return;
        ZASSERT(group->IsDerivedFrom<Glacier::ZGROUP>());
        m_pLegendGroup->rMapGroup = group->GetRef();
    }


    void CIngameMap::PositionUpdate()
    {
        const float height = m_fCurrentScale * 8.0f;
        if (m_fScalePul != 1.0f)
        {
            m_fScalePul = Minimum(1.0f, m_fScalePul + Glacier::g_pSysInterface->ActualFrameTimeDelta() * 3.0f);
            Glacier::ZVector3 position{
                m_vOldCamPos.x + (m_v2MapPosition.x - m_vOldCamPos.x) * m_fScalePul,
                m_vOldCamPos.y + (height - m_vOldCamPos.y) * m_fScalePul,
                m_vOldCamPos.z + (m_v2MapPosition.y - m_vOldCamPos.z) * m_fScalePul};
            if (auto* mapCamera = ResolveRef<Glacier::ZGEOM>(m_rMapCamera)) mapCamera->SetPos(position);
            if (auto* iconCamera = ResolveRef<Glacier::ZGEOM>(m_rIconCamera)) iconCamera->SetPos(position);
            if (m_rReferenceMap)
                if (auto* referenceCamera = ResolveRef<Glacier::ZGEOM>(m_rReferenceCamera)) referenceCamera->SetPos(position);
            if (m_fScalePul >= 1.0f)
                if (auto* zoomBox = ResolveRef<Glacier::ZGEOM>(m_rZoomBox)) zoomBox->Hide(true);
        }
        UpdateIconPositions(std::pow(height, 0.65f) / 96.0f);
    }

    void CIngameMap::ActivateIcons(bool active)
    {
        auto* group = ResolveRef<Glacier::ZGROUP>(m_rIconGroup);
        ZASSERT(group);
        if (!group)
            return;
        active ? group->MakeActive() : group->MakeInactive();
    }

    void CIngameMap::InitMapButtons()
    {
        uint32_t buttonIndex = 0;
        Glacier::RefRun run;
        m_rtGroups.RunInitPrevRef(&run);
        for (SMapGroup* group = reinterpret_cast<SMapGroup*>(m_rtGroups.RunPrevRefPtr(&run)); group;
             group = reinterpret_cast<SMapGroup*>(m_rtGroups.RunPrevRefPtr(&run)))
        {
            if (group == m_pLegendGroup)
                continue;
            SetButtonTextId(buttonIndex, group->szName);
            if (++buttonIndex >= static_cast<uint32_t>(m_rtButtons.Count()))
                break;
        }
        for (; buttonIndex < static_cast<uint32_t>(m_rtButtons.Count()); ++buttonIndex)
            if (auto* button = ResolveRef<Glacier::ZGEOM>(m_rtButtons.GetRefNr(buttonIndex))) button->Hide(true);
    }

    void CIngameMap::MapZoomIn()
    {
        if (!m_bMouseInside || m_fCurrentScale >= m_vZoomPanMax.z - 0.00012207031f)
            return;
        UpdateMapPosition(
            m_v2MousePosition.x * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.x,
            m_v2MousePosition.y * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.y,
            m_fCurrentScale * 2.0f,
            true);
    }

    void CIngameMap::MapZoomOut()
    {
        if (!m_bMouseInside || m_fCurrentScale <= m_vZoomPanMin.z + 0.00012207031f)
            return;
        UpdateMapPosition(
            m_v2MousePosition.x * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.x,
            m_v2MousePosition.y * m_fCurrentScale * 0.0019230769f + m_v2MapPosition.y,
            m_fCurrentScale * 0.5f,
            true);
    }

    void CIngameMap::MapMove()
    {
        if (!m_bLMouseDown)
            return;
        const Glacier::ZVector2 delta{
            m_v2MousePosition.x - m_v2MouseStartPosition.x,
            m_v2MousePosition.y - m_v2MouseStartPosition.y};
        if (std::sqrt(delta.x * delta.x + delta.y * delta.y) <= 1.0f)
            return;
        m_bMouseMoving = true;
        UpdateMapPosition(
            m_v2MapPosition.x - delta.x * m_fCurrentScale * 0.0023809525f,
            m_v2MapPosition.y - delta.y * m_fCurrentScale * 0.0023809525f,
            m_fCurrentScale,
            true);
        m_v2MouseStartPosition = m_v2MousePosition;
    }

    void CIngameMap::CloseMapList()
    {
        if (!m_bMapListOpen)
            return;
        for (uint32_t i = 0; i < static_cast<uint32_t>(m_rtButtons.Count()); ++i)
            if (auto* button = ResolveRef<Glacier::ZGEOM>(m_rtButtons.GetRefNr(i))) button->Hide(true);
        if (auto* selection = ResolveRef<Glacier::ZGEOM>(m_rSelectionList)) selection->Hide(true);
        m_bMapListOpen = false;
    }

    void CIngameMap::OpenMapList()
    {
        InitMapButtons();
        for (uint32_t i = 0; i < static_cast<uint32_t>(m_rtButtons.Count()); ++i)
            if (auto* button = ResolveRef<Glacier::ZGEOM>(m_rtButtons.GetRefNr(i))) button->Hide(false);
        if (auto* selection = ResolveRef<Glacier::ZGEOM>(m_rSelectionList)) selection->Hide(false);
        m_bMapListOpen = true;
    }

    void CIngameMap::UpdateMapPosition(float x, float y, float scale, bool)
    {
        if (!m_bShowingLegend)
        {
            x = Clamp(x, m_vZoomPanMin.x, m_vZoomPanMax.x);
            y = Clamp(y, m_vZoomPanMin.y, m_vZoomPanMax.y);
            scale = Clamp(scale, m_vZoomPanMin.z, m_vZoomPanMax.z);
        }

        m_v2MapPosition.x = x;
        m_v2MapPosition.y = y;
        if (scale == m_fCurrentScale)
        {
            const Glacier::ZVector3 position{x, scale * 8.0f, y};
            if (auto* mapCamera = ResolveRef<Glacier::ZGEOM>(m_rMapCamera)) mapCamera->SetPos(position);
            if (auto* iconCamera = ResolveRef<Glacier::ZGEOM>(m_rIconCamera)) iconCamera->SetPos(position);
            if (m_rReferenceMap)
                if (auto* referenceCamera = ResolveRef<Glacier::ZGEOM>(m_rReferenceCamera)) referenceCamera->SetPos(position);
            m_fScalePul = 1.0f;
            return;
        }

        if (auto* mapCamera = ResolveRef<Glacier::ZGEOM>(m_rMapCamera)) mapCamera->GetRootPoint(m_vOldCamPos);
        m_fScalePul = 0.0f;
        m_fZoomBoxStartScale = 0.0f;
        m_fZoomBoxEndScale = 5.5f;
        if (scale > m_fCurrentScale)
        {
            const float startScale = m_fZoomBoxStartScale;
            m_fZoomBoxStartScale = m_fZoomBoxEndScale;
            m_fZoomBoxEndScale = startScale;
        }
        m_fCurrentScale = scale;
        if (auto* zoomBox = ResolveRef<Glacier::ZGEOM>(m_rZoomBox)) zoomBox->Hide(false);
    }

    void CIngameMap::UpdateIconPositions(float scale)
    {
        if (!m_pDraw || !m_pCurrentMap)
            return;
        m_pDraw->m_fScale = scale;
        m_pDraw->m_Icons.Clear();
        m_pDraw->m_Texts.Clear();

        Glacier::RefRun run;
        m_rtIcons.RunInitNxtRef(&run);
        for (SIconInstance* icon = NextRecord<SIconInstance>(m_rtIcons, run); icon; icon = NextRecord<SIconInstance>(m_rtIcons, run))
        {
            if (IsIconVisible(icon, m_pCurrentMap))
                m_pDraw->AddIcon(icon->iIconIndex, icon->rGeomObj);
        }

        m_rtTexts.RunInitNxtRef(&run);
        for (SMapText* text = NextRecord<SMapText>(m_rtTexts, run); text; text = NextRecord<SMapText>(m_rtTexts, run))
        {
            if (IsIconVisible(text, m_pCurrentMap))
                m_pDraw->AddText(text);
        }
    }

    bool CIngameMap::IsIconVisible(const SIconBase* icon, SMapGroup* mapGroup)
    {
        if (!icon || !icon->bVisible || !mapGroup)
            return false;
        Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(icon->rGeomObj);
        if (!geom || (geom->Control() & 0x400) != 0)
            return false;
        SMapGroup* iconMap = FindMapGroup(geom);
        return iconMap && iconMap->rMapGroup == mapGroup->rMapGroup;
    }

    SMapGroup* CIngameMap::GetCurrentMap() const
    {
        return m_pCurrentMap;
    }

    void CIngameMap::SetCurrentMap(SMapGroup* mapGroup, bool legend)
    {
        if (!mapGroup)
            return;
        CloseMapList();
        m_pCurrentMap = mapGroup;
        m_bShowingLegend = legend;

        auto* group = ResolveRef<Glacier::ZGROUP>(mapGroup->rMapGroup);
        ZASSERT(group);
        if (!group)
            return;

        Glacier::ZVector3 center;
        Glacier::ZVector3 size;
        group->GetCen(center);
        group->GetRootPoint(center);
        group->GetSize(size);
        group->GetRootVect(size);
        const float length = std::sqrt(size.x * size.x + size.y * size.y + size.z * size.z);
        UpdateMapPosition(center.x, center.z, legend ? length * 1.3f : length * 2.0f, false);
        m_fScalePul = 0.999999f;

        if (auto* title = ResolveRef<Glacier::ZCHAROBJ>(m_rCurrentMapTitle))
            title->SetTextId("", mapGroup->szName ? mapGroup->szName : "");
        PositionUpdate();
    }

    SMapGroup* CIngameMap::FindMapGroup(Glacier::ZGEOM* geom)
    {
        if (!geom)
            return nullptr;
        for (Glacier::ZGEOM* owner = geom->Parent(); owner; owner = owner->Parent())
        {
            const Glacier::ZREF ref = owner->GetRef();
            Glacier::RefRun run;
            m_rtGroups.RunInitNxtRef(&run);
            for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
                if (group->rMapGroup == ref || group->rWorldGroup == ref)
                    return group;
        }
        return nullptr;
    }

    void CIngameMap::HideAll()
    {
        const Glacier::ZREF refs[]{m_rBackgroundGroup, m_rOverlayGroup, m_rCompass};
        for (Glacier::ZREF ref : refs)
            if (auto* geom = ResolveRef<Glacier::ZGEOM>(ref)) geom->Hide(true);

        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
            if (auto* geom = ResolveRef<Glacier::ZGEOM>(group->rMapGroup)) geom->Hide(true);

        for (uint32_t i = 0; i < static_cast<uint32_t>(m_rtButtons.Count()); ++i)
            if (auto* button = ResolveRef<Glacier::ZGEOM>(m_rtButtons.GetRefNr(i))) button->Hide(true);
    }

    void CIngameMap::SetButtonTextId(uint32_t buttonIndex, const char* textId)
    {
        if (buttonIndex >= static_cast<uint32_t>(m_rtButtons.Count()))
            return;
        auto* button = ResolveRef<Glacier::ZGEOM>(m_rtButtons.GetRefNr(buttonIndex));
        if (!button)
            return;
        button->Hide(false);
        if (button->IsDerivedFrom<Glacier::ZCHAROBJ>())
            static_cast<Glacier::ZCHAROBJ*>(button)->SetTextId("", textId ? textId : "");
    }

    void CIngameMap::InitZoomPanLimits()
    {
        Glacier::ZVector3 minimum{1.0e38f, 1.0e38f, 1.0e38f};
        Glacier::ZVector3 maximum{-1.0e38f, -1.0e38f, -1.0e38f};
        Glacier::RefRun run;
        m_rtGroups.RunInitNxtRef(&run);
        for (SMapGroup* group = NextRecord<SMapGroup>(m_rtGroups, run); group; group = NextRecord<SMapGroup>(m_rtGroups, run))
        {
            auto* geom = ResolveRef<Glacier::ZGEOM>(group->rMapGroup);
            if (!geom)
                continue;
            Glacier::ZVector3 center;
            Glacier::ZVector3 size;
            geom->GetCen(center);
            geom->GetRootPoint(center);
            geom->GetSize(size);
            geom->GetRootVect(size);
            minimum.x = Minimum(minimum.x, center.x - size.x);
            minimum.y = Minimum(minimum.y, center.z - size.z);
            maximum.x = Maximum(maximum.x, center.x + size.x);
            maximum.y = Maximum(maximum.y, center.z + size.z);
        }

        m_vZoomPanMin = {minimum.x, minimum.y, 8000.0f};
        m_vZoomPanMax = {maximum.x, maximum.y, Maximum(8000.0f, Maximum(maximum.x - minimum.x, maximum.y - minimum.y))};
        if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rBackgroundCamera)) camera->SetFar(m_vZoomPanMax.z * 32.0f);
        if (auto* camera = ResolveRef<Glacier::ZCAMERA>(m_rIconCamera)) camera->SetFar(m_vZoomPanMax.z * 32.0f);
    }

    void CIngameMap::ScaleSubs()
    {
        m_v2SubScale.x = static_cast<float>(Glacier::g_pSysInterface->m_lResolution[0]) / 640.0f;
        m_v2SubScale.y = static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1]) / 448.0f;
    }

    void CIngameMap::ShowMouse(bool show)
    {
        GetSystem()->SetShowMouse(show);
        int mouseCameraRef = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("Mousecam", &mouseCameraRef);
        auto* camera = ResolveRef<Glacier::ZCAMERA>(static_cast<Glacier::ZREF>(mouseCameraRef));
        if (!camera)
            return;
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
