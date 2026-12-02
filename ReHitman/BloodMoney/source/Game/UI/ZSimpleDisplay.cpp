#include <BloodMoney/Game/UI/ZSimpleDisplay.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>


namespace Hitman
{
    ZSimpleDisplay::ZSimpleDisplay()
        : m_bAutoFadeout(true), m_fTargetVisibility(0.0f), m_fCurrentVisibility(0.0f),
          m_fDisplayTime(0.0f), m_fShowTime(0.0f), m_bShow(false), m_bFadingIn(false),
          m_bFadingOut(false), m_bClearing(false)
    {
    }
    ZSimpleDisplay::~ZSimpleDisplay() = default;

    STATIC_CLASS_VAR_IMPL(ZSimpleDisplay, Glacier::RTP::ZPropertyInfo, Info, 0x80A18C,
        (Glacier::RTP::ZPropertyInfo{.First = nullptr, .Super = &Glacier::ZEventBase::Info, .Name = nullptr}));

    const Glacier::RTP::ZPropertyInfo& ZSimpleDisplay::GetProperties() const
    {
        return Info;
    }

    void ZSimpleDisplay::SetrText(const Glacier::ZREF& text)
    {
        m_rText = text;
    }

    void ZSimpleDisplay::SetrTextOutline(const Glacier::ZREF& textOutline)
    {
        m_rTextOutline = textOutline;
    }

    void ZSimpleDisplay::RejectTextReferenceRead(Glacier::ZGEOMREF&)
    {
        // PC 0x4636F0 is the deliberate getter trap installed by the CRT initializers.
        ZASSERT(false);
    }

    void ZSimpleDisplay::SetTextReference(const Glacier::ZGEOMREF& text)
    {
        SetrText(text.m_Value);
    }

    void ZSimpleDisplay::SetTextOutlineReference(const Glacier::ZGEOMREF& textOutline)
    {
        SetrTextOutline(textOutline.m_Value);
    }

    void ZSimpleDisplay::Init()
    {
        m_rSymbol = 0;
    }

    void ZSimpleDisplay::CopyData(const Glacier::ZEventBase* source)
    {
        const auto* display = static_cast<const ZSimpleDisplay*>(source);
        m_rText = display->m_rText;
        m_rTextOutline = display->m_rTextOutline;
    }

    void ZSimpleDisplay::Init2()
    {
        GetSystem()->GetGfxHandler();
        int fontGroupRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("FontsGroup", &fontGroupRef);
        auto* fonts = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(fontGroupRef));
        ZASSERT(fonts->FindGeom("Text", nullptr));
        ZASSERT(fonts->FindGeom("Text", nullptr));

