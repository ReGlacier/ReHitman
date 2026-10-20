#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/Items/ZItemStateProjectile.h>

#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZSTL/ZPoolAllocRefTab.h>
#include <Glacier/ZSTL/ZPoolAllocLinkSortRefTab.h>


namespace Glacier
{
    // PC 0x514F80 / 0x515070. Remaining fields are supplied by RTP load.
    ZItemState::ZItemState()
    {
        m_lStateBits.Reset();
        m_msgSetItemState = g_pEngineData->RegisterZMsg("MSG_ITEMSETSTATE", 0, __FILE__, __LINE__);
        m_msgGetItemSettings = g_pEngineData->RegisterZMsg("MSG_ITEMGETANIMNAME", 0, __FILE__, __LINE__);
        m_msgItemStateCreate = g_pEngineData->RegisterZMsg("MSG_ITEMSTATECREATE", 0, __FILE__, __LINE__);
    }
    ZItemState::~ZItemState() = default;

    const RTP::ZPropertyInfo& ZItemState::GetProperties() const { return Info; } // PC 0x515050
    const RTP::ZPropertyInfo& ZItemStateProjectile::GetProperties() const { return Info; } // PC 0x515310

    // PC 0x5131B0
    bool ZItemState::PostLoad(ISerializerStream& stream)
    {
        ZSerializable::PostLoad(stream);
        auto* parent = geom_cast<ZItemTemplate>(GetGeom()->BaseGeom()->ParentGroup());
        if (parent != nullptr)
            parent->StateNotify(GetGeom(), static_cast<int>(m_lStateBits.GetBitfield()));
        else
            Remove();
        return true;
    }

    // PC 0x513230
    void ZItemState::Init()
    {
        ZGROUP* parent = GetGeom()->BaseGeom()->ParentGroup();
        if (auto* itemTemplate = geom_cast<ZItemTemplate>(parent))
            itemTemplate->StateNotify(GetGeom(), static_cast<int>(m_lStateBits.GetBitfield()));
        else if (geom_cast<ZItem>(parent) == nullptr)
            Remove();
    }

    namespace
    {
        float ItemStateDueTime(float delay)
        {
            const uint32_t ticks = static_cast<uint32_t>(g_pSysInterface->FrameTime.secs) +
                static_cast<uint32_t>(static_cast<int32_t>(static_cast<double>(delay) * 1024.0));
            return static_cast<float>(static_cast<int32_t>(ticks)) * (1.0f / 1024.0f);
        }
    }

    // PC 0x5132B0
    int32_t ZItemState::Command(ZMSGID message, void* data)
    {
        if (message == m_msgSetItemState)
            SetItemGeometry(static_cast<ZItemTemplate*>(GetGeom()->BaseGeom()->ParentGroup()), static_cast<ZItem*>(data));
        else if (message == m_msgGetItemSettings)
        {
            auto* com = static_cast<CCom*>(data);
            int ref = 0;
            com->GetVal("rItem", &ref);
            auto* item = static_cast<ZItem*>(ZGEOM::RefToPtr(static_cast<ZREF>(ref)));
            GetItemSettings(com);
            item->AddActivate(this, ItemStateDueTime(m_fActivateDelay));
        }
        return 0;
    }

    // PC 0x510660 / 0x5106B0 / 0x515060
    void ZItemState::GetItemSettings(CCom* com)
    {
        const char* name = m_sAnimName.c_str();
        if (name != nullptr && *name != '\0')
            com->SetVal("strAnimName", name);
    }
    ZGEOM* ZItemState::GetUseGeom(ZItem*) { return ZGEOM::RefToPtr(m_rUseGeom); }
    bool ZItemState::IsMain() { return m_bIsMain; }

    // PC 0x513360: overlay cameras are handled elsewhere.
    void ZItemState::EnableCamera(ZCAMERA* camera)
    {
        if (striwcmp(camera->Name(), "*Overlay") == 0)
            return;
        int ref = 0;
        g_pEngineData->GetSceneCom()->GetVal("rActiveCameraList", &ref);
        if (ref != 0)
        {
            const ZMSGID message = g_pEngineData->RegisterZMsg("Camera_Add", 0, __FILE__, __LINE__);
            ZGEOM::RefToPtr(static_cast<ZREF>(ref))->SendCommand(message,
                reinterpret_cast<void*>(static_cast<uintptr_t>(camera->GetRef())), nullptr);
        }
        else
            g_pSysInterface->WindowFirst->AddCamera(camera, 100000, 0.0f);
    }

