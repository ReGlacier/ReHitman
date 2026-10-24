#include <BloodMoney/Game/UI/ZHM3Options.h>

#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Render/Common.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRenderWintel.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>


namespace Hitman
{
    namespace
    {
        bool s_bPipCamEnabled = false;
        bool s_bAutoCrouchWhenTighteningFiberWire = false;
    }

    ZHM3Options::ZHM3Options()
        : m_bSettingPreset(false)
        , m_apszHM3Options{
            "PipCam",
            "AutoCrouchWhenTighteningFiberWire",
            "TextureResolution",
            "GammaValue",
            "Resolution",
            "LevelOfDetail",
            "PostFilterLOD",
            "GfxRenderQuality",
            "ShadowDetail",
            "SelfShadows",
            "BlurShadows",
            "Anisotropy",
            "EnableVSync",
            "Antialias"
        }
        , m_iAnisotropyCaps(0)
        , m_iAntialiasCaps(0)
        , m_iShadowDetail(-1)
        , m_iQualityPreset(0)
        , m_iResolution(-1)
        , m_iVSync(-1)
        , m_iAntialias(-1)
        , m_pGlobalCom(Glacier::g_pGlobalCOM)
        , m_bInitializeQualityPresets(true)
        , m_aQualityPresets{}
    {
    }

    ZHM3Options::~ZHM3Options() = default;

    int32_t ZHM3Options::GetEnum(const char* pszName) const
    {
        for (int32_t i = 0; i < EHM3_OPTION_COUNT; ++i)
        {
            if (m_apszHM3Options[i] && std::strcmp(m_apszHM3Options[i], pszName) == 0)
                return i;
        }

        return EHM3_OPTION_COUNT;
    }

    int32_t ZHM3Options::GetOptionValue(const char* pszName, int32_t iDefault)
    {
        const int32_t iOption = GetEnum(pszName);
        if (iOption == EHM3_OPTION_COUNT)
        {
            const int32_t iDefaultOption = GetDefaultEnum(pszName);
            ZASSERT(iDefaultOption != EDEFAULT_OPTION_COUNT);
            return GetDefaultOptionValue(static_cast<EDEFAULT_OPTION>(iDefaultOption), iDefault);
        }

        return GetHM3OptionValue(static_cast<EHM3_OPTIONS>(iOption), iDefault);
    }

    void ZHM3Options::SetOptionValue(const char* pszName, int32_t iValue, int32_t iPlayer)
    {
        const int32_t iOption = GetEnum(pszName);
        if (iOption == EHM3_OPTION_COUNT)
        {
            const int32_t iDefaultOption = GetDefaultEnum(pszName);
            ZASSERT(iDefaultOption != EDEFAULT_OPTION_COUNT);
            SetDefaultOptionValue(static_cast<EDEFAULT_OPTION>(iDefaultOption), iValue, iPlayer);
            return;
        }

        SetHM3OptionValue(static_cast<EHM3_OPTIONS>(iOption), iValue, iPlayer);
        switch (iOption)
        {
        case EHM3_OPTION_TEXTURE_RESOLUTION:
        case EHM3_OPTION_LEVEL_OF_DETAIL:
        case EHM3_OPTION_POST_FILTER_LOD:
        case EHM3_OPTION_SHADOW_DETAIL:
        case EHM3_OPTION_SELF_SHADOWS:
        case EHM3_OPTION_ANISOTROPY:
        case EHM3_OPTION_ANTIALIAS:
            if (!m_bSettingPreset)
            {
                m_iQualityPreset = 4;
                NotifyOptionsChanged();
            }
            break;
        default:
            break;
        }
    }

