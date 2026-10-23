#include <BloodMoney/Game/OnLevel/ZInterestPoint.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    namespace InterestPointProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;

        // PC 0x80D448..0x80D460: reverse-linked entries, four-byte enum.
        static ZEnumEntry ActivationStates[] = {
            {nullptr, static_cast<int>(ZInterestPoint::eStartActivated::False), "False"},
            {&ActivationStates[0], static_cast<int>(ZInterestPoint::eStartActivated::True), "True"}};
        static ZEnumInfo ActivationStateInfo{
            &ActivationStates[1], "eStartActivated", sizeof(ZInterestPoint::eStartActivated)};

        // PC 0x80D498..0x80D4C8.
        static ZEnumEntry InterestTypes[] = {
            {nullptr, static_cast<int>(ZInterestPoint::eInterestType::FOOD), "FOOD"},
            {&InterestTypes[0], static_cast<int>(ZInterestPoint::eInterestType::DRINK), "DRINK"},
            {&InterestTypes[1], static_cast<int>(ZInterestPoint::eInterestType::TOILET), "TOILET"},
            {&InterestTypes[2], static_cast<int>(ZInterestPoint::eInterestType::INTERESTING), "INTERESTING"}};
        static ZEnumInfo InterestTypeInfo{
            &InterestTypes[3], "eInterestType", sizeof(ZInterestPoint::eInterestType)};

        // PC 0x80D4EC..0x80D51C.
        static ZEnumEntry InterestLevels[] = {
            {nullptr, static_cast<int>(ZInterestPoint::eInterestLevel::IL_Neutral), "IL_Neutral"},
            {&InterestLevels[0], static_cast<int>(ZInterestPoint::eInterestLevel::IL_Interesting), "IL_Interesting"},
            {&InterestLevels[1], static_cast<int>(ZInterestPoint::eInterestLevel::IL_Strange), "IL_Strange"},
            {&InterestLevels[2], static_cast<int>(ZInterestPoint::eInterestLevel::IL_Suspicious), "IL_Suspicious"}};
        static ZEnumInfo InterestLevelInfo{
            &InterestLevels[3], "eInterestLevel", sizeof(ZInterestPoint::eInterestLevel)};

        // PC 0x80D46C..0x80D554, tail-first. Native offsets exclude the +4
        // serializable subobject; CLASS_PROPERTY computes the project equivalent.
        static ZEnumProperty ActivationState{
            {nullptr, nullptr, 1}, &VirtualTables::Enum,
            CLASS_PROPERTY(ZInterestPoint, m_eActivationState), &ActivationStateInfo};
        // PC 0x80D484 uses Data_uint (0x806774), not signed integer data.
        static ZDataProperty<uint32_t> UpdateInterval{
            {ActivationState, nullptr, 1}, &VirtualTables::Data_uint,
            CLASS_PROPERTY(ZInterestPoint, m_lUpdateInterval)};
        static ZEnumProperty InterestType{
            {UpdateInterval, nullptr, 1}, &VirtualTables::Enum,
            CLASS_PROPERTY(ZInterestPoint, m_eInterestType), &InterestTypeInfo};
        static ZEnumProperty InterestLevel{
            {InterestType, nullptr, 1}, &VirtualTables::Enum,
            CLASS_PROPERTY(ZInterestPoint, m_eInterestLevel), &InterestLevelInfo};
        static ZDataProperty<float> Probability{
            {InterestLevel, nullptr, 3}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZInterestPoint, m_fProbability)};
        static ZDataProperty<float> Radius{
            {Probability, nullptr, 3}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZInterestPoint, m_fRadius)};
    }

    // PC registrar 0x743F00 / class-info 0x9AF1BC: size 0x74, 48 cases, priority 0.
    DEFINE_ROUT_CLASS_NAMED(ZInterestPoint, ZGEOM, InterestPoint, 48, 0,
        0x0080D568, InterestPointProperties::Radius, Glacier::ZEventBase, nullptr);

    const Glacier::RTP::ZPropertyInfo& ZInterestPoint::GetProperties() const
    {
        return Info;
    }
}
