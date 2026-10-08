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
        virtual void ModifyGeomCon(int AddBits, int RemoveBits);

        // methods
        ZSNDOBJ(const char* psName, ZBaseGeom* pBaseGeom);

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
    RE_VERIFY_SIZE(ZSNDOBJ, 0x1C); // Verified
}
