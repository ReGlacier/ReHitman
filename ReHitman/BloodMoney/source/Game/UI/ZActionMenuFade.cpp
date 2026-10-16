#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/System/ZSysInterface.h>
#include <cctype>
#include <clocale>
#include <cstring>

namespace Hitman
{
    int32_t ZActionMenuFade::m_lFadeAllInstances = 0;
    int32_t ZActionMenuFade::m_lNumFadingInstances = 2;

    void ZActionMenuFade::Init()
    {
        m_fVisibility = 1.0f;
        m_fCurrentAlpha = 254.0f;
        m_lNumFadingInstances = 2;
        m_lFadeAllInstances = 0;
        m_bMenuOpen = false;
        m_bInitsDone = false;
        m_bDisabled = false;
        m_bUseBigButtonSymbol_PcOnly = false;
        ZASSERT(m_pBaseGeom);
        static_cast<Glacier::ZWINDOW*>(m_pBaseGeom)->m_lGroupCon |= 0x400u;
    }

    void ZActionMenuFade::FrameUpdate()
    {
        const double step = static_cast<double>(Glacier::g_pSysInterface->m_fActualTimeDelta) * 2.0;
        if (m_lFadeAllInstances == 1)
        {
            if (m_fVisibility >= 1.0f)
                return;
            const double visibility = m_fVisibility + step;
            m_fVisibility = static_cast<float>(visibility);
            if (visibility >= 1.0)
            {
                m_fVisibility = 1.0f;
                if (m_lNumFadingInstances == 1)
                {
                    m_lFadeAllInstances = 0;
                    m_lNumFadingInstances = 2;
                }
                else
                    --m_lNumFadingInstances;
            }
            SetVisibility(m_fVisibility * m_fVisibility);
        }
        if (m_lFadeAllInstances == -1 && !m_bMenuOpen)
        {
            const double visibility = m_fVisibility - step;
            m_fVisibility = static_cast<float>(visibility);
            if (visibility <= 0.2)
            {
                m_fVisibility = 0.2f;
                if (m_lNumFadingInstances == 1)
                {
                    m_lFadeAllInstances = 0;
                    m_lNumFadingInstances = 2;
                }
                else
                    --m_lNumFadingInstances;
            }
            SetVisibility(m_fVisibility * m_fVisibility);
        }
    }

    void ZActionMenuFade::SetModified(bool modified)
    {
        if (!m_bInitsDone)
            return;
        m_pMoreSymbol->m_bModified = modified;
        m_pFocusBar->m_bModified = modified;
        if (m_pButtonSymbol)
            m_pButtonSymbol->m_bModified = modified;
        if (m_bUseBigButtonSymbol_PcOnly)
            m_pBigButtonSymbol_PcOnly->m_bModified = modified;
        m_pButtonSymbolChar_PcOnly->m_bModified = modified;
        m_pButtonSymbolChar_PcOnlyOutline->m_bModified = modified;
    }

    void ZActionMenuFade::AppendUppercaseText(Glacier::zstring& destination, const char* text)
    {
        // PC 0x463D10 and 0x438FE0: decode, uppercase, then encode each UTF-8 codepoint.
        std::setlocale(LC_ALL, "danish");
        while (*text)
        {
            uint32_t character = static_cast<uint8_t>(*text++);
            if (character >= 0x80)
            {
                const int continuationCount = character < 0xE0 ? 1 : character < 0xF0 ? 2 : 3;
                character &= continuationCount == 1 ? 0x1Fu : continuationCount == 2 ? 0x0Fu : 0x07u;
                for (int index = 0; index < continuationCount; ++index)
                    character = (character << 6) | (static_cast<uint8_t>(*text++) & 0x3Fu);
            }
            switch (character)
            {
            case 223: break;
            case 224: case 225: case 228: case 231: case 233: case 241:
            case 243: case 244: case 246: case 252:
                character -= 32;
                break;
            default:
                if (character <= 255)
                    character = static_cast<uint32_t>(std::toupper(static_cast<int>(character)));
                break;
            }
            char encoded[4];
            uint32_t length;
            if (character <= 0x7F)
            {
                encoded[0] = static_cast<char>(character);
                length = 1;
            }
            else if (character <= 0x7FF)
            {
                encoded[0] = static_cast<char>((character >> 6) | 0xC0);
                encoded[1] = static_cast<char>((character & 0x3F) | 0x80);
                length = 2;
            }
            else if (character <= 0xFFFF)
            {
                encoded[0] = static_cast<char>((character >> 12) | 0xE0);
                encoded[1] = static_cast<char>(((character >> 6) & 0x3F) | 0x80);
                encoded[2] = static_cast<char>((character & 0x3F) | 0x80);
                length = 3;
            }
            else
            {
                encoded[0] = static_cast<char>((character >> 18) | 0xF0);
                encoded[1] = static_cast<char>(((character >> 12) & 0x3F) | 0x80);
                encoded[2] = static_cast<char>(((character >> 6) & 0x3F) | 0x80);
                encoded[3] = static_cast<char>((character & 0x3F) | 0x80);
                length = 4;
            }
            destination.append(encoded, length);
        }
        std::setlocale(LC_ALL, "C");
    }
    void ZActionMenuFade::UpdateButtonSymbols()
    {
        const char* name = m_pBaseGeom->BaseGeom()->m_Name;
        if (!name) name = "<NONAME>";
        const bool pickup = std::strstr(name, "Pickup") != nullptr;
        const char* action = pickup ? "PickupFast"
            : std::strstr(name, "Action") ? "ActionMenuFast" : "DropItem";
        Glacier::zstring key(Glacier::Action::instance->GetSystemKeyName(action, true));
        if (key.empty())
        {
            // PC queries the fallback name but does not assign it to the displayed key.
            Glacier::Action::instance->GetKeyName(action);
            return;
        }
        if (key.length() > 1)
        {
            bool usePickupLabel = false;
            if (pickup)
            {
                constexpr int PickupBindingIndex = 21;
                int device;
                int control;
                auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
                linking.GetControlBinding(PickupBindingIndex, device, control);
                usePickupLabel = control == -1;
            }
            if (usePickupLabel)
                key = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                    "AllLevels/Interface/KeyConfiguration", "PickupSPC");
            else
                key = Glacier::zstring(key, 0, 3);
            m_bUseBigButtonSymbol_PcOnly = true;
        }
        else
            m_bUseBigButtonSymbol_PcOnly = false;
        char utf8[128];
        Glacier::zstring::CStrToUTF8(utf8, key.c_str(), sizeof(utf8));
        Glacier::zstring uppercase;
        AppendUppercaseText(uppercase, utf8);
        m_pButtonSymbolChar_PcOnly->SetText(uppercase.c_str());
        m_pButtonSymbolChar_PcOnlyOutline->SetText(uppercase.c_str());
    }

    void ZActionMenuFade::Disable()
    {
        // PC 0x6692F0: the original method names are inverted relative to m_bDisabled.
        ActivateFrameUpdate(false);
        m_bDisabled = false;
    }

    void ZActionMenuFade::Enable()
    {
        DeactivateFrameUpdate();
        m_bDisabled = true;
    }
}
