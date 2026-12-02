#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3ActorMovesets.h>
#include <Glacier/PF4/ZInterface.h>
#include <BloodMoney/Game/ZWantedPoster.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZItemUpgradeSelector.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/GUI/XMLInterface/System/IOptionsInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <cstring>
#include <stdexcept>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/ZSysInterface.h>


namespace Hitman
{
    ZHM3GameData::ZHM3GameData()
        : m_Hitman3(nullptr)
        , m_rPlayer(0)
        , m_LevelControl(nullptr)
        , m_OSD(nullptr)
        , m_Gui(nullptr)
        , m_IngameMap(nullptr)
        , m_pClothTracker(nullptr)
        , m_Elevators(16, 0)
        , m_FriskGuards(16, 1)
        , m_ItemTemplates(16, 0)
        , m_WantedPosts(16, 0)
    {
        Glacier::g_pGameData = this;

        // PC 0x69EA30 creates ZHM3MenuElements immediately after publishing g_pGameData.
        m_pMenuElements = ZUniMemory::New<ZHM3MenuElements>();
        m_pDifficultySettings = ZUniMemory::New<ZDifficultySettings>();
        m_pMoneySystem = ZUniMemory::New<ZMoneySystem>();
        m_pWeaponUpgradeUtils = ZUniMemory::New<ZWeaponUpgradeUtils>();
        // PC 0x69ECCC constructs the controller before blood-trail ClassInit2 registration.
        m_pTrailControl = ZUniMemory::New<ZTrailControl>();
    }

    ZHM3GameData::~ZHM3GameData()
    {
        ZUniMemory::Delete(m_pDifficultySettings);
        m_pDifficultySettings = nullptr;
        ZUniMemory::Delete(m_pMoneySystem);
        m_pMoneySystem = nullptr;
        ZUniMemory::Delete(static_cast<ZHM3MenuElements*>(m_pMenuElements));
        m_pMenuElements = nullptr;
        ZUniMemory::Delete(m_pWeaponUpgradeUtils);
        m_pWeaponUpgradeUtils = nullptr;
        ZUniMemory::Delete(m_pTrailControl);
        m_pTrailControl = nullptr;
        // PC 0x69E7A0 frees the packed weapon-prim tables (InitWeaponHandles).
        if (m_pTotalWeaponPrims)
        {
            ZUniMemory::Free(m_pTotalWeaponPrims);
            m_pTotalWeaponPrims = nullptr;
        }
        if (m_pUsedWeaponPrims)
        {
            ZUniMemory::Free(m_pUsedWeaponPrims);
            m_pUsedWeaponPrims = nullptr;
        }
        if (m_pBigWeaponPrims)
        {
            ZUniMemory::Free(m_pBigWeaponPrims);
            m_pBigWeaponPrims = nullptr;
        }
    }

    void ZHM3GameData::Init()
    {
        Glacier::ZGameData::Init();
        m_pActorMoveSets = ZUniMemory::New<ZHM3ActorMovesets>();

        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        int bodyBagRef = 0;
        engine->GetSceneCom()->GetVal("BodyBag", &bodyBagRef);
        m_pBodyBagGroup = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(bodyBagRef));
        m_iPFBodyBagBoxTypeId = engine->m_pPathfinder4Data
            ? engine->m_pPathfinder4Data->GetMetaId() : -1;

        ZHM3Actor::StaticReset();
        ZHM3Actor::ResolveStaticResourceRefs();