    // PC 0x513430
    void ZItemState::SetItemGeometry(ZItemTemplate*, ZItem* item)
    {
        if (m_bOnlyVisible && (item->BaseGeom()->m_lControl & 0x1000u) == 0)
            return;
        item->GetItemOwner();
        ZGEOM* source = GetUseGeom(item);
        ZGEOM* alignment = source != nullptr ? GetGeom() : nullptr;
        if (source == nullptr)
            source = GetGeom();
        ZGEOM* geometry = nullptr;
        if (auto* itemTemplate = geom_cast<ZItemTemplate>(source))
            geometry = itemTemplate->CreateItemAndActuallyUseDestinationParameter(
                g_pEngineData->m_pRoot, ZItemTemplate::kItemGroupId, false, false);
        else if (m_lDestination == ID_ITEM)
        {
            geometry = item->GetMarkedGeom(source->Name());
            if (geom_cast<ZGROUP>(source) != nullptr)
            {
                if (geometry != nullptr)
                    geometry->Delete();
                geometry = nullptr;
            }
            else if (geometry != nullptr)
                geometry->CopyEvents(source);
            if (geometry == nullptr)
            {
                geometry = source->Duplicate(item, nullptr, true);
                geometry->MakeActive();
            }
        }
        else
        {
            ZGROUP* destination = nullptr;
            switch (m_lDestination)
            {
            case ID_PARENT: destination = item->BaseGeom()->ParentGroup(); break;
            case ID_OWNER: destination = item->GetOwner(false); break;
            case ID_ROOT: destination = g_pEngineData->m_pRoot; break;
            default: break;
            }
            geometry = source->Duplicate(destination, nullptr, true);
        }
        if (m_lDestination != ID_ITEM)
            geometry->MakeActive();
        ZEventBase* state = geometry->FindEvent("ItemState*");
        if (state != nullptr)
        {
            ZASSERT(state->m_pBaseGeom == geometry);
            state->Delete();
        }
        ZMat3x3 mat;
        ZVector3 pos;
        (alignment != nullptr ? alignment : geometry)->GetMatPos(mat, pos);
        if (m_bIsMain)
            item->SetMain(geometry->GetRef());
        if (m_lDestination != ID_ITEM)
        {
            item->GetRootMatPos(mat, pos);
            geometry->SetRootTM(mat, pos);
        }
        else
            geometry->SetMatPos(mat, pos);
        if (m_bAutoRemove)
            item->m_pStateRemove->Add(geometry->GetRef());
        if (m_bReuseStateGeom)
            item->m_pStateReuse->Add(geometry->GetRef());
        const bool initialized = geometry->DoInit();
        ZASSERT(initialized);
        ZBaseGeom* current = geometry->BaseGeom();
        while (current != nullptr)
        {
            ZGEOM* currentGeom = current->GetGeom();
            const bool isCamera = currentGeom != nullptr
                ? currentGeom->IsDerivedFrom<ZCAMERA>()
                : current->IsDerivedFromStdObj(ZCAMERA::m_Id);
            if (isCamera)
                EnableCamera(static_cast<ZCAMERA*>(currentGeom));
            current->SendCommand(m_msgItemStateCreate, item, nullptr);
            geometry->RecurGetNext(&current);
        }
        if (m_fDeactivateTime != 0.0f)
            item->AddDeactivate(geometry->GetRef(), ItemStateDueTime(m_fDeactivateTime));
    }

    ZGEOM* ZItemStateProjectile::GetUseGeom(ZItem* item)
    {
        if (item == nullptr || !item->IsDerivedFrom<ZItemWeapon>())
            return nullptr;

        auto* weapon = static_cast<ZItemWeapon*>(item);
        ZItemTemplateAmmo* ammoTemplate = weapon->GetAmmoTemplate();
        if (ammoTemplate == nullptr)
            return nullptr;

        return ammoTemplate->GetCartridge();
    }

