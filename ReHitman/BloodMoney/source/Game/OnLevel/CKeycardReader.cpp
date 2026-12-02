#include <BloodMoney/Game/OnLevel/CKeycardReader.h>

#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Actions/ZHitmanActionUseKeyCard.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniMemory.h>

#include <cstring>
#include <cmath>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_pInventory, 0xB44);
    namespace
    {
        // PC resolver 0x9AF140, initialized by 0x743DC0.
        Glacier::ZMessageResolver s_requestDoorInfo{"RequestDoorInfo"};
        Glacier::ZMessageResolver s_useKeycard{"MSG_USEKEYCARD"};
        Glacier::ZMessageResolver s_registerReader{"MSG_REGISTERKEYCARDREADER"};
        Glacier::ZMessageResolver s_elevatorInfo{"RequestElevatorInfo"};
        Glacier::ZMessageResolver s_determineLocation{"MSG_DETERMINELNKOBJLOC"};
        Glacier::ZMessageResolver s_doorClosed{"MSG_DOORCLOSED"};
        Glacier::ZMessageResolver s_elevatorStarted{"ElevatorStarted"};
        Glacier::ZMessageResolver s_elevatorStopped{"ElevatorStopped"};
        Glacier::ZMessageResolver s_invalidCardUsed{"InvalidKCUsed"};
        Glacier::ZMessageResolver s_validCardUsed{"ValidKCUsed"};
        Glacier::ZMessageResolver s_validateCard{"ValidateKC"};
        Glacier::ZMessageResolver s_invalidateCard{"InvalidateKC"};
    }

    namespace KeycardProperties
    {
        static Glacier::ZEnumEntry ObjectTypes[] = {
            {nullptr, eDoor, "eDoor"}, {&ObjectTypes[0], eElevator, "eElevator"}};
        static Glacier::ZEnumInfo ObjectTypeInfo{&ObjectTypes[1], "eControlledObjecttype", 4};
        static Glacier::RTP::ZEnumProperty ObjectType{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_eObjectType), .m_Info = &ObjectTypeInfo};
        static Glacier::RTP::ZDataProperty<bool> UseLinkedAction{
            .m_Node = {.m_Next = ObjectType, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_bUseLnkAction)};
        static Glacier::RTP::ZDataProperty<bool> ElevatorRequested{
            .m_Node = {.m_Next = UseLinkedAction, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_bElevRequested)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Items{
            .m_Node = {.m_Next = ElevatorRequested, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_rValidKeycardItems)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Templates{
            .m_Node = {.m_Next = Items, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_rValidKeyCardTemplate)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> InvalidSound{
            .m_Node = {.m_Next = Templates, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_sInvalidCardSound)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> ValidSound{
            .m_Node = {.m_Next = InvalidSound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_sValidCardSound)};
        static Glacier::RTP::ZDataProperty<Glacier::ZMsg> Activator{
            .m_Node = {.m_Next = ValidSound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_msgObjectActivator)};
        static Glacier::RTP::ZDataProperty<Glacier::ZFILENAME> KeyCard{
            .m_Node = {.m_Next = Activator, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZFILENAME,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_szKeyCard)};
        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> TemplateNames{
            .m_Node = {.m_Next = KeyCard, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_szKeyCardTemplates)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ControlledObject{
            .m_Node = {.m_Next = TemplateNames, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_rControlledObject)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAction*> Action{
            .m_Node = {.m_Next = ControlledObject, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAction_ptr,
            .m_Offset = CLASS_PROPERTY(CKeycardReader, m_pAction)};
    }

    // PC 0x5C88D0.
    CKeycardReader::CKeycardReader()
        : m_pAction(nullptr), m_szKeyCardTemplates(""), m_sValidCardSound(0), m_sInvalidCardSound(0)
        , m_rValidKeyCardTemplate(4, 0), m_rValidKeycardItems(4, 0)
        , m_bElevRequested(false), m_bUseLnkAction(false), m_eObjectType(eDoor)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CKeycardReader::GetProperties() const { return Info; }

    // PC 0x4FFE40, shared with other events: run Reset after saved-game PostLoad.
    bool CKeycardReader::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZBaseConRout::PostLoad(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) Reset();
        return result;
    }

    // PC 0x5C7C40.
    void CKeycardReader::FrameUpdate()
    {
        SKeycardElevatorInfo info;
        info.eState = ES_NOTINIT;
        ZASSERT(s_elevatorInfo);
        m_pBaseGeom->SendCommand(m_rControlledObject.GetRef(), static_cast<Glacier::ZMSGID>(s_elevatorInfo), &info);
        if (info.bDoorsClosed && info.bAtTarget && info.eState == ES_STOPPED)
        {
            m_pAction->Show();
            DeactivateFrameUpdate();
        }
    }

    // PC 0x5C7B60.
    Glacier::ZBaseGeom* CKeycardReader::GetNearestDoor(uint32_t count, Glacier::ZBaseGeom** doors)
    {
        if (!count)
            return nullptr;
        if (count == 1)
            return doors[0];

        Glacier::ZVector3 readerCenter;
        m_pBaseGeom->GetCen(readerCenter);
        m_pBaseGeom->GetRootPoint(readerCenter);
        Glacier::ZBaseGeom* nearest = nullptr;
        float nearestDistance = 9.9999997e37f;
        for (uint32_t i = 0; i < count; ++i)
        {
            Glacier::ZVector3 center;
            auto* geom = doors[i]->GetGeom();
            geom->GetCen(center);
            geom->GetRootPoint(center);
            const auto delta = center - readerCenter;
            const double distance = std::sqrt(static_cast<double>(delta.z) * delta.z +
                static_cast<double>(delta.y) * delta.y + static_cast<double>(delta.x) * delta.x);
            if (distance < nearestDistance)
            {
                nearest = doors[i];
                nearestDistance = static_cast<float>(distance);
            }
        }
        return nearest;
    }

    // PC 0x5C8280. Runtime items validate both the template and the individual item.
    void CKeycardReader::ValidateKeyCard(Glacier::ZREF cardREF)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(cardREF);
        ZASSERT(geom);
        ZASSERT(geom->IsDerivedFrom<Glacier::ZItemTemplate>());
        Glacier::ZItem* item = nullptr;
        Glacier::ZGEOM* itemTemplate = geom;
        if (geom->IsDerivedFrom<Glacier::ZItem>())
        {
            item = static_cast<Glacier::ZItem*>(geom);
            itemTemplate = item->GetItemTemplate();
        }
        ZASSERT(itemTemplate);
        const auto templateREF = itemTemplate->GetRef();
        if (!m_rValidKeyCardTemplate.Exists(templateREF))
            m_rValidKeyCardTemplate.Add(templateREF);
        if (item && !m_rValidKeycardItems.Exists(cardREF))
            m_rValidKeycardItems.Add(cardREF);
    }

    // PC 0x5C8330.
    void CKeycardReader::InvalidateKeyCard(Glacier::ZREF cardREF)
    {
        if (!m_rValidKeyCardTemplate.Count() && !m_rValidKeycardItems.Count())
            return;
        auto* geom = Glacier::ZGEOM::RefToPtr(cardREF);
        ZASSERT(geom);
        ZASSERT(geom->IsDerivedFrom<Glacier::ZItemTemplate>());
        Glacier::ZItem* item = nullptr;
        Glacier::ZGEOM* itemTemplate = geom;
        if (geom->IsDerivedFrom<Glacier::ZItem>())
        {
            item = static_cast<Glacier::ZItem*>(geom);
            itemTemplate = item->GetItemTemplate();
        }
        ZASSERT(itemTemplate);
        const auto templateREF = itemTemplate->GetRef();
        if (m_rValidKeyCardTemplate.Exists(templateREF))
            m_rValidKeyCardTemplate.Remove(templateREF);
        if (item && m_rValidKeycardItems.Exists(cardREF))
            m_rValidKeycardItems.Remove(cardREF);
    }

    // PC 0x5C8480. Every return writes the request's output byte.
    void CKeycardReader::DetermineLnkObjLocation(sQueryLnkObjLocation* query)
    {
        auto* linked = Glacier::ZGEOM::RefToPtr(query->m_geomToDetermineREF);
        if (!linked || !m_rControlledObject.GetRef())
        {
            query->m_bLocatedNearToKeycardReader = false;
            return;
        }
        ZASSERT(linked->IsDerivedFrom<Glacier::ZLNKOBJ>());
        auto* controlled = Glacier::ZGEOM::RefToPtr(m_rControlledObject.GetRef());
        Glacier::ZMat3x3 doorMatrix, readerMatrix, linkedMatrix;
        Glacier::ZVector3 doorPosition, readerPosition, linkedPosition, normal;
        controlled->GetRootTM(doorMatrix, doorPosition);
        m_pBaseGeom->GetRootTM(readerMatrix, readerPosition);
        linked->GetRootTM(linkedMatrix, linkedPosition);
        readerPosition -= doorPosition;
        linkedPosition -= doorPosition;
        SDoorInfoRequest info;
        ZASSERT(s_requestDoorInfo);
        m_pBaseGeom->SendCommand(m_rControlledObject.GetRef(),
            static_cast<Glacier::ZMSGID>(s_requestDoorInfo), &info);
        Glacier::vmmul(normal, info.vReferenceNormal, doorMatrix);
        readerPosition.y = normal.y;
        linkedPosition.y = normal.y;
        Glacier::vnorm(readerPosition);
        Glacier::vnorm(linkedPosition);
        Glacier::vnorm(normal);
        const double readerDot = static_cast<double>(readerPosition.z) * normal.z +
            static_cast<double>(readerPosition.x) * normal.x + static_cast<double>(readerPosition.y) * normal.y;
        const float linkedDot = linkedPosition.z * normal.z + linkedPosition.x * normal.x + linkedPosition.y * normal.y;
        query->m_bLocatedNearToKeycardReader =
            (readerDot > 0.0 && linkedDot > 0.0f) || (readerDot < 0.0 && linkedDot < 0.0f);
    }

    // PC 0x5C8640. The PC player path accesses the Hitman inventory subobject.
    Glacier::ZREF CKeycardReader::GetKeyCard(Glacier::ZREF playerREF, bool* hasCard)
    {
        *hasCard = false;
        auto* geom = Glacier::ZGEOM::RefToPtr(playerREF);
        if (!geom->IsDerivedFrom<Glacier::ZPlayer>())
            return 0;
        auto* inventory = static_cast<ZHitman3*>(geom)->m_pInventory;
        Glacier::ZREF lastCard = 0;
        if (inventory)
        {
            Glacier::RefRun run;
            inventory->RunInitNxtRef(&run);
            for (auto ref = inventory->RunNxtRef(&run); run; ref = inventory->RunNxtRef(&run))
            {
                auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(ref));
                if (item && Glacier::cstrcmp(item->GetItemTemplate()->Name(), "KeyCard"))
                {
                    lastCard = ref;
                    if (IsKeyCardValid(item))
                    {
                        *hasCard = true;
                        break;
                    }
                }
            }
        }
        return lastCard;
    }

    // PC 0x5C8750.
    Glacier::ZREF CKeycardReader::GetItemTemplateFromName(const char* itemName)
    {
        auto& templates = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_ItemTemplates;
        Glacier::RefRun run;
        templates.RunInitNxtRef(&run);
        for (auto ref = templates.RunNxtRef(&run); run; ref = templates.RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (geom && geom->IsDerivedFrom<Glacier::ZItemTemplate>() && Glacier::cstrcmp(geom->Name(), itemName))
                return ref;
        }
        return 0;
    }

    // PC 0x5C7DB0. Individual item matches precede template matches.
    bool CKeycardReader::IsKeyCardValid(Glacier::ZItem* item)
    {
        Glacier::RefRun run;
        m_rValidKeycardItems.RunInitNxtRef(&run);
        for (auto ref = m_rValidKeycardItems.RunNxtRef(&run); run; ref = m_rValidKeycardItems.RunNxtRef(&run))
            if (item->GetRef() == ref)
                return true;
        m_rValidKeyCardTemplate.RunInitNxtRef(&run);
        for (auto ref = m_rValidKeyCardTemplate.RunNxtRef(&run); run; ref = m_rValidKeyCardTemplate.RunNxtRef(&run))
            if (item->GetItemTemplate()->GetRef() == ref)
                return true;
        return false;
    }

    // PC 0x5C8000. Expand along the thinnest axis, then query group and standard-object trees.
    void CKeycardReader::FindControlledObject()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position, center, size;
        m_pBaseGeom->GetRootTM(matrix, position);
        m_pBaseGeom->GetCen(center);
        m_pBaseGeom->GetRootPoint(center);
        m_pBaseGeom->GetSize(size);
        if (size.z < (size.y < size.x ? size.y : size.x))
        {
            const bool ySmaller = size.y < size.x;
            size.y += ySmaller ? 50.0f : 100.0f;
            size.x += ySmaller ? 100.0f : 50.0f;
            size.z += 10.0f;
        }
        else if (size.y < size.x)
        {
            const bool xSmaller = size.x < size.z;
            size.x += xSmaller ? 50.0f : 100.0f;
            size.z += xSmaller ? 100.0f : 50.0f;
            size.y += 10.0f;
        }
        else
        {
            const bool ySmaller = size.y < size.z;
            size.y += ySmaller ? 50.0f : 100.0f;
            size.z += ySmaller ? 100.0f : 50.0f;
            size.x += 10.0f;
        }
        Glacier::ZBaseGeom* query[50];
        Glacier::ZBaseGeom* doors[100];
        uint32_t doorCount = 0;
        auto* collision = Glacier::ZCollisionBase::s_pCollisionBase;
        auto count = collision->GetGeomsInBox(query, query + 50, Glacier::GT_Groups,
            matrix, center, size, 50, true, true, true);
        for (uint32_t i = 0; i < count; ++i)
            if (query[i]->GetGeom()->FindEvent("MultiDoor")) doors[doorCount++] = query[i];
        count = collision->GetGeomsInBox(query, query + 50, Glacier::GT_StdObjs,
            matrix, center, size, 50, true, true, true);
        for (uint32_t i = 0; i < count; ++i)
            if (query[i]->GetGeom()->FindEvent("SingleDoor")) doors[doorCount++] = query[i];
        auto* nearest = GetNearestDoor(doorCount, doors);
        m_rControlledObject.m_Value = nearest ? nearest->GetGeom()->GetRef() : 0;
    }

    // PC 0x5C8D80. Tokenization uses writable raw storage, not engine-object allocation.
    void CKeycardReader::RegisterTemplates()
    {
        if (!static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_ItemTemplates.Count()) return;
        const char* names = m_szKeyCardTemplates.c_str();
        const auto bytes = std::strlen(names) + 1;
        auto* buffer = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(bytes)));
        std::memset(buffer, 0, bytes);
        std::strcpy(buffer, names);
        for (char* token = std::strtok(buffer, "|"); token; token = std::strtok(nullptr, "|"))
            if (auto ref = GetItemTemplateFromName(token)) m_rValidKeyCardTemplate.Add(ref);
        ZUniMemory::Free(buffer);
    }

    // PC 0x5C7E80. The final !-delimited component is matched as a substring of each configured token.
    Glacier::ZREF CKeycardReader::GetNamedKeyCard(Glacier::ZItem* item)
    {
        char name[256]{};
        char suffix[256]{};
        std::strcpy(name, static_cast<Glacier::ZGEOM*>(item)->Name());
        for (char* token = std::strtok(name, "!"); token; token = std::strtok(nullptr, "!"))
            std::strcpy(suffix, token);
        const char* names = m_szKeyCard.c_str();
        const auto bytes = std::strlen(names) + 1;
        auto* buffer = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(bytes)));
        std::memset(buffer, 0, bytes);
        std::strcpy(buffer, names);
        Glacier::ZREF ref = 0;
        for (char* token = std::strtok(buffer, "|"); token; token = std::strtok(nullptr, "|"))
            if (Glacier::cstrcmp(token, suffix)) { ref = item->GetRef(); break; }
        ZUniMemory::Free(buffer);
        return ref;
    }

    // PC 0x5C8810.
    void CKeycardReader::RegisterNamedItems()
    {
        auto* root = Glacier::g_pSysInterface->m_pEngineData->m_pRoot;
        const Glacier::ZBaseGeom* base = root->BaseGeom();
        while (base)
        {
            auto* geom = base->GetGeom();
            const bool item = geom ? geom->IsDerivedFrom<Glacier::ZItem>() :
                base->IsDerivedFromStdObj(Glacier::ZItem::m_Id);
            if (item)
                if (auto ref = GetNamedKeyCard(static_cast<Glacier::ZItem*>(base->GetGeom())))
                    if (!m_rValidKeycardItems.Exists(ref)) m_rValidKeycardItems.Add(ref);
            root->RecurGetNextGroup(&base);
        }
    }

    // PC 0x5C7CB0.
    void CKeycardReader::ValidKeyCardUsed(Glacier::ZREF player)
    {
        if (m_eObjectType == eElevator)
        {
            SKeycardElevatorInfo info;
            info.eState = ES_NOTINIT;
            ZASSERT(s_elevatorInfo);
            m_pBaseGeom->SendCommand(m_rControlledObject.GetRef(), static_cast<Glacier::ZMSGID>(s_elevatorInfo), &info);
            if (info.eState != ES_NOTINIT && info.eState != ES_MOVING_UP && info.eState != ES_MOVING_DOWN)
            {
                m_pAction->Hide();
                ActivateFrameUpdate(false);
                m_bElevRequested = true;
            }
        }
        else m_pAction->Hide();
        if (m_msgObjectActivator.m_Value == 2095)
            Glacier::ZGEOM::RefToPtr(m_rControlledObject.GetRef())->SendCommand(2095, &player, nullptr);
        else
            m_pBaseGeom->SendCommand(m_rControlledObject.GetRef(), m_msgObjectActivator.m_Value,
                reinterpret_cast<void*>(static_cast<uintptr_t>(player)));
        if (Glacier::g_pSysInterface->m_pSoundDll)
        {
            Glacier::g_pGameData->GetAudioOSDInterface().StopCurrentSound();
            Glacier::g_pSysInterface->GetSoundDll()->AddSound2d(m_sValidCardSound);
        }
    }

    // PC 0x5C8400. The player argument is intentionally unused by PC.
    void CKeycardReader::InvalidKeyCardUsed(Glacier::ZREF player)
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_OSD)
            game->m_OSD->AddInfo(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                "AllLevels/Info", "InvalidKeycard"), true);
        if (Glacier::g_pSysInterface->m_pSoundDll)
        {
            Glacier::g_pGameData->GetAudioOSDInterface().StopCurrentSound();
            Glacier::g_pSysInterface->GetSoundDll()->AddSound2d(m_sInvalidCardSound);
        }
    }

    // PC 0x5C8F20.
    void CKeycardReader::PostInit2()
    {
        if (!m_rControlledObject.GetRef()) FindControlledObject();
        if (!m_rControlledObject.GetRef())
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->BaseGeom()->GetOwnerRoom();
            return;
        }
        if (!m_pAction)
        {
            auto* action = static_cast<Glacier::ZAction*>(m_pBaseGeom->FindEvent("Action"));
            if (action) m_pAction = action->FindAction(nullptr, nullptr, Glacier::AT_USEKEYCARD, 0);
            if (!m_pAction)
            {
                ZASSERT(static_cast<Glacier::ZMSGID>(s_useKeycard) != Glacier::AT_PICKUP);
                m_pAction = Glacier::ZAction::AddAction(m_pBaseGeom, "AllLevels/Actions/UseKeycard",
                    "AllLevels/Actions/UseKeycard", Glacier::AT_USEKEYCARD,
                    static_cast<Glacier::ZMSGID>(s_useKeycard), 0, 200, 0);
            }
        }
        RegisterTemplates();
        RegisterNamedItems();
        if (m_rControlledObject.GetRef())
        {
            auto* controlled = Glacier::ZGEOM::RefToPtr(m_rControlledObject.GetRef());
            ZASSERT(s_registerReader);
            controlled->SendCommand(static_cast<Glacier::ZMSGID>(s_registerReader),
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_pBaseGeom->GetRef())), nullptr);
            if (m_pBaseGeom->FindEvent("ElevatorButton")) m_eObjectType = eElevator;
            if (m_pAction)
            {
                if (m_eObjectType == eDoor)
                {
                    SDoorInfoRequest info;
                    ZASSERT(s_requestDoorInfo);
                    m_pBaseGeom->SendCommand(m_rControlledObject.GetRef(), static_cast<Glacier::ZMSGID>(s_requestDoorInfo), &info);
                    if (info.eDoorState == EDoorState::Closed) m_pAction->Show();
                    else m_pAction->Hide();
                    DeactivateFrameUpdate();
                    return;
                }
                if (m_eObjectType == eElevator)
                {
                    SKeycardElevatorInfo info;
                    info.eState = ES_NOTINIT;
                    ZASSERT(s_elevatorInfo);
                    m_pBaseGeom->SendCommand(m_rControlledObject.GetRef(), static_cast<Glacier::ZMSGID>(s_elevatorInfo), &info);
                    if (info.bDoorsClosed || !info.bAtTarget || info.eState != ES_STOPPED) m_pAction->Show();
                    else m_pAction->Hide();
                    DeactivateFrameUpdate();
                    return;
                }
                ZASSERT(false);
            }
        }
        DeactivateFrameUpdate();
    }

    // PC 0x5C8A80. Unknown messages return zero without invoking UnknownCommand.
    int CKeycardReader::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        const auto player = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
        ZASSERT(static_cast<Glacier::ZMSGID>(s_useKeycard) != Glacier::AT_PICKUP);
        if (command == static_cast<Glacier::ZMSGID>(s_useKeycard))
        {
            bool valid = false;
            const auto card = GetKeyCard(player, &valid);
            auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (!card)
            {
                if (game->m_OSD && game->m_LevelLinking.GetCurrentLevelName() &&
                    std::strcmp(game->m_LevelLinking.GetCurrentLevelName(), "M00"))
                    game->m_OSD->AddInfo(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                        "AllLevels/Info", "NeedKeycard"), true);
                return 0;
            }
            if (m_bUseLnkAction)
            {
                if (player == game->m_rPlayer)
                    game->m_Hitman3->StartActionUseKeyCard(
                        static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(card)), m_pBaseGeom, valid);
            }
            else if (valid) ValidKeyCardUsed(player);
            else InvalidKeyCardUsed(player);
            return 0;
        }
        ZASSERT(s_determineLocation);
        if (command == static_cast<Glacier::ZMSGID>(s_determineLocation))
        {
            DetermineLnkObjLocation(static_cast<sQueryLnkObjLocation*>(data));
            return 0;
        }
        ZASSERT(s_doorClosed);
        if (command == static_cast<Glacier::ZMSGID>(s_doorClosed))
        {
            if (m_pAction) m_pAction->Show();
            return 0;
        }
        ZASSERT(s_elevatorStarted);
        if (command == static_cast<Glacier::ZMSGID>(s_elevatorStarted))
        {
            if (m_bElevRequested) m_pAction->Hide();
            else m_pAction->Show();
            return 0;
        }
        ZASSERT(s_elevatorStopped);
        if (command == static_cast<Glacier::ZMSGID>(s_elevatorStopped))
        {
            SKeycardElevatorInfo info;
            info.eState = ES_NOTINIT;
            ZASSERT(s_elevatorInfo);
            m_pBaseGeom->SendCommand(m_rControlledObject.GetRef(), static_cast<Glacier::ZMSGID>(s_elevatorInfo), &info);
            if ((info.eState == ES_NOTINIT || !m_bElevRequested) && (info.bDoorsClosed || !info.bAtTarget))
                m_pAction->Show();
            else
            {
                m_pAction->Hide();
                ActivateFrameUpdate(false);
            }
            m_bElevRequested = false;
            return 0;
        }
        ZASSERT(s_invalidCardUsed);
        if (command == static_cast<Glacier::ZMSGID>(s_invalidCardUsed))
        {
            InvalidKeyCardUsed(player);
            return 0;
        }
        ZASSERT(s_validCardUsed);
        if (command == static_cast<Glacier::ZMSGID>(s_validCardUsed))
        {
            ValidKeyCardUsed(player);
            return 0;
        }
        ZASSERT(s_validateCard);
        if (command == static_cast<Glacier::ZMSGID>(s_validateCard))
        {
            ValidateKeyCard(player);
            return 0;
        }
        ZASSERT(s_invalidateCard);
        if (command == static_cast<Glacier::ZMSGID>(s_invalidateCard)) InvalidateKeyCard(player);
        return 0;
    }

    // PC 0x601BC0: the action id guard follows the unconditional swap-back clear.
    void ZHitman3::StartActionUseKeyCard(Glacier::ZItem* item, Glacier::ZGEOM* reader, bool valid)
    {
        bSwapBack = false;
        if (CurrentLnkActionId()) return;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus) ControlDrop(nullptr);
        const bool weapon = GetRHandWeapon() != nullptr;
        if (GetRHandItem() != item) EmptyRHand(true);
        if (weapon)
        {
            ZASSERT(m_pActionDispatcher);
            if (CheckActionQueueForId(11)) bSwapBack = true;
        }
        auto* action = static_cast<ZHitmanActionUseKeyCard*>(CreateLnkAction(0x1000000Fu));
        action->m_pAnimation = m_pAnimUseKeycard;
        action->m_bValid = valid;
        action->m_pItem = item;
        action->m_pReader = reader;
        RunLnkAction(action);
    }

    // PC 0x5F29B0.
    ESecurityZone ZHitman3::GetCurrentZone()
    {
        if (m_eCustomZone != eZoneUNDEFINED) return m_eCustomZone;
        if (m_eRoomZone != eZoneUNDEFINED) return m_eRoomZone;
        return eZone1;
    }

    DEFINE_ROUT_CLASS_NAMED(CKeycardReader, ZGEOM, KeycardReader, 48, 0,
        0x0080EE50, KeycardProperties::Action, Glacier::ZEventBase, nullptr);
}