    void ZHM3Options::GetOptionTextValue(const char* pszName, Glacier::zstring& rText)
    {
        switch (GetEnum(pszName))
        {
        case EHM3_OPTION_RESOLUTION:
        {
            const int32_t iResolution = GetOptionValue(pszName, 0);
            const auto* pResolutions = static_cast<Glacier::ZRenderWintel*>(Glacier::g_pSysInterface->WindowFirst)->GetResolutions();
            static const char* s_apszAspect[] = {"4:3", "5:4", "16:9", "16:10"};
            rText.format(
                "%ix%i  -  ( %s )",
                pResolutions[iResolution].dwSizeX,
                pResolutions[iResolution].dwSizeY,
                s_apszAspect[pResolutions[iResolution].eAspect]);
            break;
        }
        case EHM3_OPTION_ANISOTROPY:
        {
            const int32_t iValue = GetOptionValue(pszName, 0);
            if (iValue)
                rText.format("%%x%i", 1 << iValue);
            else
                rText = Glacier::zstring(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                    "AllLevels/Interface/Options/PC", "Disabled"));
            break;
        }
        case EHM3_OPTION_ANTIALIAS:
            if (m_iAntialias)
                rText.format("%%x%i", m_iAntialias);
            else
                rText = Glacier::zstring(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                    "AllLevels/Interface/Options/PC", "Disabled"));
            break;
        default:
            break;
        }
    }

    void ZHM3Options::ApplyOptions()
    {
        auto* pRender = static_cast<Glacier::ZRenderWintelD3D*>(Glacier::g_pSysInterface->WindowFirst);
        bool bRendererChanged = false;

        if (m_iVSync != !Glacier::g_pRenderDll->m_bDisableVSync)
        {
            pRender->SetRenderState(Glacier::GLC_RENDERSTATE_VSYNC, m_iVSync);
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[EHM3_OPTION_ENABLE_VSYNC], m_iVSync != 0);
            bRendererChanged = true;
        }

        if (m_iAntialias != static_cast<int32_t>(Glacier::g_pRenderDll->m_lAntialias))
        {
            pRender->SetRenderState(Glacier::GLC_RENDERSTATE_ANTIALIAS, m_iAntialias);
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[EHM3_OPTION_ANTIALIAS], m_iAntialias);
            bRendererChanged = true;
        }

        const int32_t iResolution = GetOptionValue(m_apszHM3Options[EHM3_OPTION_RESOLUTION], 0);
        const auto* pResolutions = pRender->GetResolutions();
        if (Glacier::g_pSysInterface->m_lResolution[0] != static_cast<int32_t>(pResolutions[iResolution].dwSizeX)
            || Glacier::g_pSysInterface->m_lResolution[1] != static_cast<int32_t>(pResolutions[iResolution].dwSizeY))
        {
            pRender->ChangeResolution(&pResolutions[iResolution]);
            Glacier::zstring sResolution;
            sResolution.format("%ix%i", pResolutions[iResolution].dwSizeX, pResolutions[iResolution].dwSizeY);
            m_pConfiguration->SetGenericOption(m_apszHM3Options[EHM3_OPTION_RESOLUTION], sResolution.c_str());
            Glacier::g_pSysInterface->SetOption(m_apszHM3Options[EHM3_OPTION_RESOLUTION], sResolution.c_str());
            bRendererChanged = true;
        }

        if (m_iShadowDetail != Glacier::g_pSysInterface->m_lShadowDetail)
        {
            Glacier::g_pSysInterface->m_lShadowDetail = m_iShadowDetail;
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[EHM3_OPTION_SHADOW_DETAIL], m_iShadowDetail);
            bRendererChanged = true;
        }

        if (bRendererChanged)
            pRender->Clear();
    }

    Glacier::IOptionsInterface::EOPTION_TYPE ZHM3Options::GetOptionType(const char* pszName)
    {
        const int32_t iOption = GetEnum(pszName);
        if (iOption >= EHM3_OPTION_TEXTURE_RESOLUTION && iOption < EHM3_OPTION_COUNT)
            return EMainIni;
        return EProfile;
    }

    bool ZHM3Options::IsOptionEnabled(const char* pszName, int32_t iDefault)
    {
        switch (GetEnum(pszName))
        {
        case EHM3_OPTION_POST_FILTER_LOD:
            return (Glacier::g_pGameData && Glacier::g_pGameData->IsFrontEnd()) || Glacier::g_pPostFilter != nullptr;
        case EHM3_OPTION_SELF_SHADOWS:
        case EHM3_OPTION_BLUR_SHADOWS:
            if (m_iShadowDetail == -1)
                m_iShadowDetail = Glacier::g_pSysInterface->m_lShadowDetail;
            return m_iShadowDetail > 0;
        case EHM3_OPTION_ANISOTROPY:
        {
            Glacier::_GLC_RENDERCAPS caps{};
            static_cast<Glacier::ZRenderWintel*>(Glacier::g_pSysInterface->WindowFirst)->GetRenderCaps(&caps);
            return (caps.dwCaps & 1) != 0;
        }
        case EHM3_OPTION_ANTIALIAS:
            return Glacier::g_pSysInterface->m_bFullScreen;
        default:
            return true;
        }
    }

    bool ZHM3Options::UseDynamicBounds(const char* pszName, int32_t& rLower, int32_t& rUpper)
    {
        rLower = 0;
        switch (GetEnum(pszName))
        {
        case EHM3_OPTION_RESOLUTION:
        {
            const auto* pResolutions = static_cast<Glacier::ZRenderWintel*>(Glacier::g_pSysInterface->WindowFirst)->GetResolutions();
            rUpper = 0;
            while (pResolutions[rUpper].dwSizeX)
                ++rUpper;
            --rUpper;
            return false;
        }
        case EHM3_OPTION_ANISOTROPY:
        {
            const auto* pRender = static_cast<Glacier::ZRenderWintelD3D*>(Glacier::g_pSysInterface->WindowFirst);
            m_iAnisotropyCaps = static_cast<int32_t>(pRender->m_d3dCaps.MaxAnisotropy);
            rUpper = 0;
            for (uint32_t lMaximum = pRender->m_d3dCaps.MaxAnisotropy; lMaximum > 1; lMaximum >>= 1)
                ++rUpper;
            return true;
        }
        case EHM3_OPTION_ANTIALIAS:
        {
            Glacier::_GLC_RENDERCAPS caps{};
            static_cast<Glacier::ZRenderWintel*>(Glacier::g_pSysInterface->WindowFirst)->GetRenderCaps(&caps);
            m_iAntialiasCaps = static_cast<int32_t>(caps.dwMultiSample);
            rUpper = 0;
            for (int32_t i = 0; i < 16; ++i)
            {
                if (m_iAntialiasCaps & (1 << i))
                    ++rUpper;
            }
            return true;
        }
        default:
            return false;
        }
    }

    void ZHM3Options::SaveOptions(int32_t* pValues, int32_t iCount, int32_t iPlayer)
    {
        ZASSERT(iCount > EHM3_OPTION_COUNT);
        for (int32_t i = 0; i < EHM3_OPTION_COUNT; ++i)
        {
            if (GetOptionType(m_apszHM3Options[i]) == EProfile)
                pValues[i] = GetHM3OptionValue(static_cast<EHM3_OPTIONS>(i), iPlayer);
        }
        ZDefaultOptions::SaveOptions(pValues + EHM3_OPTION_COUNT, iCount - EHM3_OPTION_COUNT, iPlayer);
    }

    void ZHM3Options::LoadOptions(const int32_t* pValues, int32_t iCount, int32_t iPlayer)
    {
        ZASSERT(iCount > EHM3_OPTION_COUNT);
        for (int32_t i = 0; i < EHM3_OPTION_COUNT; ++i)
        {
            if (GetOptionType(m_apszHM3Options[i]) == EProfile)
                SetHM3OptionValue(static_cast<EHM3_OPTIONS>(i), pValues[i], iPlayer);
        }
        ZDefaultOptions::LoadOptions(pValues + EHM3_OPTION_COUNT, iCount - EHM3_OPTION_COUNT, iPlayer);
    }

    int32_t ZHM3Options::GetSize()
    {
        int32_t iSize = ZDefaultOptions::GetSize();
        for (int32_t i = 0; i < EHM3_OPTION_COUNT; ++i)
        {
            if (GetOptionType(m_apszHM3Options[i]) == EProfile)
                ++iSize;
        }
        return iSize;
    }

    int32_t ZHM3Options::GetHM3OptionValue(EHM3_OPTIONS eOption, int32_t iPlayer)
    {
        switch (eOption)
        {
        case EHM3_OPTION_PIP_CAM:
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (pGameData && pGameData->m_pEventCamera)
                return pGameData->m_pEventCamera->m_bPipCamEnabled;
            return s_bPipCamEnabled;
        }
        case EHM3_OPTION_AUTO_CROUCH_WHEN_TIGHTENING_FIBER_WIRE:
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            return pGameData && pGameData->m_Hitman3
                ? pGameData->m_Hitman3->m_bAutoCrouchWhenTighteningFiberWire
                : s_bAutoCrouchWhenTighteningFiberWire;
        }
        case EHM3_OPTION_TEXTURE_RESOLUTION:
            return 3 - Glacier::g_pSysInterface->m_lTextureResolution[0];
        case EHM3_OPTION_GAMMA_VALUE:
            return static_cast<int32_t>(Glacier::g_pRenderDll->m_fGammaValue * 10.0f + 0.1f);
        case EHM3_OPTION_RESOLUTION:
            if (m_iResolution == -1)
            {
                const int32_t iWidth = Glacier::g_pSysInterface->m_bFullScreen
                    ? Glacier::g_pSysInterface->m_lResolution[0]
                    : Glacier::g_pSysInterface->m_lMainRenderResolution[0];
                const int32_t iHeight = Glacier::g_pSysInterface->m_bFullScreen
                    ? Glacier::g_pSysInterface->m_lResolution[1]
                    : Glacier::g_pSysInterface->m_lMainRenderResolution[1];
                m_iResolution = 0;
                const auto* pResolutions = static_cast<Glacier::ZRenderWintel*>(Glacier::g_pSysInterface->WindowFirst)->GetResolutions();
                while (pResolutions[m_iResolution].dwSizeX
                    && (pResolutions[m_iResolution].dwSizeX != static_cast<uint32_t>(iWidth)
                        || pResolutions[m_iResolution].dwSizeY != static_cast<uint32_t>(iHeight)))
                    ++m_iResolution;
            }
            return m_iResolution;
        case EHM3_OPTION_LEVEL_OF_DETAIL:
            return m_pConfiguration->GetGenericInt(m_apszHM3Options[eOption], 1);
        case EHM3_OPTION_POST_FILTER_LOD:
            return static_cast<int32_t>(Glacier::g_pRenderDll->m_fPostFilterLOD);
        case EHM3_OPTION_GFX_RENDER_QUALITY:
        {
            InitializeQualityPresets(iPlayer);
            m_iQualityPreset = 4;
            for (int32_t iPreset = 0; iPreset < 4; ++iPreset)
            {
                bool bMatches = true;
                for (const SQualityPreset& preset : m_aQualityPresets)
                {
                    if (GetHM3OptionValue(static_cast<EHM3_OPTIONS>(preset.m_iOption), iPlayer) != preset.m_aiValues[iPreset])
                    {
                        bMatches = false;
                        break;
                    }
                }
                if (bMatches)
                {
                    m_iQualityPreset = iPreset;
                    break;
                }
            }
            return m_iQualityPreset;
        }
        case EHM3_OPTION_SHADOW_DETAIL:
            if (m_iShadowDetail == -1)
                m_iShadowDetail = Glacier::g_pSysInterface->m_lShadowDetail;
            return m_iShadowDetail;
        case EHM3_OPTION_SELF_SHADOWS:
            return !Glacier::g_bSelfShadows;
        case EHM3_OPTION_BLUR_SHADOWS:
            return Glacier::g_bBlurShadows;
        case EHM3_OPTION_ANISOTROPY:
        {
            int32_t iValue = static_cast<int32_t>(Glacier::g_pRenderDll->m_lAnisotropy);
            int32_t iResult = 0;
            while ((iValue >>= 1) != 0)
                ++iResult;
            return iResult;
        }
        case EHM3_OPTION_ENABLE_VSYNC:
            if (m_iVSync == -1)
                m_iVSync = !Glacier::g_pRenderDll->m_bDisableVSync;
            return m_iVSync;
        case EHM3_OPTION_ANTIALIAS:
            if (m_iAntialias == -1)
                m_iAntialias = static_cast<int32_t>(Glacier::g_pRenderDll->m_lAntialias);
            if (!m_iAntialias)
                return 0;
            {
                int32_t iResult = 0;
                for (int32_t i = 0; i < m_iAntialias; ++i)
                {
                    if (m_iAntialiasCaps & (1 << i))
                        ++iResult;
                }
                return iResult;
            }
        default:
            ZASSERT(false);
            return 0;
        }
    }

    void ZHM3Options::SetHM3OptionValue(EHM3_OPTIONS eOption, int32_t iValue, int32_t iPlayer)
    {
        auto* pRender = static_cast<Glacier::ZRenderWintelD3D*>(Glacier::g_pSysInterface->WindowFirst);
        switch (eOption)
        {
        case EHM3_OPTION_PIP_CAM:
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            s_bPipCamEnabled = iValue == 1;
            if (pGameData && pGameData->m_pEventCamera)
                pGameData->m_pEventCamera->SetPipCamEnabled(s_bPipCamEnabled);
            break;
        }
        case EHM3_OPTION_AUTO_CROUCH_WHEN_TIGHTENING_FIBER_WIRE:
        {
            s_bAutoCrouchWhenTighteningFiberWire = iValue != 0;
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (pGameData && pGameData->m_Hitman3)
                pGameData->m_Hitman3->m_bAutoCrouchWhenTighteningFiberWire = s_bAutoCrouchWhenTighteningFiberWire;
            break;
        }
        case EHM3_OPTION_TEXTURE_RESOLUTION:
            Glacier::g_pSysInterface->m_lTextureResolution[0] = 3 - iValue;
            Glacier::g_pSysInterface->m_lTextureResolution[1] = Glacier::g_pSysInterface->m_lTextureResolution[0];
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[eOption], Glacier::g_pSysInterface->m_lTextureResolution[0]);
            break;
        case EHM3_OPTION_GAMMA_VALUE:
            pRender->SetGammaValue(static_cast<float>(iValue) * 0.1f);
            m_pConfiguration->SetGenericOptionValue<float>(m_apszHM3Options[eOption], static_cast<float>(iValue) * 0.1f);
            break;
        case EHM3_OPTION_RESOLUTION:
        {
            m_iResolution = iValue;
            Glacier::zstring sResolution;
            GetOptionTextValue(m_apszHM3Options[eOption], sResolution);
            m_pConfiguration->SetGenericOption(m_apszHM3Options[eOption], sResolution.c_str());
            Glacier::g_pSysInterface->SetOption(m_apszHM3Options[eOption], sResolution.c_str());
            break;
        }
        case EHM3_OPTION_LEVEL_OF_DETAIL:
            pRender->SetRenderState(Glacier::GLC_RENDERSTATE_LOD, iValue);
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[eOption], iValue);
            break;
        case EHM3_OPTION_POST_FILTER_LOD:
            Glacier::g_pRenderDll->m_fPostFilterLOD = static_cast<float>(iValue);
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[eOption], iValue);
            break;
        case EHM3_OPTION_GFX_RENDER_QUALITY:
            InitializeQualityPresets(iPlayer);
            m_iQualityPreset = iValue;
            if (m_iQualityPreset != 4)
            {
                m_bSettingPreset = true;
                for (const SQualityPreset& preset : m_aQualityPresets)
                    SetOptionValue(m_apszHM3Options[preset.m_iOption], preset.m_aiValues[m_iQualityPreset], iPlayer);
                m_bSettingPreset = false;
                NotifyOptionsChanged();
            }
            break;
        case EHM3_OPTION_SHADOW_DETAIL:
            m_iShadowDetail = iValue;
            break;
        case EHM3_OPTION_SELF_SHADOWS:
            Glacier::g_bSelfShadows = iValue == 0;
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[eOption], iValue);
            break;
        case EHM3_OPTION_BLUR_SHADOWS:
            Glacier::g_bBlurShadows = iValue != 0;
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[eOption], iValue == 0);
            break;
        case EHM3_OPTION_ANISOTROPY:
        {
            const int32_t iAnisotropy = iValue > 0 ? 1 << iValue : 0;
            pRender->SetRenderState(Glacier::GLC_RENDERSTATE_ANISOTROPY, iAnisotropy);
            m_pConfiguration->SetGenericOptionValue<int>(m_apszHM3Options[eOption], iAnisotropy);
            break;
        }
        case EHM3_OPTION_ENABLE_VSYNC:
            m_iVSync = iValue;
            break;
        case EHM3_OPTION_ANTIALIAS:
        {
            m_iAntialias = 0;
            int32_t iRemaining = iValue;
            int32_t iMask = 1;
            while (iRemaining && iMask)
            {
                if (m_iAntialiasCaps & iMask)
                    --iRemaining;
                iMask <<= 1;
                ++m_iAntialias;
            }
            break;
        }
        default:
            ZASSERT(false);
            break;
        }
    }

    void ZHM3Options::InitializeQualityPresets(int32_t iPlayer)
    {
        if (!m_bInitializeQualityPresets)
            return;

        m_aQualityPresets[0] = {EHM3_OPTION_SHADOW_DETAIL, {0, 1, 2, 2}};
        m_aQualityPresets[1] = {EHM3_OPTION_SELF_SHADOWS, {0, 0, 0, 1}};
        m_aQualityPresets[2] = {EHM3_OPTION_POST_FILTER_LOD, {0, 1, 1, 2}};
        m_aQualityPresets[3] = {EHM3_OPTION_LEVEL_OF_DETAIL, {0, 1, 1, 2}};
        m_aQualityPresets[4] = {EHM3_OPTION_ANISOTROPY, {0, 0, 0, 0}};
        m_aQualityPresets[5] = {EHM3_OPTION_TEXTURE_RESOLUTION, {0, 0, 1, 2}};
        m_aQualityPresets[6] = {EHM3_OPTION_ANTIALIAS, {0, 0, 0, 0}};
        m_aQualityPresets[7] = {EHM3_OPTION_BLUR_SHADOWS, {1, 1, 1, 0}};

        int32_t iLower = 0;
        int32_t iUpper = 0;
        UseDynamicBounds(m_apszHM3Options[EHM3_OPTION_ANISOTROPY], iLower, iUpper);
        for (int32_t i = 0; i < 4; ++i)
            m_aQualityPresets[4].m_aiValues[i] = static_cast<int32_t>(static_cast<float>(i + 1) * (static_cast<float>(iUpper) * 0.25f));

        UseDynamicBounds(m_apszHM3Options[EHM3_OPTION_ANTIALIAS], iLower, iUpper);
        for (int32_t i = 0; i < 4; ++i)
            m_aQualityPresets[6].m_aiValues[i] = static_cast<int32_t>(static_cast<float>(i + 1) * (static_cast<float>(iUpper) * 0.25f));

        m_bInitializeQualityPresets = false;
    }

    void ZHM3Options::ResetRenderDefaults()
    {
        const bool frontend = Glacier::g_pGameData->IsFrontEnd();
        if (frontend)
            SetOptionValue(m_apszHM3Options[EHM3_OPTION_TEXTURE_RESOLUTION], 3, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_GAMMA_VALUE], 10, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_LEVEL_OF_DETAIL], 1, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_POST_FILTER_LOD], 2, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_SHADOW_DETAIL], 2, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_SELF_SHADOWS], 1, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_BLUR_SHADOWS], 1, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_ANISOTROPY], 0, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_ENABLE_VSYNC], 1, 0);
        SetOptionValue(m_apszHM3Options[EHM3_OPTION_ANTIALIAS], 0, 0);
        if (frontend)
        {
            const auto* resolutions = static_cast<Glacier::ZRenderWintel*>(Glacier::g_pSysInterface->WindowFirst)->GetResolutions();
            int32_t index = 0;
            while (resolutions[index].dwSizeX &&
                (resolutions[index].dwSizeX != 1024 || resolutions[index].dwSizeY != 768))
                ++index;
            SetOptionValue(m_apszHM3Options[EHM3_OPTION_RESOLUTION], resolutions[index].dwSizeX ? index : 0, 0);
        }
        NotifyOptionsChanged();
    }

    void ZHM3Options::NotifyOptionsChanged()
    {
        if (!m_bSettingPreset)
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->InvalidateTopWindow();
    }
}
