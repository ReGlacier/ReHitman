#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZGameStats.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/GameBase/Boid/ZBoidSystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    namespace
    {
        int GetNextUTC4Char(const char*& pText)
        {
            const uint8_t first = static_cast<uint8_t>(*pText++);
            if (first < 0x80)
                return first;
            if ((first & 0xE0) == 0xC0)
                return ((first & 0x1F) << 6) | (*pText++ & 0x3F);
            if ((first & 0xF0) == 0xE0)
            {
                int result = (first & 0x0F) << 12;
                result |= (*pText++ & 0x3F) << 6;
                result |= (*pText++ & 0x3F);
                return result;
            }

            int result = (first & 0x07) << 18;
            result |= (*pText++ & 0x3F) << 12;
            result |= (*pText++ & 0x3F) << 6;
            result |= (*pText++ & 0x3F);
            return result;
        }
    }

    ZGameData::ZGameData()
        : m_pkBoidSystem(nullptr),
          m_ActorsPool(),
          m_pTrackLinkObjectList(nullptr),
          m_ItemsPool(),
          m_bDisableDust(false),
          m_pParticleTemplates(REFTAB::MakeReftab(16, 0)),
          m_pMenuElements(nullptr),
          m_apPlayerIndex{},
          m_pStats(nullptr),
          m_pSoundDef_OSD(nullptr),
          m_pSoundDef_Effects(nullptr),
          m_bGameJustLoaded(false)
    {
        m_pkBoidSystem = ZUniMemory::New<ZBoidSystem>(g_pSysInterface->m_pEngineData->m_pPathfinder4Data);
    }

    ZGameData::~ZGameData()
    {
        REFTAB::DeleteReftab(m_pParticleTemplates);
        m_pParticleTemplates = nullptr;
        ZUniMemory::Delete(m_pkBoidSystem);
        m_pkBoidSystem = nullptr;
        ZUniMemory::Delete(m_pStats);
        m_pStats = nullptr;
    }

    void ZGameData::LoadSave(ISerializerStream& stream, bool)
    {
        m_bGameJustLoaded = !stream.IsLoading();
    }

    void ZGameData::Init()
    {
        if (m_pMenuElements)
            m_pMenuElements->Init();
    }

    void ZGameData::Init2() {}
    void ZGameData::RemapRefs(uint32_t*, uint32_t) {}

    void ZGameData::OnLevelChangeBegin()
    {
        // PC 0x463430: menu definitions must exist before geometry ClassInit.
        if (m_pMenuElements)
            m_pMenuElements->ReadXML();
        SysInput::instance->ResetTables(true);
    }
    void ZGameData::OnLevelChangeLoadDone() const {}
    void ZGameData::OnLevelChangeFinish() const {}
    void ZGameData::PreFrameUpdate()
    {
        m_pkBoidSystem->FrameUpdate();
    }
    void ZGameData::PostFrameUpdate() {}
    void ZGameData::AddGeomToCheckPoint(ZGEOM*) {}
    void ZGameData::AddEventToCheckPoint(ZEventBase*) {}
    void ZGameData::AddItemOnGround(ZItem*) {}
    void ZGameData::RemoveItemOnGround(ZItem*) {}
    void ZGameData::CheckPointSave(ZCheckPointBuffer&) {}
    void ZGameData::CheckPointLoad(ZCheckPointBuffer&) {}
    bool ZGameData::IsFrontEnd() const
    {
        return true;
    }

    ZGameStats& ZGameData::GetStats()
    {
        if (!m_pStats)
            m_pStats = ZUniMemory::New<ZGameStats>();
        return *m_pStats;
    }

    void ZGameData::InitExcludedAnimNames(uint32_t*)
    {
        ZASSERT(false);
    }
    ZAnimExclude* ZGameData::GetAnimExclude()
    {
        return nullptr;
    }
    void ZGameData::InitWeaponHandles(uint32_t*)
    {
        ZASSERT(false);
    }
    uint32_t ZGameData::GetTotalWeaponPrimsCount() const
    {
        return 0;
    }
    uint32_t* ZGameData::GetTotalWeaponPrims() const
    {
        return nullptr;
    }
    uint32_t ZGameData::GetUsedWeaponPrimsCount() const
    {
        return 0;
    }
    uint32_t* ZGameData::GetUsedWeaponPrims() const
    {
        return nullptr;
    }
    uint32_t ZGameData::GetBigWeaponPrimsCount() const
    {
        return 0;
    }
    uint32_t* ZGameData::GetBigWeaponPrims() const
    {
        return nullptr;
    }
    void ZGameData::OnDecalRemoval(uint32_t) const {}
    void ZGameData::GetSuitcaseWeaponPrims(int&, uint32_t*) const
    {
        ZASSERT(false);
    }
    bool ZGameData::IsInCutsequence()
    {
        return false;
    }
    const char* ZGameData::LoadGameFailureScene()
    {
        return g_pEngineData->GetSceneName();
    }
    void ZGameData::AddIconToText(zstring&, const char*, bool) {}

    void ZGameData::InsertIconsInText(zstring& rOut, const char* pText, bool bAddColor)
    {
        rOut.clear();

        if (!pText)
            return;

        const char* pSegment = pText;
        const char* pCursor = pText;
        for (int iChar = GetNextUTC4Char(pCursor); iChar != 0; iChar = GetNextUTC4Char(pCursor))
        {
            if (iChar == '{')
            {
                const char* pEnd = pCursor;
                while (*pEnd != '\0' && *pEnd != '}')
                    ++pEnd;

                const zstring sIcon(pSegment + 1, static_cast<uint32_t>(pEnd - (pSegment + 1)));
                AddIconToText(rOut, sIcon.c_str(), bAddColor);

                if (*pEnd == '\0')
                    break;

                pSegment = pEnd + 1;
                pCursor = pSegment;
            }
            else
            {
                rOut.append(pSegment, static_cast<uint32_t>(pCursor - pSegment));
                pSegment = pCursor;
            }
        }
    }

    void ZGameData::SetPlayer(ZPlayer* pPlayer, int32_t lIndex)
    {
        ZASSERT(pPlayer && static_cast<uint32_t>(lIndex) < 4);
        if (!m_apPlayerIndex[lIndex])
            m_apPlayerIndex[lIndex] = pPlayer;

        // The audio DLL tracks the first player as its listener. PC 0x463450 calls
        // slot 0xB8/4 == ZSoundDllBase::SetPlayerListener (verified via the write
        // to ZDllSound::m_pPlayerListener at 0x5050 and the PS2 symbol build).
        if (lIndex == 0 && pPlayer != nullptr && g_pSysInterface->m_pSoundDll)
            g_pSysInterface->GetSoundDll()->SetPlayerListener(*pPlayer);
    }

    void ZGameData::SetAudioOSDInterface(ZSDOwner* pOwner)
    {
        m_pSoundDef_OSD = pOwner;
        if (pOwner)
            pOwner->SetEnsureOneChannel(true);
    }

    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(ZGameData*, g_pGameData, 0x0082083C, nullptr);
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(ZGameDataFactoryBase*, g_pGameDataFactory, 0x00820838, nullptr);
}
