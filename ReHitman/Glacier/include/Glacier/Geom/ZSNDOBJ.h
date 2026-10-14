#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Geom/ZSTDOBJ.h>

namespace Glacier
{
    // fwds
    class ZSoundObject;


    class ZSNDOBJ : public ZSTDOBJ
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZSNDOBJ, 0x200012u);

        // vftable
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        void Activate(bool bActive) override;
        int32_t ClassCommand(ZMSGID Msg, void* pData) override;
        virtual void ModifyGeomCon(int AddBits, int RemoveBits);

        // methods
        ZSNDOBJ(const char* psName, ZBaseGeom* pBaseGeom);

        bool Play(float fFadeIn = 0.0f);
        bool Stop(float fFadeOut = 0.0f);
        bool AttachToDefaultRoom(bool bOverride);
        void SetNewParent(Glacier::ZREF parentREF);
        ZSoundObject* GetSoundObject();

        // data (total size is 0x1C, base size is 0x10)
        ZAUDIOREF m_AudioRef;
        SREF m_rZSoundRef;
        bool m_bPlayable;
        bool m_bActive;
        RE_ADD_PADDING(2);
    }; // Size 0x1C
    RE_VERIFY_OFFSET(ZSNDOBJ, m_AudioRef, 0x10);
    RE_VERIFY_OFFSET(ZSNDOBJ, m_rZSoundRef, 0x14);
    RE_VERIFY_OFFSET(ZSNDOBJ, m_bPlayable, 0x18);
    RE_VERIFY_OFFSET(ZSNDOBJ, m_bActive, 0x19);
    RE_VERIFY_SIZE(ZSNDOBJ, 0x1C); // Verified
}
