#include <BloodMoney/Game/ZFiberWire.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    using Glacier::ZSTDOBJ;

    ZFiberWire::ZFiberWire(const char* name, Glacier::ZBaseGeom* baseGeom)
        : ZSTDOBJ(name, baseGeom)
        , m_bEnabled(false)
    {
        // PC 0x651E50 leaves the selector to RTP loading.
    }

    ZFiberWire::~ZFiberWire() = default;
    const Glacier::RTP::ZPropertyInfo& ZFiberWire::GetProperties() const { return Info; }
    uint32_t ZFiberWire::GetObjectId() const { return m_Id; }
    void ZFiberWire::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZFiberWire::GetOldClassInfo() const { return m_OldClassInfo; }

    void ZFiberWire::ClassInit()
    {
        EnableClassCall(32);
        ZSTDOBJ::ClassInit();
    }

    void ZFiberWire::ClassInit2()
    {
        BaseGeom()->SetControl(Glacier::ZCINVISIBLE, 0);
        m_bEnabled = false;
    }

    int32_t ZFiberWire::ClassCommand(Glacier::ZMSGID command, void* data)
    {
        // PC shares these exact resolver objects with ZHM3ItemWeapon.
        if (ZHM3ItemWeapon::s_msgActivatePianoWire == command)
        {
            BaseGeom()->SetControl(0, Glacier::ZCINVISIBLE);
            m_bEnabled = true;
            return 0;
        }
        if (ZHM3ItemWeapon::s_msgDeactivatePianoWire == command)
        {
            BaseGeom()->SetControl(Glacier::ZCINVISIBLE, 0);
            m_bEnabled = false;
            return 0;
        }
        return ZGEOM::ClassCommand(command, data);
    }

    void ZFiberWire::CopyData(const Glacier::ZGEOM* source)
    {
        const auto* wire = static_cast<const ZFiberWire*>(source);
        m_bEnabled = wire->m_bEnabled;
        m_eType = wire->m_eType;
        ZGEOM::CopyData(source);
    }

    // PC 0x651F40: the third stack argument is an optional replacement bone pose.
    void ZFiberWire::CorrectOwnerDrawPartMatrix(Glacier::ZMatrix& matrix,
        Glacier::ZBaseGeom* ownerBaseGeom, Glacier::ZBone* bones)
    {
        using namespace Glacier;
        if (!m_bEnabled)
            return;

        auto* ownerGeom = ownerBaseGeom->GetGeom();
        ZASSERT(ownerGeom->IsDerivedFrom<ZLNKOBJ>());
        auto* owner = static_cast<ZLNKOBJ*>(ownerGeom);
        auto* modifier = owner->GetBoneModifier();
        const auto getHandle = [&](uint32_t boneId, ZMatrix& handle)
        {
            modifier->GetBoneMatPos(handle.m0, handle.p0, boneId, owner, bones);
            // Glacier stores the Z, Y, X basis vectors in this order.
            vaddscalar(handle.p0.Get(), handle.p0.Get(), &handle.m0.data[0], -1.0f);
            vaddscalar(handle.p0.Get(), handle.p0.Get(), &handle.m0.data[3], 7.0f);
            vaddscalar(handle.p0.Get(), handle.p0.Get(), &handle.m0.data[6], 8.0f);
            owner->GetRootMatPos(handle.m0, handle.p0);
        };

        ZMatrix right;
        ZMatrix left;
        getHandle(31u, right);
        getHandle(32u, left);
        switch (m_eType)
        {
        case FW_HANDLE_RIGHT:
            matrix = right;
            break;
        case FW_HANDLE_LEFT:
            matrix = left;
            break;
        case FW_WIRE:
        {
            const float distance = vdist(right.p0.Get(), left.p0.Get());
            ZVector3 direction;
            vsub(direction.Get(), right.p0.Get(), left.p0.Get());
            ZMatrix wire;
            createmat(wire.m0.data, direction.Get(), nullptr);
            vpul(wire.p0.Get(), right.p0.Get(), left.p0.Get(), 0.5f);
            vscalar(&wire.m0.data[0], distance * 0.045454547f);
            matrix = wire;
            break;
        }
        default:
            break;
        }
    }

    namespace FiberWireProperties
    {
        static Glacier::ZEnumEntry Types[] = {
            {nullptr, ZFiberWire::FW_HANDLE_RIGHT, "FW_HANDLE_RIGHT"},
            {&Types[0], ZFiberWire::FW_HANDLE_LEFT, "FW_HANDLE_LEFT"},
            {&Types[1], ZFiberWire::FW_WIRE, "FW_WIRE"}};
        static Glacier::ZEnumInfo TypeInfo{&Types[2], "FIBERWIRETYPE", sizeof(ZFiberWire::FIBERWIRETYPE)};
        static Glacier::RTP::ZEnumProperty Type{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZFiberWire, m_eType),
            .m_Info = &TypeInfo};
        static Glacier::RTP::ZDataProperty<bool> Enabled{
            .m_Node = {.m_Next = Type, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZFiberWire, m_bEnabled)};
    }

    STATIC_CLASS_VAR_IMPL(ZFiberWire, const char*, FactoryName, 0x79CED0, "ZFiberWire");
    STATIC_CLASS_VAR_IMPL(ZFiberWire, Glacier::RTP::ZPropertyInfo, Info, 0x813A48,
        (Glacier::RTP::ZPropertyInfo{FiberWireProperties::Enabled, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZFiberWire, 0x9B1B98, 0x9B1B9C);
    REGISTER_GLACIER_GEOM_CLASS(ZFiberWire, ZSTDOBJ, ZFiberWire::m_TypeId, 0x9B1BC0);
}
