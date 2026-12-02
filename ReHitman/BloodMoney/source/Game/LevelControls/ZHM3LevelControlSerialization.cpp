#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/RTP/Base.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <type_traits>

namespace Hitman
{
    namespace
    {
        // Member-bound callbacks keep the PC wire types/array envelopes without
        // imposing ZGEOMREF wrappers on the already-reversed object layout.
        template<auto Member>
        using PropertyValue = std::remove_reference_t<decltype(std::declval<ZHM3LevelControl>().*Member)>;

        void ExchangeReference(Glacier::ISerializerStream& stream, const char* name, Glacier::ZREF& ref)
        {
            if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
                stream.Exchange(name, ref);
            else if (stream.IsSaving())
            {
                ZASSERT(false);
            }
            else
            {
                const char* refName = nullptr;
                stream.Exchange(name, refName);
                ref = Glacier::g_pSysInterface->m_pEngineData->GetREFByName(refName);
            }
        }

        void ExchangeRefTable(Glacier::ISerializerStream& stream, const char* name, Glacier::REFTAB& table)
        {
            const bool savedGame = stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame);
            if (stream.IsSaving()) ZASSERT(savedGame);
            uint32_t count = stream.IsSaving() ? static_cast<uint32_t>(table.Count()) : 0;
            stream.ExchangeContainer(name, count);
            const uint32_t bytes = table.GetEleSize() * sizeof(uint32_t);
            if (stream.IsSaving())
            {
                Glacier::RefRun run;
                table.RunInitNxtRef(&run);
                while (auto* record = table.RunNxtRefPtr(&run))
                    stream.ExchangeRaw(Glacier::ZToken::Void, record, bytes);
            }
            else
            {
                table.Clear();
                for (uint32_t i = 0; i < count; ++i)
                {
                    if (savedGame)
                    {
                        // Add returns the user-data pointer immediately after the reference word.
                        stream.ExchangeRaw(Glacier::ZToken::Void, table.Add(0) - 1, bytes);
                    }
                    else
                    {
                        const char* refName = nullptr;
                        stream.Exchange(Glacier::ZToken::Void, refName);
                        table.Add(Glacier::g_pSysInterface->m_pEngineData->GetREFByName(refName));
                    }
                }
            }
        }

        template<auto Member, bool Unsigned = false, bool GeometryReference = false>
        void ExchangeProperty(Glacier::RTP::ZDataProperty<PropertyValue<Member>>* property,
                              Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& value = static_cast<ZHM3LevelControl&>(object).*Member;
            const char* name = property->m_Node.m_Name;
            if constexpr (std::is_array_v<PropertyValue<Member>>)
                stream.ExchangeArray(name, value, static_cast<uint32_t>(std::extent_v<PropertyValue<Member>>));
            else if constexpr (std::is_base_of_v<Glacier::REFTAB, PropertyValue<Member>>)
                ExchangeRefTable(stream, name, value);
            else if constexpr (std::is_same_v<Glacier::TIMETYPE, PropertyValue<Member>>)
                stream.Exchange(name, value.secs);
            else if constexpr (GeometryReference)
                ExchangeReference(stream, name, value);
            else if constexpr (Unsigned)
            {
                uint32_t wire = static_cast<uint32_t>(value);
                stream.Exchange(name, wire);
                value = static_cast<PropertyValue<Member>>(wire);
            }
            else
                stream.Exchange(name, value);
        }

        template<auto Member, bool Unsigned = false, bool GeometryReference = false>
        Glacier::RTP::ZDataProperty<PropertyValue<Member>> MakeProperty(
            Glacier::RTP::cNode* next, uint32_t filter, PropertyValue<Member>* offset)
        {
            using Property = Glacier::RTP::ZDataProperty<PropertyValue<Member>>;
            static Glacier::RTP::tVirtualTable<Property> table{
                &ExchangeProperty<Member, Unsigned, GeometryReference>,
                &ExchangeProperty<Member, Unsigned, GeometryReference>};
            return {{next, nullptr, filter}, &table, offset};
        }

