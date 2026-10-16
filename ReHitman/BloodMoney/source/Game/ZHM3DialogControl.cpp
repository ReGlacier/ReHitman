#include <BloodMoney/Game/ZHM3DialogControl.h>
#include <bit>


namespace Hitman {
    // The inherited base is 0x2C. Existing member names/comments are shifted by four bytes;
    // use their actual storage positions without changing this class's current layout.
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_flags, 0x50);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_posBeforeDialog, 0x54);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_MSG_DIALOGPLAYING, 0x60);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_field66, 0x62);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_notifyTargetEvent, 0x68);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_field70, 0x6C);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_unknownPairs74, 0x70);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_field6B0, 0x6AC);
    RE_VERIFY_SIZE(ZHM3DialogControl, 0x6B0); // Current ABI; PC's complete 200-entry storage requires 0x6B4.

    void ZHM3DialogControl::StartDialog(Glacier::ZLNKWHANDS* pFirstPerson, Glacier::ZLNKWHANDS* pSecondPerson, const char* pDialogBaseName, const char* pFirstPersonRoleName,
                                        const char* pSecondPersonRoleName, int startRole, bool a7, bool a8, bool a9, bool a10) 
    {
        // TODO: Finish me
    }

    void ZHM3DialogControl::SetDialogSkipable(bool value) 
    {
        const uint32_t flags = (GetDialogFlags() & ~0x20u) | (value ? 0x20u : 0u);
        m_posBeforeDialog.x = std::bit_cast<float>(flags);
    }

    bool ZHM3DialogControl::IsPlaying() const 
    {
        return (GetDialogFlags() & 1) != 0;
    }

    uint32_t ZHM3DialogControl::GetDialogFlags() const
    {
        // PC 0x6AAC40 / 0x645060: the flag word is at 0x54, not m_flags at 0x50.
        return std::bit_cast<uint32_t>(m_posBeforeDialog.x);
    }

    void ZHM3DialogControl::NotifyOnEnd(Glacier::ZREF target, Glacier::ZMSGID event)
    {
        // PC 0x6AAC60 preserves the high half of the event word's storage.
        m_notifyTargetEvent = std::bit_cast<int32_t>(target);
        m_field70 = (m_field70 & ~0xFFFF) | event;
    }

    void ZHM3DialogControl::SetHMPositionBeforeDialog(const Glacier::ZVector3& position)
    {
        // PC 0x6AADC0: position occupies 0x58..0x63 in the existing declaration.
        m_posBeforeDialog.y = position.x;
        m_posBeforeDialog.z = position.y;
        const uint32_t z = std::bit_cast<uint32_t>(position.z);
        m_MSG_DIALOGPLAYING = static_cast<Glacier::ZMSGID>(z);
        m_field66 = static_cast<Glacier::ZMSGID>(z >> 16);
        m_posBeforeDialog.x = std::bit_cast<float>(GetDialogFlags() | 0x40u);
    }
}