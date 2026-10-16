#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace InfoDisplayProperties
    {
        using namespace Glacier;

        static RTP::ZVirtualProperty<ZGEOMREF> TextOutline{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZSimpleDisplay::RejectTextReferenceRead,
            .m_Set = &ZSimpleDisplay::SetTextOutlineReference};
        static RTP::ZVirtualProperty<ZGEOMREF> Text{
            .m_Node = {.m_Next = TextOutline, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZSimpleDisplay::RejectTextReferenceRead,
            .m_Set = &ZSimpleDisplay::SetTextReference};
        static RTP::ZDataProperty<ZGEOMREF> TickoffMark{
            .m_Node = {.m_Next = Text, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZInfoDisplay, m_rTickoffMark))};
        static RTP::ZDataProperty<ZGEOMREF> Symbol{
            .m_Node = {.m_Next = TickoffMark, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZInfoDisplay, m_rSymbol))};
        static RTP::ZDataProperty<bool> IsShowingText{
            .m_Node = {.m_Next = Symbol, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_bIsShowingText)};
        static RTP::ZDataProperty<bool> ExclamationFadingOut{
            .m_Node = {.m_Next = IsShowingText, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_bExclamationFadingOut)};
        static RTP::ZDataProperty<bool> ExclamationFadingIn{
            .m_Node = {.m_Next = ExclamationFadingOut, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_bExclamationFadingIn)};
        static RTP::ZDataProperty<bool> TickOffFadingOut{
            .m_Node = {.m_Next = ExclamationFadingIn, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_bTickOffFadingOut)};
        static RTP::ZDataProperty<bool> TickOffFadingIn{
            .m_Node = {.m_Next = TickOffFadingOut, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_bTickOffFadingIn)};
        static RTP::ZDataProperty<float> ExclamationShowTime{
            .m_Node = {.m_Next = TickOffFadingIn, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fExclamationShowTime)};
        static RTP::ZDataProperty<float> ExclamationDisplayTime{
            .m_Node = {.m_Next = ExclamationShowTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fExclamationDisplayTime)};
        static RTP::ZDataProperty<float> ExclamationVisibility{
            .m_Node = {.m_Next = ExclamationDisplayTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fExclamationVisibility)};
        static RTP::ZDataProperty<float> ExclamationTargetVisibility{
            .m_Node = {.m_Next = ExclamationVisibility, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fExclamationTargetVisibility)};
        static RTP::ZDataProperty<float> TickOffShowTime{
            .m_Node = {.m_Next = ExclamationTargetVisibility, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fTickOffShowTime)};
        static RTP::ZDataProperty<float> TickOffDisplayTime{
            .m_Node = {.m_Next = TickOffShowTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fTickOffDisplayTime)};
        static RTP::ZDataProperty<float> TickOffVisibility{
            .m_Node = {.m_Next = TickOffDisplayTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fTickOffVisibility)};
        static RTP::ZDataProperty<float> TickOffTargetVisibility{
            .m_Node = {.m_Next = TickOffVisibility, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_fTickOffTargetVisibility)};
        static RTP::ZDataProperty<bool> AddToQueue{
            .m_Node = {.m_Next = TickOffTargetVisibility, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZInfoDisplay, m_bAddToQueue)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZInfoDisplay, ZWINGROUP, InfoDisplay, 256, 0,
        0x80A35C, InfoDisplayProperties::AddToQueue, ZSimpleDisplay, nullptr);

    const Glacier::RTP::ZPropertyInfo& ZInfoDisplay::GetProperties() const
    {
        return Info;
    }

    ZInfoDisplay::ZInfoDisplay()
        : m_bAddToQueue(true), m_fTickOffTargetVisibility(0.0f), m_fTickOffVisibility(0.0f),
          m_fTickOffDisplayTime(0.0f), m_fTickOffShowTime(0.0f),
          m_fExclamationTargetVisibility(0.0f), m_fExclamationVisibility(0.0f),
          m_fExclamationDisplayTime(0.0f), m_fExclamationShowTime(0.0f),
          m_bTickOffFadingIn(false), m_bTickOffFadingOut(false),
          m_bExclamationFadingIn(false), m_bExclamationFadingOut(false), m_bIsShowingText(false)
    {
        m_InfoHistory.Clear();
    }

    ZInfoDisplay::~ZInfoDisplay()
    {
        m_InfoHistory.Clear();
    }

    void ZInfoDisplay::Init2()
    {
        ZSimpleDisplay::Init2();
        m_sInfoStr = "";
        m_sWarningStr = "";
        m_sHintStr = "";
        auto* resources = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        if (resources->HasResource("/AllLevels/Info/Information"))
            m_sInfoStr = resources->GetResourceText("/AllLevels/Info/Information", "");
        if (resources->HasResource("/AllLevels/Info/Hint"))
            m_sHintStr = resources->GetResourceText("/AllLevels/Info/Hint", "");
        if (resources->HasResource("/AllLevels/Info/Warning"))
            m_sWarningStr = resources->GetResourceText("/AllLevels/Info/Warning", "");
        m_pSymbol = static_cast<Glacier::ZWINPIC*>(Glacier::ZGEOM::RefToPtr(m_rSymbol));
        if (m_pSymbol)
        {
            m_pSymbol->SetAlpha(0);
            m_pSymbol->SetPriority(13);
        }
        m_pTickoffMark = static_cast<Glacier::ZWINPIC*>(Glacier::ZGEOM::RefToPtr(m_rTickoffMark));
        if (m_pTickoffMark)
        {
            m_pTickoffMark->SetAlpha(0);
            m_pTickoffMark->SetPriority(13);
        }
        m_pCurrentTextFront->m_iSpacingAdd = -1;
        m_pCurrentTextOutline->m_iSpacingAdd = -1;
    }

    void ZInfoDisplay::Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const Glacier::ZMat3x3& transform, const Glacier::ZVector3& position, char drawMode)
    {
        if (m_bIsShowingText && drawMode != 2)
            ZSimpleDisplay::Draw(drawBuffer, cameraSpace, transform, position);
        if (drawMode == 1)
            return;
        const float textOffset = m_bIsShowingText ? 25.0f : 0.0f;
        Glacier::ZVector3 symbolPosition = position;
        symbolPosition.y += textOffset;
        if ((m_fExclamationVisibility == 0.0f) == (m_fTickOffVisibility == 0.0f))
            symbolPosition.x -= 15.0f;
        if (m_pSymbol && m_fExclamationVisibility != 0.0f)
        {
            const auto* gameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
            if (gameData->m_OSD->m_bHideCompass)
            {
                symbolPosition.x -= 33.0f;
                symbolPosition.y -= 32.0f;
            }
            m_pSymbol->Draw(drawBuffer, cameraSpace, transform, symbolPosition);
        }
        if (m_pTickoffMark && m_fTickOffVisibility != 0.0f)
        {
            if (m_fExclamationVisibility != 0.0f)
            {
                symbolPosition = position;
                symbolPosition.x += 15.0f;
                symbolPosition.y += textOffset;
            }
            m_pTickoffMark->Draw(drawBuffer, cameraSpace, transform, symbolPosition);
        }
    }

    void ZInfoDisplay::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        ZSimpleDisplay::LoadSave(stream, saving);
        stream.Exchange("m_pSymbol", *m_pSymbol);
        stream.Exchange("m_pTickoffMark", *m_pTickoffMark);
        uint32_t count = saving ? m_InfoHistory.Count() : 0;
        stream.Exchange("iInfoListSize", count);
        for (uint32_t index = 0; index < count; ++index)
        {
            SInfoRecord entry;
            if (saving)
                entry = *m_InfoHistory.Get(index);
            char type = saving ? static_cast<char>(entry.m_eType) : 0;
            stream.Exchange("iInfoType", type);
            if (!saving)
                entry.m_eType = static_cast<int8_t>(type);
            stream.ExchangeRaw("str", entry.m_pText, sizeof(entry.m_pText));
            stream.Exchange("isRef", entry.m_iSRef);
            char activeElement = saving ? static_cast<char>(entry.m_eActiveOsdElement) : 0;
            stream.Exchange("ActiveOsdElement", activeElement);
            if (!saving)
                entry.m_eActiveOsdElement = static_cast<int8_t>(activeElement);
            stream.Exchange("TimeAdded", entry.m_fSavedTime);
            if (!saving)
            {
                Glacier::TIMETYPE time;
                time.secs = static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(entry.m_fSavedTime) * 1024.0));
                m_InfoHistory.Add(&entry, time);
            }
        }
    }

    bool ZInfoDisplay::AllClear()
    {
        return m_fTickOffVisibility == 0.0f && m_fExclamationVisibility == 0.0f
            && m_fCurrentVisibility == 0.0f && m_szTargetText.empty();
    }

    void ZInfoDisplay::FrameUpdate()
    {
        ZSimpleDisplay::FrameUpdate();
        if (UpdateFades(m_bTickOffFadingIn, m_bTickOffFadingOut, m_fTickOffDisplayTime,
            m_fTickOffShowTime, m_fTickOffTargetVisibility, m_fTickOffVisibility))
        {
            m_pTickoffMark->SetAlpha(static_cast<uint8_t>(static_cast<int64_t>(static_cast<double>(m_fTickOffVisibility) * 254.0)));
        }
        if (UpdateFades(m_bExclamationFadingIn, m_bExclamationFadingOut, m_fExclamationDisplayTime,
            m_fExclamationShowTime, m_fExclamationTargetVisibility, m_fExclamationVisibility))
        {
            m_pSymbol->SetAlpha(static_cast<uint8_t>(static_cast<int64_t>(static_cast<double>(m_fExclamationVisibility) * 254.0)));
        }
    }
}
