#include <BloodMoney/Game/ZHM3DifficultySettings.h>
#include <Glacier/Filesystem/ZSysFile.h>
#include <Glacier/ZSTL/ZFilePath.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>
#include <climits>
#include <clocale>
#include <cstdlib>
#include <cstring>

namespace Hitman
{
    namespace
    {
        const char* const s_apszRanks[] = {"Rookie", "Normal", "Expert", "Professional"};
    }

    ZDifficultySettings::ZDifficultySettings()
        : m_bSettingsLoaded(false)
    {
        SetDefaultValues();
    }

    void ZDifficultySettings::SetDefaultValues()
    {
        // PC 0x69EF00 leaves the six trailing price fields undefined. Keep them
        // deterministic rather than copying uninitialized stack bytes.
        SDifficultySettings settings{};
        settings.fstanddowntime = 20.0f;
        settings.ffollowtrailtime = 0.0f;
        settings.fhunttargettracktime = 5.0f;
        settings.fseethroughdisguisedistance = 0.5f;
        settings.fseethroughdisguisespeed = 0.5f;
        settings.fforgetdisguisespeed = 2.0f;
        settings.frunsuspiciousrange = 0.0f;
        settings.faccuracymodifier = 1.0f;
        settings.fburstlength = 0.4f;
        settings.frofmultiplier = 1.0f;
        settings.faimspeed = 0.2f;
        settings.fdrawspeedmultiplier = 0.2f;
        settings.fshothearingrange = 20.0f;
        settings.fscreamhearingrange = 7.0f;
        settings.fcheckfootstepsbehindrange = 2.0f;
        settings.factorrelaxedvisionrange = 3000.0f;
        settings.factorrelaxedfov = 60.0f;
        settings.factoralertvisionrange = 5000.0f;
        settings.factoralertfov = 120.0f;
        settings.ffallingdamagemultiplier = 1.0f;
        settings.fusecoverpercentage = 0.75f;
        settings.fbleedtodeathtime = 10.0f;
        settings.fciviliansattackhmpercentage = 0.1f;
        settings.fcivilianhidetime = 5.0f;
        settings.flockpicktimemultiplier = 1.0f;
        settings.ffriskintrusiondecaytime = 1.0f;
        settings.fsmallweaponvisiblemultiplierciv = 1.0f;
        settings.fsmallweaponvisiblemultipliergrd = 1.0f;
        settings.ihitmanhitpoints = 60;
        settings.iguardhitpoints = 50;
        settings.icivilianhitpoints = 50;
        settings.itargethitpoints = 50;
        settings.bautoaim = false;
        settings.bheadshotsagainsthitman = false;
        settings.fmoneymultiplier = 1.0f;
        settings.fmaxmoneymultiplier = 2.0f;

        for (auto& rank : aSettings)
            rank = settings;
    }

    SDifficultySettings ZDifficultySettings::GetDifficultySettings(int iDifficulty)
    {
        ZASSERT(iDifficulty >= 0 && iDifficulty < 4);

        return aSettings[iDifficulty];
    }

    bool ZDifficultySettings::LoadDifficultySettings()
    {
        ZDifficultySettingsXMLReader reader(aSettings);
        std::setlocale(LC_NUMERIC, "English");
        const Glacier::ZFilePath path("DifficultySettings.xml");
        bool bLoaded = false;
        if (Glacier::g_pSysFile)
        {
            // PC 0x6D0320 passes NoBig=false to both GetSize and Load, with Offset=0.
            const int iSize = Glacier::g_pSysFile->GetSize(path.AsChar(), false);
            if (iSize > 0 && iSize < INT_MAX)
            {
                auto* pContents = static_cast<char*>(ZUniMemory::Allocate(iSize + 1));
                if (pContents)
                {
                    // SimpleXML error diagnostics print the remaining buffer as a string.
                    pContents[iSize] = '\0';
                    try
                    {
                        if (Glacier::g_pSysFile->Load(path.AsChar(), pContents, iSize, 0, false) == iSize)
                            bLoaded = reader.XML_Parse(pContents, iSize, 1) != 0;
                    }
                    catch (...)
                    {
                        ZUniMemory::Free(pContents);
                        throw;
                    }
                    ZUniMemory::Free(pContents);
                }
            }
        }
        // Like PC 0x69F6C0, a missing file still completes the load attempt.
        m_bSettingsLoaded = true;
        return bLoaded;
    }

    ZDifficultySettingsXMLReader::ZDifficultySettingsXMLReader(SDifficultySettings* pSettings)
        : m_pSettings(pSettings)
    {
    }

    void ZDifficultySettingsXMLReader::ReadFloat(float SDifficultySettings::* pField, const char** ppszAttrs)
    {
        for (int i = 0; i < 4; ++i)
        {
            if (const char* pszValue = GetAttr(ppszAttrs, s_apszRanks[i]))
                m_pSettings[i].*pField = static_cast<float>(std::atof(pszValue));
        }
    }