        bool loadFailed = false;
        engine->GetGlobalCom()->GetVal("bLoadGameFailed", &loadFailed);
        m_bLoadError = loadFailed;
        engine->GetGlobalCom()->SetVal("bLoadGameFailed", false, Glacier::CCOM_TYPE_BOOL);
        m_bLoadErrorM00 = false;
        m_bForceBriefingM00 = false;
    }

    void ZHM3GameData::OnLevelChangeBegin()
    {
        Glacier::ZGameData::OnLevelChangeBegin();
        if (m_pDifficultySettings)
            m_pDifficultySettings->LoadDifficultySettings();
        if (m_pMoneySystem)
            m_pMoneySystem->LoadSettings();
    }

    void ZHM3GameData::PreFrameUpdate()
    {
        Glacier::ZGameData::PreFrameUpdate();
        m_BriefingControl.Update();
    }

    void ZHM3GameData::GiveDefaultWeapons()
    {
        auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        const bool hideout = Glacier::striwcmp(Glacier::g_pSysInterface->m_pEngineData->GetSceneName(), "*Hideout*") == 0;
        const int level = linking.GetCurrentLevelNum();
        if (level == 12 && !hideout)
            return;

        const int defaultTypes[] = {38, 266, 300, 51, 54, 8, 9};
        const int defaultCount = level == 0 && !hideout ? 3 : 7;
        sSuitcaseItem available;
        for (int i = 0; i < defaultCount; ++i)
        {
            if (linking.GetAvailableItem(defaultTypes[i], available) >= 0)
                linking.PutItemInSuitcase(static_cast<EHM3ItemType>(defaultTypes[i]));
        }

        const int optionalTypes[] = {265, 267, 174};
        const uint64_t optionalMasks[] = {1, 32, 1160};
        for (int i = 0; i < 3; ++i)
        {
            if (linking.GetAvailableItem(optionalTypes[i], available) >= 0
                && (available.m_lUpgradeMask & optionalMasks[i]) != 0)
                linking.PutItemInSuitcase(static_cast<EHM3ItemType>(optionalTypes[i]));
        }

        char* buildTag = nullptr;
        Glacier::ZSysInterface::GetOption("BuildTag", &buildTag);
        if (buildTag && _stricmp(buildTag, "Demo") == 0 && level == 0)
        {
            // PC assumes that the demo profile contains this item; it does not
            // replace a failed lookup with a synthesized equipment record.
            linking.GetAvailableItem(266, available);
            available.m_lUpgradeMask |= 2;
            available.m_lUpgradesAvailable |= 2;
            linking.AddAvailableItem(available, true);
        }
        else if (level == -1)
        {
            return;
        }

        const EHM3ItemType customTypes[] = {EHM3ItemType::eHM3CustomHardballer,
            EHM3ItemType::eHM3CustomSniper, EHM3ItemType::eHM3CustomSMG,
            EHM3ItemType::eHM3CustomMG, EHM3ItemType::eHM3CustomSG};
        const unsigned int statOffsets[] = {0xFC, 0xF8, 0x108, 0x104, 0x104};
        auto& difficulty = linking.m_sProfile.m_aDifficulties[linking.m_sProfile.m_iDifficulty];
        auto* stats = reinterpret_cast<uint8_t*>(&difficulty.m_aLevelStats[level]);
        sSuitcaseItem selected{};
        // The native stack record previously held optional rule 265's mask 1.
        // Failed suitcase lookups retain that mask, then the last successful one.
        selected.m_lUpgradeMask = 1;
        for (int i = 0; i < 5; ++i)
        {
            linking.GetSuitcaseItem(customTypes[i], selected);
            const uint32_t customized = (selected.m_lUpgradeMask & 0x600u) != 0;
            std::memcpy(stats + statOffsets[i], &customized, sizeof(customized));
        }
    }

    void ZHM3GameData::GetAllPrims(Glacier::ZGROUP* group, int& count, uint32_t* hashes) const
    {
        for (auto* base = group->BaseGeom(); base; group->RecurGetNext(&base))
        {
            if (!base->Prim())
                continue;
            ZASSERT(count < 128);
            const auto totalName = base->CalcTotalName(true);
            Glacier::zstring normalized(totalName.String);
            for (uint32_t i = 0; i < normalized.length(); ++i)
            {
                if (normalized.m_pData[i] == '/')
                    normalized.m_pData[i] = '\\';
            }
            const char* resourceName = Glacier::cstrcmp(normalized.c_str(), "weapons.zip");
            // PC 0x5A4B10 -> 0x403730 rejects the out-of-range substring
            // produced when the archive marker is absent. zstring's own
            // substring constructor clamps instead, so retain the native throw.
            if (!resourceName)
                throw std::out_of_range("basic_string");
            uint32_t hash8 = 0;
            uint32_t hash9 = 0;
            for (const char* c = resourceName; *c; ++c)
            {
                const auto value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(*c)));
                hash8 ^= value;
                hash9 ^= value;
                hash8 = (hash8 << 8) | (hash8 >> 24);
                hash9 = (hash9 << 9) | (hash9 >> 23);
            }
            hashes[count++] = hash8;
            hashes[count++] = hash9;
        }
    }

    void ZHM3GameData::GetSuitcaseWeaponPrims(int& count, uint32_t* hashes) const
    {
        count = 0;
        int weaponsRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("WeaponsGroup", &weaponsRef);
        auto* weapons = Glacier::ZGEOM::RefToPtr(weaponsRef);
        m_LevelLinking.m_iSuitcaseIterator = 0;
        sSuitcaseItem selected;
        while (m_LevelLinking.GetNextSuitcaseItem(selected))
        {
            if (!weapons)
                continue;
            for (auto* base = weapons->BaseGeom(); base; weapons->RecurGetNext(&base))
            {
                auto* geom = base->GetGeom();
                const bool weaponTemplate = geom
                    ? (geom->GetObjectId() & Glacier::ZItemTemplateWeapon::m_Mask) == Glacier::ZItemTemplateWeapon::m_Id
                    : base->IsDerivedFromStdObj(Glacier::ZItemTemplateWeapon::m_Id);
                if (weaponTemplate && selected.m_eItemType == static_cast<int>(ZHM3ItemTool::GetHM3Type(base->Name())))
                {
                    auto* weapon = static_cast<Glacier::ZItemTemplateWeapon*>(base->GetGeom());
                    GetAllPrims(weapon, count, hashes);
                    if (auto* ammo = weapon->GetAmmoTemplate(0))
                        GetAllPrims(ammo, count, hashes);
                }
            }
        }
    }

    void ZHM3GameData::InitExcludedAnimNames(uint32_t* pHandles)
    {
        // PC 0x43B610 (via the 0x69DFD0 vtable thunk, which targets
        // m_aExcluded[2]): [count][len-byte + chars]... packed names.
        const uint32_t lCount = *pHandles;
        const char* pCursor = reinterpret_cast<const char*>(pHandles) + 4;

        char szName[0x400];
        for (uint32_t i = 0; i < lCount; ++i)
        {
            const uint32_t lLen = static_cast<uint8_t>(*pCursor++);
            ZASSERT(lLen < sizeof(szName));
            if (lLen >= sizeof(szName))
                return;

            std::memcpy(szName, pCursor, lLen);
            szName[lLen] = '\0';
            pCursor += lLen;

            m_aExcluded[2].insert(Glacier::zstring(szName));
        }
    }

    Glacier::ZAnimExclude* ZHM3GameData::GetAnimExclude()
    {
        // PC 0x69E8E0: the m_aExcluded block doubles as the ZAnimExclude object.
        return reinterpret_cast<Glacier::ZAnimExclude*>(m_aExcluded);
    }

    void ZHM3GameData::InitWeaponHandles(uint32_t* pHandles)
    {
        // PC 0x69DBC0: three packed tables (total / used / big weapon prims),
        // each [count][count * 12 bytes] (SWeaponPrimEntry records).
        const uint32_t* pCursor = pHandles;

        const uint32_t lTotalCount = *pCursor++;
        m_lTotalWeaponPrimsCount = static_cast<int>(lTotalCount);
        m_pTotalWeaponPrims = lTotalCount
            ? static_cast<uint32_t*>(ZUniMemory::Allocate(12 * lTotalCount))
            : nullptr;
        if (lTotalCount)
            std::memcpy(m_pTotalWeaponPrims, pCursor, 12 * lTotalCount);
        pCursor += 3 * lTotalCount;

        const uint32_t lUsedCount = *pCursor++;
        m_lUsedWeaponPrimsCount = static_cast<int>(lUsedCount);
        m_pUsedWeaponPrims = lUsedCount
            ? static_cast<uint32_t*>(ZUniMemory::Allocate(12 * lUsedCount))
            : nullptr;
        if (lUsedCount)
            std::memcpy(m_pUsedWeaponPrims, pCursor, 12 * lUsedCount);
        pCursor += 3 * lUsedCount;

        const uint32_t lBigCount = *pCursor++;
        m_lBigWeaponPrimsCount = static_cast<int>(lBigCount);
        m_pBigWeaponPrims = lBigCount
            ? static_cast<uint32_t*>(ZUniMemory::Allocate(12 * lBigCount))
            : nullptr;
        if (lBigCount)
            std::memcpy(m_pBigWeaponPrims, pCursor, 12 * lBigCount);
    }

    Glacier::TEnumID ZHM3GameData::GetAmmoEnumId(const char* psName)
    {
        return Glacier::BS_Runtime::ZMaterialDescriptionDB::Instance().GetEnumId(
            "scene:AllLevels/Weapons#/Engine/Objects/Weapons/Ammo",
            psName);
    }

    ZHM3LevelControl* ZHM3GameData::GetLevelControl() const
    {
        return m_LevelControl;
    }

    const SFriskGuard* ZHM3GameData::FindFriskGuard(Glacier::ZREF actor) const
    {
        if (!m_FriskGuards.Exists(actor))
            return nullptr;
        auto* entry = reinterpret_cast<const SFriskGuard*>(m_FriskGuards.Find(actor));
        ZASSERT(entry);
        return entry;
    }

    Glacier::ZREF ZHM3GameData::GetGuardsFriskBox(Glacier::ZREF actor) const
    {
        const auto* entry = FindFriskGuard(actor);
        return entry ? entry->m_rFriskBox : 0;
    }

    void ZHM3GameData::GetClosestPoster(Glacier::ZREF reference, Glacier::ZREF& poster,
        Glacier::ZVector3& position)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(reference);
        poster = 0;
        if (!geom)
            return;
        Glacier::ZVector3 referencePosition;
        geom->GetWorldPosition(referencePosition);
        float closestDistance = 9.9999997e37f;
        Glacier::RefRun run;
        m_WantedPosts.RunInitNxtRef(&run);
        for (auto ref = m_WantedPosts.RunNxtRef(&run); run; ref = m_WantedPosts.RunNxtRef(&run))
        {
            auto* candidate = static_cast<ZWantedPoster*>(Glacier::ZGEOM::RefToPtr(ref));
            const auto candidatePosition = candidate->m_Location.m_vPos;
            const double distance = Glacier::vdist(candidatePosition.Get(), referencePosition.Get());
            if (distance < closestDistance)
            {
                closestDistance = static_cast<float>(distance);
                poster = ref;
                position = candidatePosition;
            }
        }
    }

    // PC 0x69D880
    EDifficulty ZHM3GameData::GetDifficulty()
    {
        EDifficulty eDifficulty;
        std::memcpy(&eDifficulty, m_LevelLinking.m_Profile + 0x5C04, sizeof(eDifficulty));
        return eDifficulty;
    }

    SDifficultySettings ZHM3GameData::GetDifficultySettings()
    {
        return m_pDifficultySettings->GetDifficultySettings(GetDifficulty());
    }

    // PC 0x69E1A0.
    Glacier::ZREF ZHM3GameData::IsItemInElevator(Glacier::ZItem* item)
    {
        if (!item)
            return 0;

        ZASSERT(item->IsDerivedFrom<Glacier::ZItem>());
        auto* parent = item->BaseGeom()->ParentGroup();
        if (!parent || !parent->IsDerivedFrom<Glacier::ZGROUP>()
            || (parent->BaseGeom()->Control() & Glacier::ZCDYNAMIC) == 0)
            return 0;

        const auto parentRef = parent->GetRef();
        Glacier::RefRun run;
        m_Elevators.RunInitNxtRef(&run);
        for (auto ref = m_Elevators.RunNxtRef(&run); run; ref = m_Elevators.RunNxtRef(&run))
        {
            if (ref == parentRef)
                return ref;
        }
        return 0;
    }

    // PC 0x69D9E0. Walks m_Elevators and returns the one closest (in the XZ plane) to rID.
    Glacier::ZREF ZHM3GameData::FindClosestElevator(Glacier::ZREF rID, float fMaxDist)
    {
        if (fMaxDist < 1000.0f)
            fMaxDist = 1000.0f;

        if (!m_Elevators.Count())
            return 0;

        Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(rID);
        if (!pGeom)
            return 0;

        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        pGeom->GetRootTM(mat, pos);

        float fBestDistSq = fMaxDist * fMaxDist;
        Glacier::ZREF rResult = 0;

        for (auto rElevator : m_Elevators.As<Glacier::ZREF>())
        {
            Glacier::ZGEOM* pElevator = Glacier::ZGEOM::RefToPtr(rElevator);
            if (!pElevator)
                continue;

            Glacier::ZMat3x3 matE;
            Glacier::ZVector3 posE;
            pElevator->GetRootTM(matE, posE);

            // The Y axis is ignored so a body matches the elevator directly below/above it.
            posE.y = pos.y;

            const Glacier::ZVector3 diff = pos - posE;
            const float fDistSq = Glacier::vdot(diff.Get(), diff.Get());
            if (fDistSq < fBestDistSq)
            {
                fBestDistSq = fDistSq;
                rResult = rElevator;
            }
        }

        return rResult;
    }


    // PC profile offsets are relative to m_Profile (ZLevelLinking + 8).
    namespace
    {
        constexpr int kProfileStride = 0x16F0;
        constexpr int kDifficultyOffset = 0x5C04;

        int ProfileDifficulty(const ZLevelLinking& linking)
        {
            int difficulty;
            std::memcpy(&difficulty, linking.m_Profile + kDifficultyOffset, sizeof(difficulty));
            return difficulty;
        }

        int ProfileInt(const ZLevelLinking& linking, int offset)
        {
            int value;
            std::memcpy(&value, linking.m_Profile + offset + kProfileStride * ProfileDifficulty(linking), sizeof(value));
            return value;
        }

        void SetProfileInt(ZLevelLinking& linking, int offset, int value)
        {
            std::memcpy(linking.m_Profile + offset + kProfileStride * ProfileDifficulty(linking), &value, sizeof(value));
        }
    }

    // PC .data 0x8183FC starts at 1; 0x6B1B95/0x6B1BA2 read/clear it.
    bool g_bAddDefaultWeapons = true;

    // PC 0x6B1C60 / 0x6B1AC0: scene changes recreate game data, not global COM.
    ZLevelLinking::ZLevelLinking()
        : m_eBriefingDetailType(eBriefingTypeNoType), m_pCom(nullptr)
    {
        Initialize();
    }

    void ZLevelLinking::Initialize()
    {
        std::memset(m_Profile, 0, sizeof(m_Profile));

        for (auto& difficulty : m_sProfile.m_aDifficulties)
        {
            difficulty.m_iCurrentLevel = -1;
            difficulty.m_lSceneType = 9;
            difficulty.m_iMoney = 75000;
        }

        for (auto& binding : m_sProfile.m_aBindings)
        {
            binding.iDevice = -1;
            binding.iControl = -1;
        }
        ReadGlobals();
        ApplyControlBindings();
        m_eBriefingDetailType = eBriefingTypeNoType;
        if (g_bAddDefaultWeapons)
        {
            g_bAddDefaultWeapons = false;
            AddDefaultAvailableWeapons();
        }
    }

    // PC 0x6B15A0: seed availability, not runtime items or suitcase selection.
    void ZLevelLinking::AddDefaultAvailableWeapons()
    {
        static const int types[] = {2, 7, 5, 6, 4, 265, 266, 1, 174, 9, 267, 8, 38, 61, 51, 54, 300};
        static const int ammo[] = {36, 10, 10, 10, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10};
        const int previousDifficulty = m_sProfile.m_iDifficulty;
        for (int difficulty = 0; difficulty < 4; ++difficulty)
        {
            SetDifficulty(difficulty);
            for (int i = 0; i < 17; ++i)
            {
                sSuitcaseItem item{};
                item.m_eItemType = types[i];
                item.m_lNumAmmo = ammo[i];
                AddAvailableItem(item, true);
            }
        }
        SetDifficulty(previousDifficulty);
    }

    // PC 0x6B1980: each cleared difficulty is published and reseeded in order.
    void ZLevelLinking::ResetProfile()
    {
        m_sProfile.m_szName[0] = '\0';
        m_sProfile.m_bProfileFlag5C08 = false;
        m_sProfile.m_bNextSceneHideout = false;
        for (int i = 0; i < 4; ++i)
        {
            auto& difficulty = m_sProfile.m_aDifficulties[i];
            difficulty = {};
            difficulty.m_lUnlockedLevels = 2;
            difficulty.m_lSceneType = 9;
            difficulty.m_iMoney = 75000;
            SetDifficulty(i);
            AddDefaultAvailableWeapons();
        }
        for (auto& binding : m_sProfile.m_aBindings)
        {
            binding.iDevice = -1;
            binding.iControl = -1;
            Glacier::Action::instance->RevertToDefault();
        }
        SetDifficulty(1);
    }

    void ZLevelLinking::Init(int iDifficulty, const char* pszProfileName, bool bResetProfile)
    {
        if (bResetProfile)
            ResetProfile();

        std::memcpy(m_Profile + kDifficultyOffset, &iDifficulty, sizeof(iDifficulty));
        std::strncpy(reinterpret_cast<char*>(m_Profile), pszProfileName ? pszProfileName : "", 63);
        m_Profile[63] = '\0';

        Glacier::IOptionsInterface* pOptions = Glacier::g_pGameData->m_pMenuElements->GetOptionsInterface();
        if (pOptions)
        {
            ZASSERT(pOptions->GetSize() < 64);
            pOptions->SaveOptions(reinterpret_cast<int32_t*>(m_Profile + 0x5D8C), 64, 0);
        }

        WriteGlobals();
    }

    void ZLevelLinking::SetDifficulty(int iDifficulty)
    {
        std::memcpy(m_Profile + kDifficultyOffset, &iDifficulty, sizeof(iDifficulty));
        WriteGlobals();
    }

    // PC 0x6B03F0. Read raw bytes so the profile is not subject to COM type conversion.
    void ZLevelLinking::ReadGlobals()
    {
        auto* pGlobalCom = Glacier::ZEngineDataBase::GetGlobalCom();
        m_pCom = pGlobalCom;
        const int size = pGlobalCom->GetDataLen("dataProfile");
        if (!size)
            return;
        ZASSERT(size == 24208);
        if (size == 24208)
            pGlobalCom->GetVal(reinterpret_cast<char*>(m_Profile), "dataProfile", 0);
    }

    void ZLevelLinking::WriteGlobals()
    {
        auto* pGlobalCom = Glacier::ZEngineDataBase::GetGlobalCom();
        m_pCom = pGlobalCom;
        pGlobalCom->SetVal("dataProfile", reinterpret_cast<const char*>(m_Profile), 24208, Glacier::CCOM_TYPE_CHAR);
    }

    uint32_t ZLevelLinking::GetHitmanMoney() const
    {
        return static_cast<uint32_t>(ProfileInt(*this, 0x74));
    }

    uint32_t ZLevelLinking::GetHitmanTotalMoney() const
    {
        uint32_t total = 0;
        for (int offset = 0; offset < 0xD9C; offset += 0x10C)
            total += static_cast<uint32_t>(ProfileInt(*this, 0x120 + offset));
        return total;
    }

    // PC 0x6B01B0: the first matching available item must actually be in the suitcase.
    bool ZLevelLinking::GetSuitcaseItem(EHM3ItemType type, sSuitcaseItem& item) const
    {
        const auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        for (int i = 0; i < difficulty.m_iNumAvailableItems; ++i)
        {
            const auto& candidate = difficulty.m_aAvailableItems[i];
            if (candidate.m_eItemType == static_cast<int>(type))
            {
                if (!candidate.m_bInSuitcase)
                    return false;
                item = candidate;
                return true;
            }
        }
        return false;
    }

    bool ZLevelLinking::PutItemInSuitcase(EHM3ItemType type)
    {
        sSuitcaseItem item;
        const int index = GetAvailableItem(static_cast<int>(type), item);
        if (index < 0)
            return false;
        if (!item.m_bInSuitcase)
            SetProfileInt(*this, 0x6C, ProfileInt(*this, 0x6C) + 1);
        m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_aAvailableItems[index].m_bInSuitcase = true;
        WriteGlobals();
        return true;
    }

    bool ZLevelLinking::RemoveItemFromSuitcase(EHM3ItemType type)
    {
        sSuitcaseItem item;
        const int index = GetAvailableItem(static_cast<int>(type), item);
        if (index < 0)
            return false;
        if (item.m_bInSuitcase)
            SetProfileInt(*this, 0x6C, ProfileInt(*this, 0x6C) - 1);
        m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_aAvailableItems[index].m_bInSuitcase = false;
        WriteGlobals();
        return true;
    }

    bool ZLevelLinking::GetFirstSuitcaseItem(sSuitcaseItem& item, bool reset, bool includeAvailable) const
    {
        if (reset)
            m_iSuitcaseIterator = 0;
        const auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        int index = m_iSuitcaseIterator;
        if (index >= difficulty.m_iNumAvailableItems)
            return false;
        while (!difficulty.m_aAvailableItems[index].m_bInSuitcase && !includeAvailable)
        {
            if (++index >= difficulty.m_iNumAvailableItems)
                return false;
        }
        item = difficulty.m_aAvailableItems[index];
        m_iSuitcaseIterator = index + 1;
        return true;
    }

    bool ZLevelLinking::GetNextSuitcaseItem(sSuitcaseItem& item, bool includeAvailable) const
    {
        return GetFirstSuitcaseItem(item, false, includeAvailable);
    }

    int ZLevelLinking::GetAvailableItem(int itemType, sSuitcaseItem& item) const
    {
        const int count = ProfileInt(*this, 0x70);
        const auto* entries = m_Profile + kProfileStride * ProfileDifficulty(*this) + 0xE20;
        for (int i = 0; i < count; ++i)
        {
            sSuitcaseItem candidate;
            std::memcpy(&candidate, entries + i * 0x20, sizeof(candidate));
            if (candidate.m_eItemType == itemType)
            {
                item = candidate;
                return i;
            }
        }
        return -1;
    }

    bool ZLevelLinking::AddAvailableItem(sSuitcaseItem item, bool updateAvailable)
    {
        const int count = ProfileInt(*this, 0x70);
        if (count == 64)
            return false;
        auto* entries = m_Profile + kProfileStride * ProfileDifficulty(*this) + 0xE20;
        sSuitcaseItem previous;
        const int index = GetAvailableItem(item.m_eItemType, previous);
        if (index == -1)
        {
            std::memcpy(entries + count * 0x20, &item, sizeof(item));
            SetProfileInt(*this, 0x70, count + 1);
            if (item.m_bInSuitcase)
                SetProfileInt(*this, 0x6C, ProfileInt(*this, 0x6C) + 1);
        }
        else
        {
            previous.m_lNumAmmo = item.m_lNumAmmo;
            if (item.m_lUpgradeMask != 0xFFFFFFFFULL)
                previous.m_lUpgradeMask = item.m_lUpgradeMask;
            if (updateAvailable)
                previous.m_lUpgradesAvailable = item.m_lUpgradesAvailable;
            if (previous.m_bInSuitcase && !item.m_bInSuitcase)
                SetProfileInt(*this, 0x6C, ProfileInt(*this, 0x6C) - 1);
            else if (!previous.m_bInSuitcase && item.m_bInSuitcase)
                SetProfileInt(*this, 0x6C, ProfileInt(*this, 0x6C) + 1);
            // PC preserves the old in-suitcase byte when replacing an entry.
            std::memcpy(entries + index * 0x20, &previous, sizeof(previous));
        }
        WriteGlobals();
        return true;
    }

    void ZLevelLinking::IncMoney(int amount)
    {
        const int money = ProfileInt(*this, 0x74) + amount;
        SetProfileInt(*this, 0x74, money < 0 ? 0 : money);
    }

    bool ZLevelLinking::IsProfileValid() const
    {
        return m_Profile[0] != 0;
    }

    bool ZLevelLinking::IsCompleted(int levelIndex) const
    {
        ZASSERT(static_cast<uint32_t>(levelIndex) <= 12);
        if (levelIndex == 0)
            return m_Profile[0x5C08] != 0;
        return (ProfileInt(*this, 0x40) & (1 << levelIndex)) != 0;
    }

    namespace
    {
        constexpr const char* s_asLevelName[]{
            "M00", "M01", "M03", "M04", "M05", "M06", "M02",
            "M08", "M09", "M10", "M11", "M12", "M13"};
    }

    int ZLevelLinking::LevelNameToNum(const char* pszLevelName) const
    {
        for (int i = 0; i < 13; ++i)
        {
            if (_stricmp(pszLevelName, s_asLevelName[i]) == 0)
                return i;
        }
        return -1;
    }

    const char* ZLevelLinking::LevelNumToName(int levelIndex)
    {
        return static_cast<uint32_t>(levelIndex) < 13 ? s_asLevelName[levelIndex] : nullptr;
    }

    int ZLevelLinking::GetCurrentLevelNum() const
    {
        return ProfileInt(*this, 0x64);
    }

    const char* ZLevelLinking::GetCurrentLevelName() const
    {
        return LevelNumToName(GetCurrentLevelNum());
    }

    int ZLevelLinking::SetCurrentLevel(const char* pszLevelName)
    {
        const int level = LevelNameToNum(pszLevelName);
        if (level < 0)
            return -1;

        SetProfileInt(*this, 0x64, level);
        SetProfileInt(*this, 0x7C, 9);
        SetProfileInt(*this, 0x60, -1);
        WriteGlobals();
        return 0;
    }

    const char* ZLevelLinking::PreparePreviousScene()
    {
        const int previousLevel = ProfileInt(*this, 0x60);
        SetProfileInt(*this, 0x64, previousLevel);
        SetProfileInt(*this, 0x7C, 0);
        WriteGlobals();
        return LevelNumToName(previousLevel);
    }

    Glacier::zstring ZLevelLinking::GetNextSceneName()
    {
        int state = ProfileInt(*this, 0x7C);
        const int currentLevel = ProfileInt(*this, 0x64);
        const int previousLevel = ProfileInt(*this, 0x60);
        const bool noBriefing = Glacier::ZSysInterface::GetOption("NoBriefing", nullptr);

        if (state == 9)
            state = noBriefing ? 0 : 2;
        else if (state == 2)
            state = noBriefing ? 0 : 3;
        else if (state == 3 || state == 5)
            state = 0;
        else if (state == 0)
            state = previousLevel == 12 ? 2 : 7;
        else if (state == 7)
            state = previousLevel == 12 ? 2 : 6;
        else if (state == 6)
            state = 2;
        else if (state == 8 && noBriefing)
            state = 0;

        SetProfileInt(*this, 0x7C, state);

        Glacier::zstring scene;
        const char* pCurrentName = LevelNumToName(currentLevel);
        const char* pPreviousName = LevelNumToName(previousLevel);
        switch (state)
        {
        case 0:
            scene.format("%s/%s_MAIN", pCurrentName, pCurrentName);
            break;
        case 2:
            if (previousLevel == 12)
            {
                SetProfileInt(*this, 0x60, 1);
                scene = "HitmanBloodmoney";
            }
            else
            {
                scene.format("%s/%s_%s", pCurrentName, pCurrentName, currentLevel == 0 || currentLevel == 12 ? "Intro" : "premission");
                SetProfileInt(*this, 0x7C, 3);
            }
            break;
        case 3:
            scene.format("%s/%s_briefing", pCurrentName, pCurrentName);
            break;
        case 4:
            scene = "premission";
            break;
        case 6:
            scene.format("%s/%s_News", pPreviousName, pPreviousName);
            break;
        case 7:
            scene.format("%s/%s_postmission", pPreviousName, pPreviousName);
            break;
        case 8:
            scene = "Mission_debriefing";
            SetProfileInt(*this, 0x7C, 9);
            break;
        case 10:
            scene = "saveandcontinue";
            SetProfileInt(*this, 0x7C, 8);
            break;
        default:
            break;
        }

        WriteGlobals();
        return scene;
    }

    void ZLevelLinking::ClearSuitcase()
    {
        const int count = ProfileInt(*this, 0x70);
        auto* entries = m_Profile + kProfileStride * ProfileDifficulty(*this) + 0xE20;
        bool changed = false;
        for (int i = 0; i < count; ++i)
        {
            auto* pInSuitcase = entries + i * sizeof(sSuitcaseItem) + 0x18;
            if (*pInSuitcase)
            {
                *pInSuitcase = 0;
                changed = true;
            }
        }

        if (changed)
        {
            SetProfileInt(*this, 0x6C, 0);
            WriteGlobals();
        }
    }

    bool ZLevelLinking::GetNextSceneHideout(bool bResetProfileState)
    {
        constexpr int kNextSceneHideoutOffset = 23561;
        const bool result = m_Profile[kNextSceneHideoutOffset] != 0;
        if (bResetProfileState)
            m_Profile[kNextSceneHideoutOffset] = 0;

        WriteGlobals();
        return result;
    }

    // PC 0x6B0260 (index overload); kept separate from the existing type lookup.
    bool ZLevelLinking::GetAvailableItemByIndex(int index, sSuitcaseItem& item) const
    {
        const auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        if (index < 0 || index >= difficulty.m_iNumAvailableItems)
            return false;
        std::memcpy(&item, &difficulty.m_aAvailableItems[index], sizeof(item));
        return true;
    }

    int ZLevelLinking::GetNumAvailableItems() const
    {
        return m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_iNumAvailableItems;
    }

    // PC 0x6B0520.
    bool ZLevelLinking::IsGameInProgress() const
    {
        return _stricmp(m_sProfile.m_szName, "SingleSceneRun") != 0
            && m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_iCurrentLevel != -1;
    }

    // PC 0x6B0890. Exhaustion does not update or persist the current level.
    const char* ZLevelLinking::GetNextLevelName(bool setCurrentLevel)
    {
        auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        if (difficulty.m_iLastCompletedLevel < 0)
        {
            if (setCurrentLevel)
                difficulty.m_iCurrentLevel = 1;
            return LevelNumToName(1);
        }
        if (difficulty.m_iLastCompletedLevel + 1 >= 13)
            return nullptr;
        if (setCurrentLevel)
            difficulty.m_iCurrentLevel = difficulty.m_iLastCompletedLevel + 1;
        WriteGlobals();
        return LevelNumToName(m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_iLastCompletedLevel + 1);
    }

    // PC 0x6B1F90 / shared destructor 0x6B2000.
    ZWeaponUpgradeUtils::ZWeaponUpgradeUtils()
        : m_pUpgradeList(ZUniMemory::New<Glacier::REFTAB>(32, 0))
        , m_lAvailableUpgradesMask(0)
        , m_eCurrentSelectedItem(EHM3ItemType::eHM3NoType)
    {
    }

    ZWeaponUpgradeUtils::~ZWeaponUpgradeUtils()
    {
        if (m_pUpgradeList)
            ZUniMemory::Delete(m_pUpgradeList);
    }

    const char* ZWeaponUpgradeUtils::UpgradeTypeToName(EUpgradeType upgrade)
    {
        // PC 0x818400: spelling/case is also used for localization resource keys.
        static const char* const names[] = {
            "Dummy", "AmmoACP", "AmmoArmorPiercing", "Ammo127mm", "AmmoMagnum",
            "AmmoFlechetteSlugs", "AmmoGaugesSlugs", "AmmoLowVelocity", "Magazine",
            "Silencer1", "Silencer2", "LaserSight", "DualAction", "DualActionAuto",
            "DoubleCapMag", "FullAuto", "ReloadBoost", "BeltFeeding", "BiPod",
            "ScopeType1", "ScopeType2", "ScopeType3", "NightVision", "Lightweight",
            "DefaultAmmo", "DefaultNoScope", "DefaultBarrel", "DefaultMagazine",
            "RailMount", "CarbonBarrel", "Buttstock", "Suitcase", "DefaultButtStock",
            "DefaultGrip", "DefaultHandguard", "DefaultHandle", "DefaultSight",
            "BoltAction", "RedDotSight", "ShortBarrel", "PistolGrip", "HandGuard",
            "RapidFire", "LongSlide", "ClipX2", "ClipX3", "ClipX4"
        };
        static_assert(sizeof(names) / sizeof(names[0]) == UT_NumUpgradeTypes);
        ZASSERT(static_cast<uint32_t>(upgrade) < UT_NumUpgradeTypes);
        return names[upgrade];
    }

    // PC 0x6B2120: bit zero is not an upgrade; refetch the saved mask on each call.
    bool ZWeaponUpgradeUtils::GetNextEnabledUpgrade(EHM3ItemType itemType, EUpgradeType& upgrade, bool first)
    {
        if (first)
            m_lLastUpgrade = 0;
        sSuitcaseItem item;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetAvailableItem(
            static_cast<int>(itemType), item);
        m_lCurrentUpgrade = m_lLastUpgrade + 1;
        while (static_cast<uint32_t>(m_lCurrentUpgrade) < UT_NumUpgradeTypes)
        {
            if ((item.m_lUpgradeMask & (uint64_t{1} << m_lCurrentUpgrade)) != 0)
            {
                m_lLastUpgrade = m_lCurrentUpgrade;
                upgrade = static_cast<EUpgradeType>(m_lCurrentUpgrade);
                return true;
            }
            ++m_lCurrentUpgrade;
        }
        return false;
    }

    ZMoneySystem::ZMoneySystem() : m_sPrices{}
    {
        // VERIFIED WITH PC AT 0x6CF9A0
    }

    uint32_t ZMoneySystem::UpgradePrice(int tier) const
    {
        ZASSERT(static_cast<uint32_t>(tier) <= 4);
        return static_cast<uint32_t>(m_sPrices.iTierUpgradePrice[tier]);
    }

    int ZMoneySystem::GetCurrentTier() const
    {
        const auto* gameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
        const uint32_t total = gameData->m_LevelLinking.GetHitmanTotalMoney();
        int tier = 0;
        while (tier < 4 && total >= static_cast<uint32_t>(m_sPrices.iTierPrices[tier + 1]))
            ++tier;
        return tier;
    }

    class ZGameDataFactory final : public Glacier::ZGameDataFactoryBase
    {
    public:
        void CreateGameData() override
        {
            ZASSERT(!Glacier::g_pGameData);
            Glacier::g_pGameData = ZUniMemory::New<ZHM3GameData>();
        }

        void DestroyGameData() override
        {
            ZUniMemory::Delete(Glacier::g_pGameData);
            Glacier::g_pGameData = nullptr;
        }
    };

    static ZGameDataFactory g_GameDataFactory;

    struct ZGameDataFactoryRegistration
    {
        ZGameDataFactoryRegistration() { Glacier::g_pGameDataFactory = &g_GameDataFactory; }
    };

    static ZGameDataFactoryRegistration g_GameDataFactoryRegistration;
}