        auto WaterSplash = MakeProperty<&ZHM3LevelControl::m_rWaterSplashParticleSystem, false, true>(
            nullptr, 1, CLASS_PROPERTY(ZHM3LevelControl, m_rWaterSplashParticleSystem));
        auto Breath = MakeProperty<&ZHM3LevelControl::m_rBreathEmitter, false, true>(
            WaterSplash, 2, CLASS_PROPERTY(ZHM3LevelControl, m_rBreathEmitter));
        auto SuitcaseBoxes = MakeProperty<&ZHM3LevelControl::m_rtSuitcaseBoxes>(
            Breath, 2, CLASS_PROPERTY(ZHM3LevelControl, m_rtSuitcaseBoxes));
        auto SecurityDevice = MakeProperty<&ZHM3LevelControl::m_rSecurityDevice, false, true>(
            SuitcaseBoxes, 2, CLASS_PROPERTY(ZHM3LevelControl, m_rSecurityDevice));
        auto Witnesses = MakeProperty<&ZHM3LevelControl::m_rtWitnesses>(
            SecurityDevice, 2, CLASS_PROPERTY(ZHM3LevelControl, m_rtWitnesses));
        auto ClothList = MakeProperty<&ZHM3LevelControl::m_rtClothlist>(
            Witnesses, 2, CLASS_PROPERTY(ZHM3LevelControl, m_rtClothlist));
        auto BeginningItems = MakeProperty<&ZHM3LevelControl::m_BeginningItems>(
            ClothList, 2, CLASS_PROPERTY(ZHM3LevelControl, m_BeginningItems));
        auto Anastetic = MakeProperty<&ZHM3LevelControl::m_iSyringeUsed_Anastetic>(
            BeginningItems, 2, CLASS_PROPERTY(ZHM3LevelControl, m_iSyringeUsed_Anastetic));
        auto Poison = MakeProperty<&ZHM3LevelControl::m_iSyringeUsed_Poison>(
            Anastetic, 2, CLASS_PROPERTY(ZHM3LevelControl, m_iSyringeUsed_Poison));
        auto HeartAttack = MakeProperty<&ZHM3LevelControl::m_iSyringeUsed_HeartAttack>(
            Poison, 2, CLASS_PROPERTY(ZHM3LevelControl, m_iSyringeUsed_HeartAttack));
        auto ShowNotoriety = MakeProperty<&ZHM3LevelControl::m_bShowNotoriety>(
            HeartAttack, 2, CLASS_PROPERTY(ZHM3LevelControl, m_bShowNotoriety));
        auto CompletedObjectives = MakeProperty<&ZHM3LevelControl::m_lObjectiveCompletedFlags>(
            ShowNotoriety, 2, CLASS_PROPERTY(ZHM3LevelControl, m_lObjectiveCompletedFlags));
        auto HiddenObjectives = MakeProperty<&ZHM3LevelControl::m_lObjectiveHiddenFlags>(
            CompletedObjectives, 2, CLASS_PROPERTY(ZHM3LevelControl, m_lObjectiveHiddenFlags));
        auto OnelinerTime = MakeProperty<&ZHM3LevelControl::m_fTimeSinceLastOneliner>(
            HiddenObjectives, 2, CLASS_PROPERTY(ZHM3LevelControl, m_fTimeSinceLastOneliner));
        auto AudioPauseObjects = MakeProperty<&ZHM3LevelControl::m_rtAudioPauseObjects>(
            OnelinerTime, 2, CLASS_PROPERTY(ZHM3LevelControl, m_rtAudioPauseObjects));
        auto HarmedCharacters = MakeProperty<&ZHM3LevelControl::m_HarmedCharacters>(
            AudioPauseObjects, 2, CLASS_PROPERTY(ZHM3LevelControl, m_HarmedCharacters));
        auto TargetsKilledWith = MakeProperty<&ZHM3LevelControl::m_arTargetsKilledWith>(
            HarmedCharacters, 2, CLASS_PROPERTY(ZHM3LevelControl, m_arTargetsKilledWith));
        auto Targets = MakeProperty<&ZHM3LevelControl::m_arTargets>(
            TargetsKilledWith, 2, CLASS_PROPERTY(ZHM3LevelControl, m_arTargets));
        auto ActorCount = MakeProperty<&ZHM3LevelControl::m_iActorCount, true>(
            Targets, 2, CLASS_PROPERTY(ZHM3LevelControl, m_iActorCount));
        auto CustomWeaponsStart = MakeProperty<&ZHM3LevelControl::m_iCustomWeaponsStart, true>(
            ActorCount, 2, CLASS_PROPERTY(ZHM3LevelControl, m_iCustomWeaponsStart));
        auto TapeStolen = MakeProperty<&ZHM3LevelControl::m_bTapeStolen>(
            CustomWeaponsStart, 2, CLASS_PROPERTY(ZHM3LevelControl, m_bTapeStolen));
        auto NumDisguises = MakeProperty<&ZHM3LevelControl::m_iNumDisguisesUsed>(
            TapeStolen, 2, CLASS_PROPERTY(ZHM3LevelControl, m_iNumDisguisesUsed));
        auto Disguises = MakeProperty<&ZHM3LevelControl::m_pDisguisesUsed>(
            NumDisguises, 2, CLASS_PROPERTY(ZHM3LevelControl, m_pDisguisesUsed));
        auto HitmanDiedAt = MakeProperty<&ZHM3LevelControl::m_fHitmanDiedAt>(
            Disguises, 2, CLASS_PROPERTY(ZHM3LevelControl, m_fHitmanDiedAt));

