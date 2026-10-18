#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>

namespace Hitman
{
    class ZFiberWire : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZFiberWire, 0x20041Du);

        enum FIBERWIRETYPE : int32_t
        {
            FW_HANDLE_RIGHT = 0,
            FW_HANDLE_LEFT = 1,
            FW_WIRE = 2,
        };

        ZFiberWire(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZFiberWire() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        int32_t ClassCommand(Glacier::ZMSGID command, void* data) override;
        void CopyData(const Glacier::ZGEOM* source) override;
        void CorrectOwnerDrawPartMatrix(Glacier::ZMatrix& matrix,
            Glacier::ZBaseGeom* ownerBaseGeom, Glacier::ZBone* bones) override;

        bool m_bEnabled;             // +0x10
        RE_ADD_PADDING(3);
        FIBERWIRETYPE m_eType;       // +0x14
    };
    RE_VERIFY_SIZE(ZFiberWire, 0x18);
    RE_VERIFY_OFFSET(ZFiberWire, m_bEnabled, 0x10);
    RE_VERIFY_OFFSET(ZFiberWire, m_eType, 0x14);
}
