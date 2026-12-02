#include <BloodMoney/Background/CMetalDetectorAudioDef.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace MetalDetectorAudioProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> WeaponFound{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(CMetalDetectorAudioDef, m_iWeaponFound)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> ScannerLoop{
            .m_Node = {.m_Next = WeaponFound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(CMetalDetectorAudioDef, m_iScannerLoop)};
    }

    const Glacier::RTP::ZPropertyInfo& CMetalDetectorAudioDef::GetProperties() const { return Info; }

    // PC 0x5D4E80; this definition event has no frame work.
    void CMetalDetectorAudioDef::Init() { DeactivateFrameUpdate(); }

    // PC 0x5CF6C0.
    void CMetalDetectorAudioDef::CopyData(const Glacier::ZEventBase* source)
    {
        const auto* definition = static_cast<const CMetalDetectorAudioDef*>(source);
        m_iScannerLoop = definition->m_iScannerLoop;
        m_iWeaponFound = definition->m_iWeaponFound;
    }

    int CMetalDetectorAudioDef::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        return UnknownCommand(command, data);
    }

    // PC registration 0x744230: size 0x38, cases 0x20, priority 0.
    DEFINE_ROUT_CLASS_NAMED(CMetalDetectorAudioDef, ZGEOM, MetalDetectorAudioDef, 0x20, 0,
        0x80A038, MetalDetectorAudioProperties::ScannerLoop, Glacier::ZEventBase, nullptr);
}