    namespace cItemStateProperties
    {
        static ZEnumEntry Destinations[] = {
            {nullptr, ID_ITEM, "ID_ITEM"},
            {&Destinations[0], ID_PARENT, "ID_PARENT"},
            {&Destinations[1], ID_OWNER, "ID_OWNER"},
            {&Destinations[2], ID_ROOT, "ID_ROOT"},
            {&Destinations[3], ID_FORCE32, "ID_FORCE32"}};
        static ZEnumInfo DestinationInfo{&Destinations[4], "ITEMDEST", sizeof(ITEMDEST)};
        // PC 0x80C270: the shared ITEMSTATE enum used by the bitfield exchanger.
        static ZEnumEntry StateEntries[] = {
            {nullptr, eIS_NORMAL, "IS_NORMAL"},
            {&StateEntries[0], IS_HIDE, "IS_HIDE"},
            {&StateEntries[1], IS_SHOW, "IS_SHOW"},
            {&StateEntries[2], IS_ACTIVATE, "IS_ACTIVATE"},
            {&StateEntries[3], IS_ACTIVATE2, "IS_ACTIVATE2"},
            {&StateEntries[4], IS_EXTRA1, "IS_EXTRA1"},
            {&StateEntries[5], IS_EXTRA2, "IS_EXTRA2"},
            {&StateEntries[6], IS_LASTITEM, "IS_LASTITEM"},
            {&StateEntries[7], static_cast<int>(IS_FORCE32), "IS_FORCE32"}};
        static ZEnumInfo StateInfo{&StateEntries[8], "ITEMSTATE", sizeof(ITEMSTATE)};
        // PC property names are stripped; all local fields use filter 1.
        static RTP::ZDataProperty<bool> OnlyVisible{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_bOnlyVisible)};
        static RTP::ZDataProperty<ZGEOMREF> UseGeom{
            .m_Node = {.m_Next = OnlyVisible, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZItemState, m_rUseGeom))};
        static RTP::ZDataProperty<ZRTString> AnimName{
            .m_Node = {.m_Next = UseGeom, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_sAnimName)};
        static RTP::ZDataProperty<bool> AutoRemove{
            .m_Node = {.m_Next = AnimName, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_bAutoRemove)};
        static RTP::ZDataProperty<bool> Reuse{
            .m_Node = {.m_Next = AutoRemove, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_bReuseStateGeom)};
        static RTP::ZDataProperty<float> DeactivateTime{
            .m_Node = {.m_Next = Reuse, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_fDeactivateTime)};
        static RTP::ZDataProperty<float> ActivateDelay{
            .m_Node = {.m_Next = DeactivateTime, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_fActivateDelay)};
        static RTP::ZEnumProperty Destination{
            .m_Node = {.m_Next = ActivateDelay, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_lDestination), .m_Info = &DestinationInfo};
        static RTP::ZDataProperty<bool> Main{
            .m_Node = {.m_Next = Destination, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_bIsMain)};
        // PC 0x6A31E0 uses the bitfield enum exchanger (PT_Bitfield), not the unsigned integer exchanger.
        static void ExchangeStates(RTP::ZDataProperty<ZBitfield<ITEMSTATE>>* pProperty,
            ISerializerStream& stream, ZSerializableBase& object)
        {
            auto* value = reinterpret_cast<ZBitfield<ITEMSTATE>*>(
                reinterpret_cast<uint8_t*>(&object) + reinterpret_cast<uintptr_t>(pProperty->m_Offset));
            stream.ExchangeBitfield(stream.GetToken(pProperty->m_Node.m_Name), *value, StateInfo);
        }
        static RTP::tVirtualTable<RTP::ZDataProperty<ZBitfield<ITEMSTATE>>> StatesTable{
            &ExchangeStates, &ExchangeStates};

        static RTP::ZDataProperty<ZBitfield<ITEMSTATE>> States{
            .m_Node = {.m_Next = Main, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &StatesTable,
            .m_Offset = CLASS_PROPERTY(ZItemState, m_lStateBits)};
    }
    DEFINE_ROUT_CLASS(ZItemState, ZGEOM, ItemState, 0x2A0, 0, 0x0080CAA0, cItemStateProperties::States, ZEventBase);
    // PC 0x80CAAC has the same ten-field local chain and the SAME ZEventBase super, not ZItemState.
    DEFINE_ROUT_CLASS(ZItemStateProjectile, ZGEOM, ItemStateProjectile, 0x2A0, 0,
        0x0080CAAC, cItemStateProperties::States, ZEventBase);
}
