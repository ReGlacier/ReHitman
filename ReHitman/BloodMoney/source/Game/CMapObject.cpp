#include <BloodMoney/Game/CMapObject.h>

#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace cMapObjectProperties
    {
        static Glacier::ZEnumEntry IconEntries[] = {
            {nullptr, CMapObject::SewerHole, "SewerHole"},
            {&IconEntries[0], CMapObject::Ladder, "Ladder"},
            {&IconEntries[1], CMapObject::InterestPoint, "InterestPoint"},
            {&IconEntries[2], CMapObject::PowerSwitch, "PowerSwitch"},
            {&IconEntries[3], CMapObject::Elevator, "Elevator"},
            {&IconEntries[4], CMapObject::Vehicle, "Vehicle"},
            {&IconEntries[5], CMapObject::StairsDown, "StairsDown"},
            {&IconEntries[6], CMapObject::StairsUp, "StairsUp"},
            {&IconEntries[7], CMapObject::ExitPoint, "ExitPoint"},
            {&IconEntries[8], CMapObject::Pickup, "Pickup"},
            {&IconEntries[9], CMapObject::Hitman, "Hitman"},
            {&IconEntries[10], CMapObject::Enemy, "Enemy"},
            {&IconEntries[11], CMapObject::Neutral, "Neutral"},
            {&IconEntries[12], CMapObject::Target, "Target"},
            {&IconEntries[13], CMapObject::None, "None"},
            {&IconEntries[14], CMapObject::Animal, "Animal"},
            {&IconEntries[15], CMapObject::EnemyDead, "EnemyDead"},
            {&IconEntries[16], CMapObject::NeutralDead, "NeutralDead"},
            {&IconEntries[17], CMapObject::TargetDead, "TargetDead"},
            {&IconEntries[18], CMapObject::AnimalDead, "AnimalDead"},
            {&IconEntries[19], CMapObject::Police, "Police"},
            {&IconEntries[20], CMapObject::PoliceDead, "PoliceDead"},
            {&IconEntries[21], CMapObject::Helicopter, "Helicopter"},
            {&IconEntries[22], CMapObject::VIP, "VIP"},
            {&IconEntries[23], CMapObject::VIPDead, "VIPDead"},
            {&IconEntries[24], CMapObject::Stairs, "Stairs"},
            {&IconEntries[25], CMapObject::ICA, "ICA"},
            {&IconEntries[26], CMapObject::Guardquarters, "Guardquarters"},
            {&IconEntries[27], CMapObject::OptionalTarget, "OptionalTarget"},
            {&IconEntries[28], CMapObject::DeadOptionalTarget, "DeadOptionalTarget"},
        };
        static Glacier::ZEnumInfo IconInfo{&IconEntries[29], "EIconType", sizeof(CMapObject::EIconType)};
        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZVirtualEnumProperty<CMapObject::EIconType>> IconTable{
            Glacier::RTP::LoadVirtualEnumProperty<CMapObject::EIconType>,
            Glacier::RTP::SaveVirtualEnumProperty<CMapObject::EIconType>};

        static Glacier::RTP::ZVirtualProperty<bool> IsVisible{
            .m_Node = {.m_Next = nullptr, .m_Name = "IsVisible", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMapObject::*)(bool&)>(&CMapObject::GetVisible),
            .m_Set = static_cast<void (CMapObject::*)(const bool&)>(&CMapObject::SetVisible)};
        static Glacier::RTP::ZVirtualEnumProperty<CMapObject::EIconType> Icon{
            .m_Node = {.m_Next = IsVisible, .m_Name = "Icon", .m_Filter = 1},
            .m_VirtualTable = &IconTable,
            .m_Get = static_cast<void (CMapObject::*)(CMapObject::EIconType&)>(&CMapObject::GetIcon),
            .m_Set = static_cast<void (CMapObject::*)(const CMapObject::EIconType&)>(&CMapObject::SetIcon),
            .m_Info = &IconInfo};
    }

    void CMapObject::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        stream.ExchangeRaw("IconInstance", &m_IconInstance, sizeof(m_IconInstance));
    }

    const Glacier::RTP::ZPropertyInfo& CMapObject::GetProperties() const
    {
        return Info;
    }

    void CMapObject::Init()
    {
        ZASSERT(m_pBaseGeom);
        m_IconInstance.rGeomObj = m_pBaseGeom->GetRef();
    }

    void CMapObject::Init2()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (m_IconInstance.bVisible && gameData->m_IngameMap)
        {
            m_IconInstance.bVisible = true;
            gameData->m_IngameMap->AddIcon(&m_IconInstance, false);
        }

        ZASSERT(m_pBaseGeom);
        if (m_pBaseGeom->IsDerivedFrom<Glacier::ZBoxPrimitive>())
            m_pBaseGeom->Hide(true);
    }

    int CMapObject::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (s_msgShowIcon == command)
        {
            Show(data != nullptr);
        }
        else if (s_msgDeactivateIcon == command && gameData->m_IngameMap)
        {
            m_IconInstance.bVisible = false;
            gameData->m_IngameMap->RemoveIcon(&m_IconInstance);
        }
        return 0;
    }

    void CMapObject::Show(bool visible)
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!gameData->m_IngameMap)
            return;

        m_IconInstance.bVisible = visible;
        if (visible)
            gameData->m_IngameMap->AddIcon(&m_IconInstance, false);
        else
            gameData->m_IngameMap->RemoveIcon(&m_IconInstance);
    }

    void CMapObject::GetIcon(EIconType& icon)
    {
        icon = static_cast<EIconType>(m_IconInstance.iIconIndex);
    }

    void CMapObject::SetIcon(const EIconType& icon)
    {
        m_IconInstance.iIconIndex = icon;
    }

    void CMapObject::GetVisible(bool& visible)
    {
        visible = m_IconInstance.bVisible;
    }

    void CMapObject::SetVisible(const bool& visible)
    {
        m_IconInstance.bVisible = visible;
    }

    DEFINE_ROUT_CLASS(CMapObject, ZGEOM, MapObject, 0, 0, 0x008108A0,
        cMapObjectProperties::Icon, Glacier::ZEventBase);

    STATIC_CLASS_VAR_IMPL(CMapObject, Glacier::ZMessageResolver, s_msgShowIcon,
        0x009B2DA0, {"ShowIcon"});
    STATIC_CLASS_VAR_IMPL(CMapObject, Glacier::ZMessageResolver, s_msgDeactivateIcon,
        0x009B2DAC, {"DeactivateIcon"});
}
