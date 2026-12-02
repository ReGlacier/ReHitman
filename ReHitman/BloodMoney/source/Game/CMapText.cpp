#include <BloodMoney/Game/CMapText.h>

#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/CMapObject.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

#ifdef small
#   undef small
#endif

namespace Hitman
{
    namespace cMapTextProperties
    {
        static Glacier::ZEnumEntry AnimationEntries[] = {
            {nullptr, none, "none"},
            {&AnimationEntries[0], scale, "scale"},
            {&AnimationEntries[1], jump, "jump"},
            {&AnimationEntries[2], alpha, "alpha"},
            {&AnimationEntries[3], saturation, "saturation"},
            {&AnimationEntries[4], big, "big"},
            {&AnimationEntries[5], small, "small"},
        };
        static Glacier::ZEnumInfo AnimationInfo{&AnimationEntries[6], "EAnimMode", sizeof(EAnimMode)};

        static Glacier::ZEnumEntry AlignmentEntries[] = {
            {nullptr, center, "center"},
            {&AlignmentEntries[0], left, "left"},
            {&AlignmentEntries[1], right, "right"},
            {&AlignmentEntries[2], top, "top"},
            {&AlignmentEntries[3], bottom, "bottom"},
            {&AlignmentEntries[4], left_legend, "left_legend"},
        };
        static Glacier::ZEnumInfo AlignmentInfo{&AlignmentEntries[5], "EIconAlignment", sizeof(EIconAlignment)};

        using AnimationProperty = Glacier::RTP::ZVirtualProperty<Glacier::ZBitfield<EAnimMode>>;

        static void LoadAnimation(AnimationProperty* property, Glacier::ISerializerStream& stream,
                                  Glacier::ZSerializableBase& object)
        {
            // PC 0x6A3500 uses PT_Bitfield and the CMapText enum descriptor, not PT_UInt32.
            Glacier::ZBitfield<EAnimMode> animation;
            stream.ExchangeBitfield(stream.GetToken(property->m_Node.m_Name), animation, AnimationInfo);
            static_cast<CMapText&>(object).SetAnimation(animation);
        }

        static void SaveAnimation(AnimationProperty* property, Glacier::ISerializerStream& stream,
                                  Glacier::ZSerializableBase& object)
        {
            Glacier::ZBitfield<EAnimMode> animation;
            static_cast<CMapText&>(object).GetAnimation(animation);
            stream.ExchangeBitfield(stream.GetToken(property->m_Node.m_Name), animation, AnimationInfo);
        }

        static Glacier::RTP::tVirtualTable<AnimationProperty> AnimationTable{LoadAnimation, SaveAnimation};
        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZVirtualEnumProperty<EIconAlignment>> AlignmentTable{
            Glacier::RTP::LoadVirtualEnumProperty<EIconAlignment>,
            Glacier::RTP::SaveVirtualEnumProperty<EIconAlignment>};

