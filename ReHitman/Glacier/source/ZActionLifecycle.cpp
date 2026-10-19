#include <Glacier/ZAction.h>
#include <Glacier/ZActionController.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>

namespace Glacier
{
    namespace ActionProperties
    {
        static ZEnumEntry Types[] = {
            {nullptr, 0, "AT_PICKUP"}, {&Types[0], 1, "AT_BUTTON"}, {&Types[1], 2, "AT_OPENDOOR"},
            {&Types[2], 3, "AT_CLOSEDOOR"}, {&Types[3], 4, "AT_CLOTHES"}, {&Types[4], 5, "AT_DIALOG"},
            {&Types[5], 6, "AT_GENERIC"}, {&Types[6], 7, "AT_PLACEITEM"}, {&Types[7], 8, "AT_ALWAYSINRANGE"},
            {&Types[8], 9, "AT_DRAG"}, {&Types[9], 10, "AT_PICKDOOR"}, {&Types[10], 11, "AT_PEEKHOLE"},
            {&Types[11], 12, "AT_DROPBODY"}, {&Types[12], 13, "AT_CLIMBWINDOW"}, {&Types[13], 14, "AT_CLIMBWALL"},
            {&Types[14], 15, "AT_HIDECLOSET"}, {&Types[15], 16, "AT_GRAB"}, {&Types[16], 17, "AT_RELEASE"},
            {&Types[17], 18, "AT_PUTITEMELEVATOR"}, {&Types[18], 19, "AT_JUMPBALCONY"}, {&Types[19], 20, "AT_PLACEBOMB"},
            {&Types[20], 21, "AT_ACTIONKILL"}, {&Types[21], 22, "AT_USESWITCH"}, {&Types[22], 23, "AT_HIDEBODYTABLE"},
            {&Types[23], 24, "AT_OPENLID"}, {&Types[24], 25, "AT_CLOSELID"}, {&Types[25], 26, "AT_RETRIEVEITEM"},
            {&Types[26], 27, "AT_PLACE_NOINIT"}, {&Types[27], 28, "AT_PICKUP_NOINIT"}, {&Types[28], 29, "AT_OPERATEDOOR"},
            {&Types[29], 30, "AT_BODYCONTAINER"}, {&Types[30], 31, "AT_USEKEYCARD"}, {&Types[31], 32, "AT_CLIMBHATCH"},
            {&Types[32], 33, "AT_STRANGELINELEVATOR"}, {&Types[33], 34, "AT_ELEVATORBUTTON"},
            {&Types[34], 35, "AT_PLACEITEMTOPOS"}, {&Types[35], 36, "AT_HMUSEWEAPONSTORAGE"},
            {&Types[36], 37, "AT_BREAKUTILBOX"}, {&Types[37], 38, "AT_USELIGHTSWITCH"},
            {&Types[38], 39, "AT_USEFIREALARM"}, {&Types[39], 40, "AT_SURRENDWEAPON"},
            {&Types[40], 41, "AT_STEALTAPE"}, {&Types[41], 42, "AT_LAST"}
        };
        static ZEnumInfo TypeInfo{&Types[42], "EActionType", sizeof(EActionType)};
        static RTP::ZDataProperty<ZGEOMREF> UserData{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZAction, UserData))};
        static RTP::ZDataProperty<ZRTString> ActionName{
            .m_Node = {.m_Next = UserData, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZAction, m_szActionName)};
        static RTP::ZDataProperty<ZRTString> OriginalName{
            .m_Node = {.m_Next = ActionName, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZAction, m_szOriginalString)};
        static RTP::ZDataProperty<ZMsg> ShowMessage{
            .m_Node = {.m_Next = OriginalName, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZAction, m_msgActionShow))};
        static RTP::ZDataProperty<ZMsg> HideMessage{
            .m_Node = {.m_Next = ShowMessage, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZAction, m_msgActionHide))};
        static RTP::ZDataProperty<int32_t> Control{
            .m_Node = {.m_Next = HideMessage, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int32_t*>(CLASS_PROPERTY(ZAction, m_lActionControl))};
        static RTP::ZDataProperty<bool> HitmanReceiver{
            .m_Node = {.m_Next = Control, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZAction, m_bHitmanReceiver)};
        static RTP::ZDataProperty<int32_t> Range{
            .m_Node = {.m_Next = HitmanReceiver, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZAction, m_lRange)};
        static RTP::ZDataProperty<int32_t> Priority{
            .m_Node = {.m_Next = Range, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZAction, m_lPriority)};
        static RTP::ZDataProperty<ZGEOMREF> Receiver{
            .m_Node = {.m_Next = Priority, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZAction, m_rReceiver))};
        static RTP::ZDataProperty<ZMsg> Message{
            .m_Node = {.m_Next = Receiver, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZAction, m_msgMessage))};
        static RTP::ZEnumProperty Type{{Message, nullptr, 3}, &RTP::VirtualTables::Enum,
            CLASS_PROPERTY(ZAction, m_eType), &TypeInfo};
        // PC 0x8171E8 / 0x816A60: level-only accessors precede the enum node.
        static RTP::ZVirtualProperty<bool> Visible{
            .m_Node = {.m_Next = Type, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZAction::GetVisible,
            .m_Set = &ZAction::SetVisible};
        static RTP::ZVirtualProperty<ZRTString> LocalizedName{
            .m_Node = {.m_Next = Visible, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZRTString,
            .m_Get = &ZAction::GetActionName,
            .m_Set = &ZAction::SetActionName};
    }
    DEFINE_ROUT_CLASS_NAMED(ZAction, ZGEOM, Action, 32, 0, 0x811EE8,
        ActionProperties::LocalizedName, ZEventBase, nullptr);

    namespace
    {
        ZMessageResolver GetActionList{"Action_GetActionList"}; // PC resolver 0x99CDA0.
    }
    void ZAction::GetActionName(ZRTString&)
    {
        // PC 0x4636F0: level-file export is unsupported.
        ZASSERT(false);
    }
    void ZAction::SetActionName(const ZRTString& name)
    {
        // PC 0x52CEF0: preserve the resource key separately from its localized text.
        const char* original = name.c_str();
        const char* localized = original;
        if (original && *original)
            localized = g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", original);
        SetNames(localized, original);
    }
    void ZAction::GetVisible(bool& visible)
    {
        visible = (m_lActionControl & 1u) == 0;
    }
    void ZAction::SetVisible(const bool& visible)
    {
        // PC 0x52AEE0 only sets the hide bit; true does not clear existing state.
        if (!visible)
            m_lActionControl |= 1u;
    }
    const RTP::ZPropertyInfo& ZAction::GetProperties() const { return Info; }
    bool ZAction::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZBaseConRout::PostLoad(stream);
        if (stream.TestStreamFilter(1u) && m_bHitmanReceiver)
            m_rReceiver = g_pGameData->GetPlayer(0)->GetRef();
        return result;
    }
    void ZAction::Init()
    {
        m_bIsMaster = false;
        m_lChanged = 3;
        m_lActionControl = 2;
        auto* owner = GetGeom();
        m_bIsItem = owner->IsDerivedFrom<ZItem>();
        m_bColi2Enabled = (owner->BaseGeom()->m_lControl & 2u) != 0;
        ZActionController::GetCurrentController(true);
        auto* actions = reinterpret_cast<ActionArray*>(GetActionArray());
        ZAction* self = this;
        ZASSERT(actions->Find(&self) == -1);
        actions->Push(this);
        if (m_bIsMaster)
            ZActionController::GetCurrentController(true)->Add(this);
        if (m_bIsInitialized)
            SendActionChange(reinterpret_cast<void*>(static_cast<uintptr_t>(1)));
    }
    void ZAction::Init2() { m_bIsInitialized = true; }
    void ZAction::PostInit()
    {
        m_bColi2Enabled = (GetGeom()->BaseGeom()->m_lControl & 2u) != 0;
        if (m_bIsMaster) m_pActiveActionArray = &m_ActionArray;
    }
    int ZAction::Command(ZMSGID command, ZDATA data)
    {
        if (GetActionList == command)
        {
            if (m_pActiveActionArray && data) *static_cast<ActionArray**>(data) = m_pActiveActionArray;
            return 0;
        }
        if (s_msgRemove == command) { Remove(); return 0; }
        if (command == m_msgActionHide) m_lActionControl |= 1u;
        else if (command == m_msgActionShow) m_lActionControl &= ~1u;
        if (!m_bIsInitialized) Init2();
        if (!m_bIsMaster) return 0;
        if (s_msgCharacterEnterRange == command) { DisableActions(static_cast<ZGEOM*>(data)); return 0; }
        if (s_msgCharacterLeaveRange == command) { EnableActions(static_cast<ZGEOM*>(data)); return 0; }
        const bool enable = s_msgEnableAction == command;
        if (enable || s_msgDisableAction == command)
        {
            const char* name = static_cast<const char*>(data);
            auto* actions = reinterpret_cast<ActionArray*>(GetActionArray());
            for (uint32_t index = 0; index < actions->Count(); ++index)
            {
                auto* action = *actions->Get(index);
                const char* original = action->m_szOriginalString.c_str();
                if (!name || !*name || (original && strcasecmp(name, original) == 0))
                {
                    if (enable) action->m_lActionControl &= ~4u;
                    else action->m_lActionControl |= 4u;
                }
            }
            return 0;
        }
        if (s_msgGetNearObjects == command) { ZASSERT(false); return 0; } // Native explicit trap.
        if (s_msgRemoveNamedAction == command && data)
        {
            auto* actions = reinterpret_cast<ActionArray*>(GetActionArray());
            for (uint32_t index = 0; index < actions->Count(); ++index)
            {
                auto* action = *actions->Get(index);
                const char* name = action->m_szActionName.c_str();
                if (name && strcasecmp(static_cast<const char*>(data), name) == 0) action->SafeDelete();
            }
        }
        return 0;
    }
    void ZAction::End()
    {
        auto* controller = ZActionController::GetCurrentController(false);
        if (controller) controller->Remove(this);
        if (m_pActiveActionArray)
        {
            ZAction* self = this;
            const int32_t index = m_pActiveActionArray->Find(&self);
            ZASSERT(index != -1);
            m_pActiveActionArray->Remove(static_cast<uint32_t>(index));
        }
        if (!m_bIsMaster)
        {
            if (m_pActiveActionArray)
            {
                for (uint32_t index = 0; index < m_pActiveActionArray->Count(); ++index)
                {
                    auto* action = *m_pActiveActionArray->Get(index);
                    if (action->m_bIsMaster) { action->m_lChanged = 3; break; }
                }
            }
        }
        else
        {
            ZASSERT(m_pActiveActionArray == &m_ActionArray);
            if (!m_ActionArray.IsEmpty())
            {
                auto* next = *m_ActionArray.Get(0);
                next->m_bIsMaster = true;
                if (controller) controller->Add(next);
                next->m_NearObjects = m_NearObjects;
                next->m_lChanged = 3;
                next->m_ActionArray = m_ActionArray;
                auto* owner = GetGeom();
                if (reinterpret_cast<std::intptr_t>(owner->m_pExData) != -2)
                {
                    auto& events = owner->m_pExData->_Events;
                    ZGeomEventListBuffers::ValueRun run{};
                    events.InitValueRun(run);
                    auto reference = events.GetValueFromValueRun(run);
                    while (!run.m_bFin)
                    {
                        auto* event = ZEventBase::RefToPtr(reference);
                        if (event && event->EventName() && std::strcmp(event->EventName(), "Action") == 0)
                            static_cast<ZAction*>(event)->m_pActiveActionArray = &next->m_ActionArray;
                        events.NextValueRun(run);
                        reference = events.GetValueFromValueRun(run);
                    }
                }
            }
            else
            {
                m_bIsMaster = false;
                m_pActiveActionArray = nullptr;
                auto* owner = GetGeom();
                const auto leave = g_pEngineData->RegisterZMsg("MSG_LEAVEITEMRANGE", 0, __FILE__, __LINE__);
                for (uint32_t index = 0; index < m_NearObjects.Count(); ++index)
                    owner->SendCommand(*m_NearObjects.Get(index), leave,
                        reinterpret_cast<void*>(static_cast<uintptr_t>(owner->GetRef())));
                auto* root = g_pSysInterface->m_pEngineData->m_pRoot;
                if (!root) return;
                if (auto* objects = static_cast<ZLIST*>(root->FindGeom("ActionObjects", nullptr)))
                {
                    const auto reference = owner->GetRef();
                    if (objects->m_pZList && objects->m_pZList->Exists(reference)) objects->RemoveGeomById(reference);
                }
                if (!m_bColi2Enabled) owner->BaseGeom()->SetControl(0, 2u);
            }
        }
        m_szActionName.Cleanup();
        m_szOriginalString.Cleanup();
    }
    void ZAction::EditorCommand(ZMSGID, ZDATA) { ZASSERT(false); }
}
