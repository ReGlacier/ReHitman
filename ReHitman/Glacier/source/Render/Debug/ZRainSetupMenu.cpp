#include <Glacier/Render/Debug/ZRainSetupMenu.h>
#include <Glacier/Render/Debug/ZDrawDebugText.h>
#include <Glacier/ZUniAssert.h>

#include <cstdio>
#include <cstring>


namespace Glacier
{
    namespace
    {
        // Item label buffers, editable in place: SetValues() rewrites the
        // trailing "0.00 " of each value row and the "On "/"Off" tail of the
        // ViewAlpha row (PS2 .data buffers at 0x9DCF10.., "Off" at 0x9DCFF0).
        char s_ViewAlphaText[] = " ViewAlpha On  ";
        char s_BlurText[] = " Blur      0.00 ";
        char s_GainText[] = " Gain      0.00 ";
        char s_MinText[] = " Min       0.00 ";
        char s_MaxText[] = " Max       0.00 ";
        char s_RainFacText[] = " RainFac 0.00 ";
        char s_SizeText[] = " Size      0.00 ";
        char s_Frame0Text[] = "Frame0   0.00 ";
        char s_Frame1Text[] = "Frame1   0.00 ";
        char s_Frame2Text[] = "Frame2   0.00 ";
        char s_DistFadeText[] = "DistFade 0.00 ";
        char s_NearFarText[] = "NearFar  0.00 ";
        char s_RndBandText[] = "RndBand  0.00 ";

        ZSimpleMenuItem s_RainSetupItems[] = {
            { s_ViewAlphaText, &Glacier::ToggleViewAlpha },
            { s_BlurText,      nullptr                   },
            { s_GainText,      nullptr                   },
            { s_MinText,       nullptr                   },
            { s_MaxText,       nullptr                   },
            { s_RainFacText,   nullptr                   },
            { s_SizeText,      nullptr                   },
            { s_Frame0Text,    nullptr                   },
            { s_Frame1Text,    nullptr                   },
            { s_Frame2Text,    nullptr                   },
            { s_DistFadeText,  nullptr                   },
            { s_NearFarText,   nullptr                   },
            { s_RndBandText,   nullptr                   },
            { nullptr,         nullptr                   },
        };

        ZSimpleMenu s_RainSetupMenu = {
            nullptr,
            nullptr,
            &Glacier::RainMoveLeft,
            &Glacier::RainMoveRight,
            s_RainSetupItems,
        };

        // PS2 GetValue (0x43A6F0) maps menu row - 1 onto a float[12] block at
        // view +0x100..+0x12C; the slots below are that permutation. The ViewAlpha
        // toggle is a separate byte at view +0x8D80 (ToggleView 0x43AA24).
        // TODO: Finish me after the PC rain params home is reversed.
        constexpr int32_t RAIN_VALUE_SLOTS[ZRainSetupMenu::VALUE_COUNT] = {
            0, 3, 2, 1, 7, 8, 4, 5, 6, 9, 10, 11,
        };
    }

    ZRainSetupMenu g_RainSetupMenu;

    ZRainSetupMenu::SRainSetupData g_RainSetupData {};

    ZRainSetupMenu::ZRainSetupMenu()
        : m_pRainSetup(nullptr)
    {
        // Do nothing (the PS2 ctor only installs the vtable)
    }

    float* ZRainSetupMenu::GetValue(int32_t lIndex)
    {
        ZASSERT(lIndex < VALUE_COUNT);
        ZASSERT(m_pRainSetup);

        auto* pData = static_cast<SRainSetupData*>(m_pRainSetup);
        return &pData->m_fValues[RAIN_VALUE_SLOTS[lIndex]];
    }

    void ZRainSetupMenu::BeginEdit()
    {
        m_pCurrentMenu = &s_RainSetupMenu;
        ZSimpleDebugMenu::BeginEdit();
        SetValues();
    }

    void ZRainSetupMenu::EndEdit()
    {
        ZSimpleDebugMenu::EndEdit();
    }

    void ZRainSetupMenu::ToggleView()
    {
        auto* pData = static_cast<SRainSetupData*>(m_pRainSetup);
        pData->m_bViewAlpha = !pData->m_bViewAlpha;
        SetValues();
    }

    void ZRainSetupMenu::SetValues()
    {
        for (uint32_t i = 0; i < VALUE_COUNT; ++i)
        {
            char* pText = s_RainSetupItems[i + 1].pText;
            std::sprintf(pText + std::strlen(pText) - 5, "%.2f ", *GetValue(i));
        }

        std::strcpy(s_RainSetupItems[0].pText + 11,
            static_cast<SRainSetupData*>(m_pRainSetup)->m_bViewAlpha ? "On " : "Off");
    }

    void ZRainSetupMenu::MoveLeft(bool bRepeat)
    {
        if (KeyRepeatWait(bRepeat))
            return;

        float* fValue = GetValue(m_lSelectedMenuItem - 1);
        *fValue -= 0.01f;
        if (*fValue < 0.0f)
            *fValue = 0.0f;

        SetValues();
    }

    void ZRainSetupMenu::MoveRight(bool bRepeat)
    {
        if (KeyRepeatWait(bRepeat))
            return;

        float* fValue = GetValue(m_lSelectedMenuItem - 1);
        *fValue += 0.01f;
        if (*fValue > 1.0f)
            *fValue = 1.0f;

        SetValues();
    }

    void ToggleViewAlpha(ZSimpleDebugMenu* pMenu)
    {
        static_cast<ZRainSetupMenu*>(pMenu)->ToggleView();
    }

    void RainMoveLeft(ZSimpleDebugMenu* pMenu, bool bRepeat)
    {
        static_cast<ZRainSetupMenu*>(pMenu)->MoveLeft(bRepeat);
    }

    void RainMoveRight(ZSimpleDebugMenu* pMenu, bool bRepeat)
    {
        static_cast<ZRainSetupMenu*>(pMenu)->MoveRight(bRepeat);
    }

    // Registration site: ZRenderViewBase::Init -- the PC analog of the PS2
    // ZOldViewPS2::Init (0x43AF20). On PS2 pData was the owning view; on PC the
    // view has no rain fields, so pData is the standalone g_RainSetupData block.
    void EnableRainSetupMenu(const void* pData, bool bActive)
    {
        g_RainSetupMenu.m_pRainSetup = const_cast<void*>(pData);

        if (bActive)
            g_RainSetupMenu.BeginEdit();
        else
            g_RainSetupMenu.Update();
    }
}
