#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Audio/ZSoundObject.h>


namespace Glacier
{
    namespace
    {
        // PC 0x4390C0: decode a character while retaining the original byte span.
        uint32_t ReadTextCharacter(const char*& pText)
        {
            const uint8_t first = static_cast<uint8_t>(*pText);
            if (first == 0)
                return 0;

            uint8_t mask = 0x80;
            uint32_t prefixLength = 1;
            if ((first & mask) != 0)
            {
                do
                {
                    mask >>= 1;
                    ++prefixLength;
                }
                while ((first & mask) != 0);
            }

            const uint32_t byteLength = prefixLength > 1 ? prefixLength - 1 : 1;
            uint32_t payloadMask = 0xFE;
            for (uint32_t i = prefixLength; i < 7; ++i)
                payloadMask <<= 1;

            uint32_t character = first & ~payloadMask;
            for (uint32_t i = 1; i < byteLength; ++i)
                character = (character << 6) | (static_cast<uint8_t>(pText[i]) & 0x3F);
            pText += byteLength;
            return character;
        }
    }

    ZTextBlock::ZTextBlock()
    {
        m_pWinGroupText = nullptr;
        m_iLineSpace = 0;
        m_iWidth = 400;
    }

    ZTextBlock::~ZTextBlock()
    {
    }

    void ZTextBlock::readParams(const char** ppParams, ZMenuElements* pElems)
    {
        IGUIElement::readParams(ppParams, pElems);

        GuiOption::readString(m_sText, "Text", ppParams);
        GuiOption::readInt(m_iLineSpace, ppParams, "LineSpace");
        GuiOption::readInt(m_iWidth, ppParams, "Width");
    }

    ZGUIElementLink ZTextBlock::Setup(float* pfPos, ZResourceManager* pResourceManager, ZWINGROUP* pGroup)
    {
        ZASSERT(m_pWinGroupText == nullptr);

        const ZVector2 vPos { pfPos[0], pfPos[1] };
        m_pWinGroupText = pResourceManager->GetTextGroup(vPos, m_pColorSet, pGroup, 128, m_eFontType, m_bShadow, m_eAlignment);

        if (!m_pWinGroupText)
            return ZGUIElementLink();

        SetLineSpace(m_pWinGroupText, m_iLineSpace);
        SetLineWidth(m_pWinGroupText, m_iWidth);

        SetText();

        float aSize[2];
        GetSize(m_pWinGroupText, aSize);
        return ZGUIElementLink(aSize[0], aSize[1]);
    }

    void ZTextBlock::ReleaseResources(ZResourceManager* pResourceManager)
    {
        if (m_pWinGroupText)
        {
            pResourceManager->ReleaseTextGroup(m_pWinGroupText);
            m_pWinGroupText = nullptr;
        }
    }

    void ZTextBlock::SetText()
    {
        const char* pText = m_sText.c_str();
        if (*pText == '%')
            ++pText;
        else
            pText = g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface", pText);

        // PC 0x463C80 removes brace tokens rather than inserting game icons.
        zstring sText;
        const char* pSegment = pText;
        while (const uint32_t character = ReadTextCharacter(pText))
        {
            if (character == '{')
            {
                while (*pText && *pText != '}')
                    ++pText;
                if (*pText == '\0')
                    break;
                ++pText;
            }
            else
            {
                sText.append(pSegment, static_cast<uint32_t>(pText - pSegment));
            }
            pSegment = pText;
        }
        m_pWinGroupText->SetText(sText.c_str());
    }

    ZTextBlockSpeech::ZTextBlockSpeech()
    {
        m_iSoundIdLocale = 0;
        m_iSoundRef = 0;
        m_bShowText = true;
    }

    ZTextBlockSpeech::~ZTextBlockSpeech()
    {
    }

    void ZTextBlockSpeech::readParams(const char** ppParams, ZMenuElements* pElems)
    {
        ZTextBlock::readParams(ppParams, pElems);

        GuiOption::readBool(&m_bShowText, ppParams, "ShowText", false);
    }

    ZGUIElementLink ZTextBlockSpeech::Setup(float* pfPos, ZResourceManager* pResourceManager, ZWINGROUP* pGroup)
    {
        if (!m_iSoundIdLocale)
        {
            zstring sResource = zstring("AllLevels/Interface/") + m_sText.c_str();
            if (g_pEngineData->m_pLocaleResources->HasResource(sResource.c_str()))
            {
                Resource resource;
                g_pEngineData->m_pLocaleResources->GetResource(sResource.c_str(), &resource);
                m_iSoundIdLocale = resource.GetSoundResourceId();
            }
        }

        if (m_iSoundIdLocale)
        {
            CCom* pSceneCom = g_pEngineData->GetSceneCom();
            int iTitleMusicRef = 0;
            pSceneCom->GetVal("TitleMusic", &iTitleMusicRef);
            ZGEOM* pGeom = ZGEOM::RefToPtr(static_cast<ZREF>(iTitleMusicRef));
            if (pGeom)
            {
                ZSoundObject* pTitleMusic = static_cast<ZSNDOBJ*>(pGeom)->GetSoundObject();
                if (pTitleMusic)
                    pTitleMusic->SetVolumeAttenuation(0.125f);
            }

            m_iSoundRef = pGroup->AddSound2d(static_cast<int>(m_iSoundIdLocale));

            ZSoundObject* pSoundObject = g_pEngineData->SRefToPtr(m_iSoundRef);
            if (pSoundObject)
                pSoundObject->SetPriority(8);
        }

        return ZTextBlock::Setup(pfPos, pResourceManager, pGroup);
    }

    void ZTextBlockSpeech::ReleaseResources(ZResourceManager* pResourceManager)
    {
        if (m_iSoundRef)
        {
            ZSoundObject* pSoundObject = g_pEngineData->SRefToPtr(m_iSoundRef);
            if (pSoundObject)
            {
                pSoundObject->Stop();
                ZSoundObject::DestroyAndRelease(pSoundObject);
            }
        }

        ZTextBlock::ReleaseResources(pResourceManager);
    }

    void ZTextBlockSpeech::SetText()
    {
        if (m_bShowText)
            ZTextBlock::SetText();
    }
}