        auto* front = Glacier::ZGEOM::RefToPtr(m_rText);
        ZASSERT(front && (front->GetObjectId() & Glacier::ZCHAROBJ::m_Mask) == Glacier::ZCHAROBJ::m_Id);
        m_pCurrentTextFront = static_cast<Glacier::ZCHAROBJ*>(front);
        auto* outline = Glacier::ZGEOM::RefToPtr(m_rTextOutline);
        ZASSERT(outline && (outline->GetObjectId() & Glacier::ZCHAROBJ::m_Mask) == Glacier::ZCHAROBJ::m_Id);
        m_pCurrentTextOutline = static_cast<Glacier::ZCHAROBJ*>(outline);
        m_pCurrentTextFront->SetAlpha(0);
        m_pCurrentTextOutline->SetAlpha(0);
        m_pCurrentTextFront->SetPriority(13);
        m_pCurrentTextOutline->SetPriority(12);
        m_szTargetText.clear();
        m_iTargetColor = 0;
        m_fTargetTime = 0.0f;
        ZASSERT(m_pBaseGeom);
        static_cast<Glacier::ZWINGROUP*>(m_pBaseGeom)->m_lGroupCon |= 0x400u;
    }

    void ZSimpleDisplay::Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const Glacier::ZMat3x3&, const Glacier::ZVector3& position)
    {
        if (!m_bShow)
            return;
        Glacier::ZMat3x3 identity;
        Glacier::mreset(identity);
        m_pCurrentTextFront->Draw(drawBuffer, cameraSpace, identity, position);
        Glacier::ZVector3 outlinePosition = position;
        outlinePosition.x += 1.0f;
        outlinePosition.y += 1.0f;
        m_pCurrentTextOutline->Draw(drawBuffer, cameraSpace, identity, outlinePosition);
    }

    bool ZSimpleDisplay::UpdateFades(bool& fadingIn, bool& fadingOut, float& displayTime,
        float& showTime, float& targetVisibility, float& currentVisibility)
    {
        const auto* system = Glacier::g_pSysInterface;
        const int elapsedTicks = static_cast<int>(static_cast<uint32_t>(system->FrameTime.secs)
            - static_cast<uint32_t>(static_cast<int64_t>(static_cast<double>(showTime) * 1024.0)));
        if (displayTime != 0.0f
            && elapsedTicks >= static_cast<int>(static_cast<int64_t>(static_cast<double>(displayTime) * 1024.0)))
        {
            displayTime = 0.0f;
            fadingIn = false;
            fadingOut = true;
            targetVisibility = 0.0f;
        }
        if (fadingIn)
        {
            if (currentVisibility < targetVisibility)
            {
                const double visibility = std::sin(static_cast<double>(currentVisibility) * static_cast<double>(1.5707964f)) * 0.1
                    + system->m_fActualTimeDelta + system->m_fActualTimeDelta + currentVisibility;
                currentVisibility = static_cast<float>(visibility);
                if (visibility > targetVisibility)
                    currentVisibility = targetVisibility;
            }
            else
            {
                targetVisibility = 1.0f;
                fadingIn = false;
            }
            return true;
        }
        if (!fadingOut || elapsedTicks <= 2048)
            return true;
        if (currentVisibility > targetVisibility)
        {
            const double visibility = currentVisibility - system->m_fActualTimeDelta * 5.0;
            currentVisibility = static_cast<float>(visibility);
            if (visibility < targetVisibility)
                currentVisibility = targetVisibility;
        }
        if (currentVisibility != targetVisibility)
            return true;
        fadingOut = false;
        if (targetVisibility != 0.0f)
            return true;
        if (m_szTargetText.empty())
            return false;
        m_pCurrentTextFront->SetColor(m_iTargetColor);
        SetText(m_szTargetText.c_str(), m_fTargetTime);
        m_fTargetTime = 0.0f;
        return true;
    }

    void ZSimpleDisplay::FrameUpdate()
    {
        if (UpdateFades(m_bFadingIn, m_bFadingOut, m_fDisplayTime, m_fShowTime,
            m_fTargetVisibility, m_fCurrentVisibility))
        {
            const auto alpha = static_cast<uint8_t>(static_cast<int64_t>(static_cast<double>(m_fCurrentVisibility) * 254.0));
            m_pCurrentTextFront->SetAlpha(alpha);
            m_pCurrentTextOutline->SetAlpha(alpha);
        }
        else
        {
            m_pCurrentTextFront->Clear();
            m_pCurrentTextOutline->Clear();
        }
        if (AllClear())
            DeactivateFrameUpdate();
    }

    void ZSimpleDisplay::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        stream.Exchange("m_pCurrentTextFront", *m_pCurrentTextFront);
        stream.Exchange("m_pCurrentTextOutline", *m_pCurrentTextOutline);
        stream.Exchange("m_bShow", m_bShow);
        stream.Exchange("m_fTargetVisibility", m_fTargetVisibility);
        stream.Exchange("m_bFadingOut", m_bFadingOut);
        stream.Exchange("m_bFadingIn", m_bFadingIn);
        stream.Exchange("m_fShowTime", m_fShowTime);
        stream.Exchange("m_bClearing", m_bClearing);
        stream.Exchange("m_fCurrentVisibility", m_fCurrentVisibility);
        stream.Exchange("m_fTargetVisibility", m_fTargetVisibility);
        stream.Exchange("m_iTargetColor", m_iTargetColor);
        stream.Exchange("m_fTargetTime", m_fTargetTime);
        stream.Exchange("m_rText", m_rText);
        stream.Exchange("m_rTextOutline", m_rTextOutline);
        stream.Exchange("m_rSymbol", m_rSymbol);
        stream.Exchange("m_bAutoFadeout", m_bAutoFadeout);
        const char* targetText = m_szTargetText.c_str();
        stream.Exchange("m_szTargetText", targetText);
        m_szTargetText = Glacier::zstring(targetText);
        const char* totalText = m_sTotalString.c_str();
        stream.Exchange("m_sTotalString", totalText);
        m_sTotalString = Glacier::zstring(totalText);
        stream.Exchange("m_rFont", m_rFont);
        stream.Exchange("m_fDisplayTime", m_fDisplayTime);
    }
    bool ZSimpleDisplay::AllClear()
    {
        return m_fCurrentVisibility == 0.0f && m_szTargetText.empty();
    }
    void ZSimpleDisplay::SetModified(bool modified)
    {
        m_pCurrentTextFront->SetModified(modified);
        m_pCurrentTextOutline->SetModified(modified);
    }
    void ZSimpleDisplay::ChangeText(Glacier::zstring text, int color, float displayTime)
    {
        m_szTargetText = text;
        m_iTargetColor = color;
        m_fTargetTime = displayTime;
        m_bClearing = true;
        m_fTargetVisibility = 0.0f;
        m_bFadingOut = true;
        m_fShowTime = 0.0f;
        ActivateFrameUpdate(false);
    }
    void ZSimpleDisplay::SetText(const char* text, float displayTime)
    {
        if (m_bShow && (!text || !*text))
        {
            m_fTargetVisibility = 0.0f;
            m_bFadingOut = true;
            m_fShowTime = 0.0f;
            return;
        }
        m_bClearing = false;
        m_pCurrentTextFront->SetText(text);
        m_pCurrentTextOutline->SetText(text);
        m_fDisplayTime = displayTime;
        m_fCurrentVisibility = 0.0f;
        m_bShow = true;
        m_fTargetVisibility = 1.0f;
        m_fShowTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
        m_bFadingIn = true;
        ActivateFrameUpdate(true);
    }
}
