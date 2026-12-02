#include <BloodMoney/Game/UI/Elements/ZHM3TrainingInfo.h>
#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZHM3TrainingInfo::ZHM3TrainingInfo()
        : m_pHeader(nullptr), m_pText(nullptr), m_rDialog(0), m_iPendingSound(0), m_iSoundDelay(0)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.m_iCurrentHint = 0;
    }

    void ZHM3TrainingInfo::SetText()
    {
        ZNavigator::SetText();
    }

    Glacier::ZGUIElementLink ZHM3TrainingInfo::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        const auto link = ZNavigator::Setup(position, resources, parent);
        m_vPosition = {position[0], position[1]};
        m_pResources = resources;
        m_pParent = parent;
        if (auto* audio = Glacier::g_pGameData->m_pSoundDef_OSD)
        {
            audio->m_bEnsureOneChannel = false;
            if (auto* sound = audio->PlaySound(15))
            {
                sound->SetActive(false);
                auto* engine = Glacier::g_pSysInterface->m_pEngineData;
                engine->GetSceneCom()->SetVal("TraningInfoAmbient", engine->SPtrToRef(sound), Glacier::CCOM_TYPE_INT32);
            }
            audio->m_bEnsureOneChannel = true;
        }
        Invalidate();
        return link;
    }

    void ZHM3TrainingInfo::Update(bool)
    {
        if (!m_iPendingSound)
            return;
        if (m_iSoundDelay)
        {
            --m_iSoundDelay;
            return;
        }
        m_rDialog = m_pParent->AddSound2d(m_iPendingSound);
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        if (auto* sound = engine->SRefToPtr(m_rDialog))
        {
            sound->SetPriority(8);
            engine->GetSceneCom()->SetVal("TraningInfoDialog", m_rDialog, Glacier::CCOM_TYPE_INT32);
        }
        m_iPendingSound = 0;
    }

    void ZHM3TrainingInfo::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        if (m_pHeader)
            resources->ReleaseTextGroup(m_pHeader);
        if (m_pText)
            resources->ReleaseTextGroup(m_pText);
        m_pHeader = nullptr;
        m_pText = nullptr;
        if (m_rDialog)
        {
            if (auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(m_rDialog))
                sound->SetFadeOut(0.1f, 0.0f, 0.0f);
            m_rDialog = 0;
        }
        ZNavigator::ReleaseResources(resources);
    }

    void ZHM3TrainingInfo::Invalidate()
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* white = game.m_pMenuElements->GetColorSet("White");
        auto* info = game.m_OSD->GetInfoDisplay();
        const SInfoHistory history = info->m_InfoHistory;
        ReleaseResources(m_pResources);
        if (!history.Count())
            return;
        info->ShowExclamationMark(false, 10.0f, false);
        info->ShowTickoffMark(false, 10.0f);
        const uint32_t index = static_cast<uint32_t>(game.m_BriefingControl.m_iCurrentHint);
        ZASSERT(index < history.Count());
        const SInfoRecord record = *history.Get(index);
        m_iPendingSound = record.m_iSRef;
        if (m_iPendingSound)
            m_iSoundDelay = 5;
        game.m_OSD->EnableOSDElement(record.m_eActiveOsdElement);
        uint32_t headerLength = 0;
        while (headerLength < 63 && record.m_pText[headerLength] != '\n')
            ++headerLength;
        const char* body = record.m_pText;
        if (headerLength + 1 < 64)
        {
            const Glacier::ZVector2 headerPosition{m_vPosition.x + 18.0f, m_vPosition.y - 24.0f};
            m_pHeader = m_pResources->GetTextGroup(headerPosition, white, m_pParent,
                128, Glacier::FT_MENU, true, static_cast<Glacier::EAlignment>(1));
            const Glacier::zstring header(record.m_pText, headerLength);
            Glacier::zstring upper;
            ZActionMenuFade::AppendUppercaseText(upper, header.c_str());
            m_pHeader->SetText(upper.c_str());
            m_pHeader->SetLineSpacing(-7);
            body += headerLength + 1;
        }
        m_pText = m_pResources->GetTextGroup(m_vPosition, white, m_pParent,
            128, Glacier::FT_MENU, true, static_cast<Glacier::EAlignment>(1));
        SetLineWidth(m_pText, 540);
        m_pText->SetLineSpacing(-7);
        m_pText->SetText(body);
    }
}
