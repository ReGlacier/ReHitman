#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/Glacier.h>
#include <Glacier/Serializer/ZStructureBase.h>

namespace Hitman
{
    struct SAccessoryGeom : Glacier::ZStructureBase
    {
        STATIC_CLASS_VAR(SAccessoryGeom, Glacier::RTP::ZPropertyInfo, Info);

        Glacier::ZREF rGeom;
        uint32_t iBoneId;
    };
    RE_VERIFY_SIZE(SAccessoryGeom, 0x8);
    RE_VERIFY_OFFSET(SAccessoryGeom, rGeom, 0x0);
    RE_VERIFY_OFFSET(SAccessoryGeom, iBoneId, 0x4);

    class ZHM3ClothBundle : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3ClothBundle, 0x200447u);

        ZHM3ClothBundle(const char* name, Glacier::ZBaseGeom* baseGeom); // PC 0x5B4370
        ~ZHM3ClothBundle() override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override; // PC 0x5B45A0
        void SaveObject(Glacier::IOutputSerializerStream& stream) override; // PC 0x5B4640
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override; // PC 0x5B4110
        uint32_t GetObjectId() const override; // PC 0x5B43F0
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override; // PC 0x5B4400
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override; // PC 0x5B4120
        void ClassInit2() override; // PC 0x5B4460
        void PostClassInit() override; // PC 0x5B4730

        // PC slot 104 remains inherited; the cloth-specific overload is slot 118.
        using Glacier::ZSTDOBJ::CopyData;
        virtual void CopyData(ZHM3ClothBundle* source); // PC 0x5B4420

        Glacier::ZREF IsClothInElevator(); // PC 0x5B4130
        void AttachToElevator(); // PC 0x5B42A0
        void DetachFromElevator(); // PC 0x5B4480 (descriptive name)
        void SetAccessoryGeoms(SAccessoryGeom* accessories); // PC 0x5B4300
        void PlaceOnLevel(float* transform, float* position); // PC 0x5B4890
        void RetireFromLevel(); // PC 0x5B4520

        //data (total size is 0x40, base size is 0x10)
        Glacier::ZREF m_rHitmanAs;
        bool m_bBloody;
        Glacier::ZREF m_rOriginalParent;
        Glacier::ZREF m_rContainingElevator;
        Glacier::ZREF m_rAction;
        SAccessoryGeom m_aAccessoryGeoms[3];
        int8_t m_iNumAccessoryGeoms;

    };
    RE_VERIFY_SIZE(ZHM3ClothBundle, 0x40);
    RE_VERIFY_OFFSET(ZHM3ClothBundle, m_rHitmanAs, 0x10);
    RE_VERIFY_OFFSET(ZHM3ClothBundle, m_bBloody, 0x14);
    RE_VERIFY_OFFSET(ZHM3ClothBundle, m_rOriginalParent, 0x18);
    RE_VERIFY_OFFSET(ZHM3ClothBundle, m_rContainingElevator, 0x1C);
    RE_VERIFY_OFFSET(ZHM3ClothBundle, m_rAction, 0x20);
    RE_VERIFY_OFFSET(ZHM3ClothBundle, m_aAccessoryGeoms, 0x24);
    RE_VERIFY_OFFSET(ZHM3ClothBundle, m_iNumAccessoryGeoms, 0x3C);
}