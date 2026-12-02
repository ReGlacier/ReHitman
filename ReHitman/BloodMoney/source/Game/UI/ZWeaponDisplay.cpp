#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace WeaponDisplayProperties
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
        static RTP::ZDataProperty<float> ItemTextOffset{
            .m_Node = {.m_Next = Text, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZWeaponDisplay, m_fItemTextOffset)};
        static RTP::ZDataProperty<bool> ShowBulletInfo{
            .m_Node = {.m_Next = ItemTextOffset, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZWeaponDisplay, m_bShowBulletInfo)};
        static RTP::ZDataProperty<bool> ShowWeapon{
            .m_Node = {.m_Next = ShowBulletInfo, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZWeaponDisplay, m_bShowWeapon)};
        static RTP::ZDataProperty<ZGEOMREF> ItemFrameLarge{
            .m_Node = {.m_Next = ShowWeapon, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWeaponDisplay, m_rItemFrameLarge))};
        static RTP::ZDataProperty<ZGEOMREF> BulletInfoOutline{
            .m_Node = {.m_Next = ItemFrameLarge, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWeaponDisplay, m_rBulletInfoOutline))};
        static RTP::ZDataProperty<ZGEOMREF> BulletInfo{
            .m_Node = {.m_Next = BulletInfoOutline, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWeaponDisplay, m_rBulletInfo))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZWeaponDisplay, ZWINGROUP, WeaponDisplay, 256, 0,
        0x80A210, WeaponDisplayProperties::BulletInfo, ZSimpleDisplay, nullptr);

    const Glacier::RTP::ZPropertyInfo& ZWeaponDisplay::GetProperties() const
    {
        return Info;
    }

    ZWeaponDisplay::ZWeaponDisplay()
        : m_lNumBullets(-1), m_lNumSpareBullets(-1), m_bShowWeapon(false),
          m_bShowBulletInfo(false), m_fItemTextOffset(0.0f)
    {
    }

    void ZWeaponDisplay::CopyData(const Glacier::ZEventBase* source)
    {
        ZSimpleDisplay::CopyData(source);
        const auto* display = static_cast<const ZWeaponDisplay*>(source);
        m_rBulletInfo = display->m_rBulletInfo;
        m_rBulletInfoOutline = display->m_rBulletInfoOutline;
        m_rItemFrameLarge = display->m_rItemFrameLarge;
    }

    void ZWeaponDisplay::Init2()
    {
        ZSimpleDisplay::Init2();
        m_bAutoFadeout = false;
        auto* front = Glacier::ZGEOM::RefToPtr(m_rBulletInfo);
        ZASSERT(front && (front->GetObjectId() & Glacier::ZCHAROBJ::m_Mask) == Glacier::ZCHAROBJ::m_Id);
        m_pBulletInfoFront = static_cast<Glacier::ZCHAROBJ*>(front);
        auto* outline = Glacier::ZGEOM::RefToPtr(m_rBulletInfoOutline);
        ZASSERT(outline && (outline->GetObjectId() & Glacier::ZCHAROBJ::m_Mask) == Glacier::ZCHAROBJ::m_Id);
        m_pBulletInfoOutline = static_cast<Glacier::ZCHAROBJ*>(outline);
        auto* frame = Glacier::ZGEOM::RefToPtr(m_rItemFrameLarge);
        ZASSERT(frame && (frame->GetObjectId() & Glacier::ZWINPIC::m_Mask) == Glacier::ZWINPIC::m_Id);
        m_pItemFrameLarge = static_cast<Glacier::ZWINPIC*>(frame);
        m_pBulletInfoFront->SetAlpha(0);
        m_pBulletInfoOutline->SetAlpha(0);
        m_pItemFrameLarge->SetAlpha(254);
        m_pBulletInfoFront->SetPriority(13);
        m_pBulletInfoOutline->SetPriority(12);
        m_pCurrentTextFront->SetAlignment(2);
        m_pCurrentTextOutline->SetAlignment(2);
        m_pBulletInfoFront->SetAlignment(2);
        m_pBulletInfoOutline->SetAlignment(2);
    }

    void ZWeaponDisplay::FrameUpdate()
    {
        ZSimpleDisplay::FrameUpdate();
        const auto alpha = static_cast<uint8_t>(static_cast<int64_t>(static_cast<double>(m_fCurrentVisibility) * 254.0));
        m_pBulletInfoFront->SetAlpha(alpha);
        m_pBulletInfoOutline->SetAlpha(alpha);
    }

    void ZWeaponDisplay::SetModified(bool)
    {
        m_pCurrentTextFront->SetModified(true);
        m_pCurrentTextOutline->SetModified(true);
        m_pItemFrameLarge->SetModified(true);
        m_pBulletInfoFront->SetModified(true);
        m_pBulletInfoOutline->SetModified(true);
    }

    void ZWeaponDisplay::Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const Glacier::ZMat3x3&, const Glacier::ZVector3& position)
    {
        if (!m_bShowWeapon)
            return;
        Glacier::ZMat3x3 identity;
        Glacier::mreset(identity);
        Glacier::ZVector3 framePosition = position;
        framePosition.x = position.x - 26.0f - -10.0f;
        framePosition.y -= 2.0f;
        m_pItemFrameLarge->Draw(drawBuffer, cameraSpace, identity, framePosition);

        Glacier::ZVector3 textPosition = position;
        textPosition.x = m_bShowBulletInfo ? position.x + 98.0f - -10.0f - m_fItemTextOffset : position.x + 162.0f;
        textPosition.y += 57.0f;
        Glacier::ZVector3 outlinePosition = textPosition;
        outlinePosition.x += 1.0f;
        outlinePosition.y += 1.0f;
        m_pCurrentTextFront->Draw(drawBuffer, cameraSpace, identity, textPosition);
        m_pCurrentTextOutline->Draw(drawBuffer, cameraSpace, identity, outlinePosition);
        if (m_bShowBulletInfo)
        {
            textPosition.x = position.x + 162.0f;
            outlinePosition = textPosition;
            outlinePosition.x += 1.0f;
            outlinePosition.y += 1.0f;
            m_pBulletInfoFront->Draw(drawBuffer, cameraSpace, identity, textPosition);
            m_pBulletInfoOutline->Draw(drawBuffer, cameraSpace, identity, outlinePosition);
        }
    }

    void ZWeaponDisplay::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        ZSimpleDisplay::LoadSave(stream, saving);
        stream.Exchange("m_pBulletInfoFront", *m_pBulletInfoFront);
        stream.Exchange("m_pBulletInfoOutline", *m_pBulletInfoOutline);
        stream.Exchange("m_fCurrentVisibility", m_fCurrentVisibility);
        stream.Exchange("m_bShowWeapon", m_bShowWeapon);
        stream.Exchange("m_bShowBulletInfo", m_bShowBulletInfo);
    }
}