        static Glacier::RTP::ZVirtualEnumProperty<EIconAlignment> IconAlignment{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &AlignmentTable,
            .m_Get = static_cast<void (CMapText::*)(EIconAlignment&)>(&CMapText::GetAlignment),
            .m_Set = static_cast<void (CMapText::*)(const EIconAlignment&)>(&CMapText::SetAlignment),
            .m_Info = &AlignmentInfo};
        static Glacier::RTP::ZVirtualProperty<float> Size{
            .m_Node = {.m_Next = IconAlignment, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_float,
            .m_Get = static_cast<void (CMapText::*)(float&)>(&CMapText::GetSize),
            .m_Set = static_cast<void (CMapText::*)(const float&)>(&CMapText::SetSize)};
        static Glacier::RTP::ZVirtualProperty<bool> Rotate{
            .m_Node = {.m_Next = Size, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMapText::*)(bool&)>(&CMapText::GetRotate),
            .m_Set = static_cast<void (CMapText::*)(const bool&)>(&CMapText::SetRotate)};
        static Glacier::RTP::ZVirtualProperty<bool> Visible{
            .m_Node = {.m_Next = Rotate, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMapText::*)(bool&)>(&CMapText::GetVisible),
            .m_Set = static_cast<void (CMapText::*)(const bool&)>(&CMapText::SetVisible)};
        static Glacier::RTP::ZVirtualProperty<Glacier::ZRTString> LocaleId{
            .m_Node = {.m_Next = Visible, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZRTString,
            .m_Get = static_cast<void (CMapText::*)(Glacier::ZRTString&)>(&CMapText::GetLocaleId),
            .m_Set = static_cast<void (CMapText::*)(const Glacier::ZRTString&)>(&CMapText::SetLocaleId)};
        static Glacier::RTP::ZVirtualProperty<Glacier::ZBitfield<EAnimMode>> AnimMode{
            .m_Node = {.m_Next = LocaleId, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &AnimationTable,
            .m_Get = static_cast<void (CMapText::*)(Glacier::ZBitfield<EAnimMode>&)>(&CMapText::GetAnimation),
            .m_Set = static_cast<void (CMapText::*)(const Glacier::ZBitfield<EAnimMode>&)>(&CMapText::SetAnimation)};
        static Glacier::RTP::ZVirtualProperty<uint32_t> Color{
            .m_Node = {.m_Next = AnimMode, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_uint,
            .m_Get = static_cast<void (CMapText::*)(uint32_t&)>(&CMapText::GetColor),
            .m_Set = static_cast<void (CMapText::*)(const uint32_t&)>(&CMapText::SetColor)};
    }

    CMapText::CMapText()
    {
        std::memset(m_TextInstance.szText, 0, sizeof(m_TextInstance.szText));
    }

    bool CMapText::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZEventBase::PostLoad(stream);
        ZASSERT(m_pBaseGeom);
        m_TextInstance.rGeomObj = m_pBaseGeom->GetRef();
        return result;
    }

    void CMapText::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        stream.ExchangeRaw("IconInstance", &m_TextInstance, sizeof(m_TextInstance));
    }

    const Glacier::RTP::ZPropertyInfo& CMapText::GetProperties() const
    {
        return Info;
    }

    void CMapText::Init2()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (m_TextInstance.bVisible && gameData->m_IngameMap)
        {
            m_TextInstance.bVisible = true;
            gameData->m_IngameMap->AddText(&m_TextInstance);
        }

        ZASSERT(m_pBaseGeom);
        if (m_pBaseGeom->IsDerivedFrom<Glacier::ZBoxPrimitive>())
            m_pBaseGeom->Hide(true);
    }

    int CMapText::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        if (CMapObject::s_msgShowIcon == command)
        {
            Show(data != nullptr);
        }
        return 0;
    }

    void CMapText::Show(bool visible)
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!gameData->m_IngameMap)
            return;

        m_TextInstance.bVisible = visible;
        if (visible)
            gameData->m_IngameMap->AddText(&m_TextInstance);
        else
            gameData->m_IngameMap->RemoveText(&m_TextInstance);
    }

    void CMapText::GetColor(uint32_t& color) { color = m_TextInstance.iColor; }
    void CMapText::SetColor(const uint32_t& color) { m_TextInstance.iColor = color; }
    void CMapText::GetAnimation(Glacier::ZBitfield<EAnimMode>& animation)
    {
        animation.SetBitfield(static_cast<uint32_t>(m_TextInstance.eAnimMode));
    }
    void CMapText::SetAnimation(const Glacier::ZBitfield<EAnimMode>& animation)
    {
        m_TextInstance.eAnimMode = static_cast<EAnimMode>(animation.GetBitfield());
    }
    void CMapText::GetLocaleId(Glacier::ZRTString& localeId) { localeId = m_TextInstance.szText; }
    void CMapText::SetLocaleId(const Glacier::ZRTString& localeId)
    {
        std::strncpy(m_TextInstance.szText, localeId.c_str(), sizeof(m_TextInstance.szText) - 1);
        m_TextInstance.szText[sizeof(m_TextInstance.szText) - 1] = '\0';
    }
    void CMapText::GetVisible(bool& visible) { visible = m_TextInstance.bVisible; }
    void CMapText::SetVisible(const bool& visible) { m_TextInstance.bVisible = visible; }
    void CMapText::GetRotate(bool& rotate) { rotate = m_TextInstance.bRotate; }
    void CMapText::SetRotate(const bool& rotate) { m_TextInstance.bRotate = rotate; }
    void CMapText::GetSize(float& size) { size = m_TextInstance.fSize * 100.0f; }
    void CMapText::SetSize(const float& size) { m_TextInstance.fSize = size / 100.0f; }
    void CMapText::GetAlignment(EIconAlignment& alignment)
    {
        alignment = static_cast<EIconAlignment>(m_TextInstance.iAlignment);
    }
    void CMapText::SetAlignment(const EIconAlignment& alignment)
    {
        m_TextInstance.iAlignment = static_cast<int8_t>(alignment);
    }

    DEFINE_ROUT_CLASS_NAMED(CMapText, ZGEOM, MapText, 0, 0, 0x00810A20,
        cMapTextProperties::Color, Glacier::ZEventBase, nullptr);
}