        void LoadHash(Glacier::ISerializerStream& stream, Glacier::ZIntHash& hash,
                      const char* countName, const char* usesName, const char* weaponName)
        {
            uint32_t count = 0;
            stream.Exchange(countName, count);
            hash.Clear();
            for (uint32_t i = 0; i < count; ++i)
            {
                uint32_t uses = 0;
                int32_t weapon = 0;
                stream.Exchange(usesName, uses);
                stream.Exchange(weaponName, weapon);
                hash.Put(weapon, uses, true);
            }
        }

        void SaveHash(Glacier::ISerializerStream& stream, Glacier::ZIntHash& hash,
                      const char* countName, const char* usesName, const char* weaponName)
        {
            uint32_t count = hash.Count();
            stream.Exchange(countName, count);
            uint32_t cursor = 0;
            while (auto* node = hash.Next(&cursor))
            {
                stream.Exchange(usesName, node->m_Value);
                stream.Exchange(weaponName, node->m_Key);
            }
        }
    }

    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, Glacier::RTP::ZPropertyInfo, Info, 0x0080721C,
        (Glacier::RTP::ZPropertyInfo{HitmanDiedAt, &Glacier::ZEventBase::Info, "ZHM3LevelControl"}));

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControl::GetProperties() const
    {
        return Info;
    }

    void ZHM3LevelControl::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        Glacier::RTP::cBase::LoadObject(stream);
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            return;
        LoadHash(stream, m_WeaponsUsedToKill, "m_WeaponsUsedToKill",
                 "m_WeaponsUsedToKill.iNumUsed", "m_WeaponsUsedToKill.rWeapon");
        LoadHash(stream, m_WeaponsFired, "m_WeaponsFired",
                 "m_WeaponsFired.iNumUsed", "m_WeaponsFired.rWeapon");
        m_pMusicController->LoadSave(stream);
    }

    void ZHM3LevelControl::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        Glacier::RTP::cBase::SaveObject(stream);
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            return;
        SaveHash(stream, m_WeaponsUsedToKill, "m_WeaponsUsedToKill",
                 "m_WeaponsUsedToKill.iNumUsed", "m_WeaponsUsedToKill.rWeapon");
        SaveHash(stream, m_WeaponsFired, "m_WeaponsFired",
                 "m_WeaponsFired.iNumUsed", "m_WeaponsFired.rWeapon");
        m_pMusicController->LoadSave(stream);
    }
}
