#include <Glacier/EventBase/CCutSequenceInfo.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Glacier
{
    namespace CutSequenceInfoProperties
    {
        static RTP::ZDataProperty<bool> HideItems{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(CCutSequenceInfo, m_HideItems)};
        static RTP::ZDataProperty<bool> KeepEndPosition{
            {HideItems, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(CCutSequenceInfo, m_KeepEndPosition)};
        static RTP::ZDataProperty<bool> InstantDeath{
            {KeepEndPosition, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(CCutSequenceInfo, m_InstantDeath)};
        static RTP::ZDataProperty<ZGEOMREF> HandObject{
            {InstantDeath, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF,
            CLASS_PROPERTY(CCutSequenceInfo, m_HandObject)};
        static RTP::ZDataProperty<float> EndFrame{
            {HandObject, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(CCutSequenceInfo, m_EndFrame)};
        static RTP::ZDataProperty<float> StartFrame{
            {EndFrame, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(CCutSequenceInfo, m_StartFrame)};
        static RTP::ZDataProperty<ZFILENAME> AnimationNames{
            {StartFrame, nullptr, 1}, &RTP::VirtualTables::Data_ZFILENAME,
            CLASS_PROPERTY(CCutSequenceInfo, m_AnimationNames)};
        static RTP::ZDataProperty<REFTAB> Positions{
            {AnimationNames, nullptr, 1}, &RTP::VirtualTables::Data_REFTAB,
            reinterpret_cast<REFTAB*>(CLASS_PROPERTY(CCutSequenceInfo, m_Positions))};
        static RTP::ZDataProperty<ZGEOMREF> Position{
            {Positions, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF,
            CLASS_PROPERTY(CCutSequenceInfo, m_Position)};
        static RTP::ZDataProperty<ZFILENAME> Name{
            {Position, nullptr, 1}, &RTP::VirtualTables::Data_ZFILENAME,
            CLASS_PROPERTY(CCutSequenceInfo, m_Name)};
    }
    DEFINE_ROUT_CLASS_NAMED(CCutSequenceInfo, ZLIST, CutSequenceInfo, 32, 0,
        0x8147FC, CutSequenceInfoProperties::Name, ZEventBase, nullptr);

    CCutSequenceInfo::CCutSequenceInfo() = default;
    const RTP::ZPropertyInfo& CCutSequenceInfo::GetProperties() const { return Info; }

    const char* SCutSequenceObjectData::GetAnimationName(unsigned int index) const
    {
        // PC 0x530310 uses one shared 64-byte scratch string, not an owned result.
        static char animationName[64];
        const char* name = m_AnimationNames;
        if (!name)
            return nullptr;
        while (index)
        {
            if (!*name)
                return nullptr;
            if (*name++ == ',')
                --index;
        }
        while (*name == ' ')
            ++name;
        if (!*name)
            return nullptr;
        unsigned int length = 0;
        while (name[length] && name[length] != ',' && length < 63)
        {
            animationName[length] = name[length];
            ++length;
        }
        if (length == 63)
            return nullptr;
        animationName[length] = '\0';
        return animationName;
    }

    ZREF SCutSequenceObjectData::GetPosition(unsigned int index) const
    {
        return m_Positions.Count() ? m_Positions[static_cast<int>(index)] : m_Position;
    }

    void CCutSequenceInfo::RefreshData()
    {
        m_msgRequestInfo = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "CutSequenceRequestInfo", 0, __FILE__, __LINE__);
        m_Data.m_Name = m_Name.c_str();
        m_Data.m_Position = m_Position.GetRef();
        // Copy the entries, not REFTAB32's owning block links or SBO pointers.
        m_Data.m_Positions.Clear();
        for (const auto ref : m_Positions.As<ZREF>())
            m_Data.m_Positions.Add(ref);
        m_Data.m_AnimationNames = m_AnimationNames.c_str();
        m_Data.m_StartFrame = m_StartFrame;
        m_Data.m_EndFrame = m_EndFrame;
        m_Data.m_HandObject = m_HandObject.GetRef();
        m_Data.m_InstantDeath = m_InstantDeath;
        m_Data.m_HideItems = m_HideItems;
        m_Data.m_KeepEndPosition = m_KeepEndPosition;
        m_Data.m_AnimationIndex = 0;
        m_Data.m_AnimationEndFrame = 0.0f;
        if (m_Data.m_Positions.Count())
            m_Data.m_Position = m_Data.m_Positions[0];
        m_Data.m_HasPosition = ZGEOM::RefToPtr(m_Data.m_Position) != nullptr;
        m_Data.m_HasAnimation = m_Data.GetAnimationName(0) != nullptr;
        m_Data.m_HasFrameRange = m_Data.m_EndFrame - m_Data.m_StartFrame != 0.0f;
    }

    bool CCutSequenceInfo::PostLoad(ISerializerStream& stream)
    {
        const bool result = CBaseEvent<ZLIST>::PostLoad(stream);
        RefreshData();
        return result;
    }

    void CCutSequenceInfo::Init()
    {
        ZASSERT(m_Data.m_Name);
        if (!*m_Data.m_Name)
            Remove();
    }

    int CCutSequenceInfo::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgRequestInfo)
        {
            auto& request = *static_cast<SCutSequenceInfoRequest*>(data);
            const auto length = std::strlen(m_Data.m_Name);
            const auto suffixLength = std::strlen(request.m_Name);
            if (length >= suffixLength && !_stricmp(m_Data.m_Name + length - suffixLength, request.m_Name))
                request.m_Data = &m_Data;
        }
        return 0;
    }
}
