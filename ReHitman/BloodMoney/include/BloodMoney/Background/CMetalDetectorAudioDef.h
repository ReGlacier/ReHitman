#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class CMetalDetectorAudioDef : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CMetalDetectorAudioDef);

        CMetalDetectorAudioDef() = default;
        ~CMetalDetectorAudioDef() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void CopyData(const Glacier::ZEventBase* source) override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::ZAUDIOREF m_iScannerLoop;
        Glacier::ZAUDIOREF m_iWeaponFound;
    };
    RE_VERIFY_SIZE(CMetalDetectorAudioDef, 0x38);
    RE_VERIFY_OFFSET(CMetalDetectorAudioDef, m_iScannerLoop, 0x30);
    RE_VERIFY_OFFSET(CMetalDetectorAudioDef, m_iWeaponFound, 0x34);
}