    void ZDifficultySettingsXMLReader::ReadInt(int SDifficultySettings::* pField, const char** ppszAttrs)
    {
        for (int i = 0; i < 4; ++i)
        {
            if (const char* pszValue = GetAttr(ppszAttrs, s_apszRanks[i]))
                m_pSettings[i].*pField = std::atoi(pszValue);
        }
    }

    void ZDifficultySettingsXMLReader::ReadBool(bool SDifficultySettings::* pField, const char** ppszAttrs)
    {
        for (int i = 0; i < 4; ++i)
        {
            if (const char* pszValue = GetAttr(ppszAttrs, s_apszRanks[i]))
                m_pSettings[i].*pField = std::strcmp("true", pszValue) == 0;
        }
    }

    void ZDifficultySettingsXMLReader::startElement(const char* pszName, const char** ppszAttrs)
    {
        if (std::strcmp("DifficultySettings", pszName) == 0)
            return;

        static const struct
        {
            const char* pszTag;
            float SDifficultySettings::* pField;
        } floatFields[] = {
            {"StandDownTime", &SDifficultySettings::fstanddowntime},
            {"FollowTrailTime", &SDifficultySettings::ffollowtrailtime},
            {"HuntTargetTrackTime", &SDifficultySettings::fhunttargettracktime},
            {"SeeThroughDisguiseDistance", &SDifficultySettings::fseethroughdisguisedistance},
            {"SeeThroughDisguiseSpeed", &SDifficultySettings::fseethroughdisguisespeed},
            {"ForgetDisguiseSpeed", &SDifficultySettings::fforgetdisguisespeed},
            {"RunSuspiciousRange", &SDifficultySettings::frunsuspiciousrange},
            {"AccuracyModifier", &SDifficultySettings::faccuracymodifier},
            {"BurstLength", &SDifficultySettings::fburstlength},
            {"ROFMultiplier", &SDifficultySettings::frofmultiplier},
            {"AimSpeed", &SDifficultySettings::faimspeed},
            {"DrawSpeedMultiplier", &SDifficultySettings::fdrawspeedmultiplier},
            {"ShotHearingRange", &SDifficultySettings::fshothearingrange},
            {"ScreamHearingRange", &SDifficultySettings::fscreamhearingrange},
            {"CheckFootstepsBehindRange", &SDifficultySettings::fcheckfootstepsbehindrange},
            {"ActorRelaxedVisionRange", &SDifficultySettings::factorrelaxedvisionrange},
            {"ActorRelaxedFOV", &SDifficultySettings::factorrelaxedfov},
            {"ActorAlertVisionRange", &SDifficultySettings::factoralertvisionrange},
            {"ActorAlertFOV", &SDifficultySettings::factoralertfov},
            {"FallingDamageMultiplier", &SDifficultySettings::ffallingdamagemultiplier},
            {"UseCoverPercentage", &SDifficultySettings::fusecoverpercentage},
            {"BleedToDeathTime", &SDifficultySettings::fbleedtodeathtime},
            {"CivilianAttackHMPercentage", &SDifficultySettings::fciviliansattackhmpercentage},
            {"CivilianHideTime", &SDifficultySettings::fcivilianhidetime},
            {"LockPickTimeMultiplier", &SDifficultySettings::flockpicktimemultiplier},
            {"FriskIntrusionDecayTime", &SDifficultySettings::ffriskintrusiondecaytime},
            {"SmallWeaponVisibleMultiplierCivilian", &SDifficultySettings::fsmallweaponvisiblemultiplierciv},
            {"SmallWeaponVisibleMultiplierGuard", &SDifficultySettings::fsmallweaponvisiblemultipliergrd},
            {"MoneyMultiplier", &SDifficultySettings::fmoneymultiplier},
            {"MaxMoneyMultiplier", &SDifficultySettings::fmaxmoneymultiplier},
        };
        for (const auto& field : floatFields)
        {
            if (std::strcmp(field.pszTag, pszName) == 0)
            {
                ReadFloat(field.pField, ppszAttrs);
                return;
            }
        }

        static const struct
        {
            const char* pszTag;
            int SDifficultySettings::* pField;
        } intFields[] = {
            {"HitmanHitpoints", &SDifficultySettings::ihitmanhitpoints},
            {"GuardHitpoints", &SDifficultySettings::iguardhitpoints},
            {"CivilianHitpoints", &SDifficultySettings::icivilianhitpoints},
            {"TargetHitpoints", &SDifficultySettings::itargethitpoints},
        };
        for (const auto& field : intFields)
        {
            if (std::strcmp(field.pszTag, pszName) == 0)
            {
                ReadInt(field.pField, ppszAttrs);
                return;
            }
        }

        if (std::strcmp("AutoAim", pszName) == 0)
            ReadBool(&SDifficultySettings::bautoaim, ppszAttrs);
        else if (std::strcmp("HeadshotsAgainstHitman", pszName) == 0)
            ReadBool(&SDifficultySettings::bheadshotsagainsthitman, ppszAttrs);
    }
}
