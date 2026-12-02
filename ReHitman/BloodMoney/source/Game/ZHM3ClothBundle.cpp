#include <BloodMoney/Game/ZHM3ClothBundle.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/UI/CUIAction.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace AccessoryProperties
    {
        // PC 0x8124D0 / 0x8124E4: anonymous saved-game fields, reference before bone ID.
        static Glacier::RTP::ZDataProperty<uint32_t> BoneId{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(SAccessoryGeom, iBoneId)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Geom{
            .m_Node = {.m_Next = BoneId, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(SAccessoryGeom, rGeom))};
    }

    STATIC_CLASS_VAR_IMPL(SAccessoryGeom, Glacier::RTP::ZPropertyInfo, Info, 0x8124F8,
        (Glacier::RTP::ZPropertyInfo{AccessoryProperties::Geom, nullptr, nullptr}));

    namespace ClothProperties
    {
        using AccessoryArray = SAccessoryGeom[3];

        // PC array loaders 0x6A04B0 / 0x6A0500 serialize each nonpolymorphic record through its RTP table.
        static void LoadAccessories(Glacier::RTP::ZDataProperty<AccessoryArray>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& bundle = static_cast<ZHM3ClothBundle&>(object);
            stream.BeginArray(stream.GetToken(property->m_Node.m_Name), 3);
            for (auto& accessory : bundle.m_aAccessoryGeoms)
                Glacier::RTP::LoadSerializable(&accessory, &SAccessoryGeom::Info, stream);
            stream.EndArray();
        }

        static void SaveAccessories(Glacier::RTP::ZDataProperty<AccessoryArray>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& bundle = static_cast<ZHM3ClothBundle&>(object);
            stream.BeginArray(stream.GetToken(property->m_Node.m_Name), 3);
            for (auto& accessory : bundle.m_aAccessoryGeoms)
                Glacier::RTP::SaveSerializable(&accessory, &SAccessoryGeom::Info, stream);
            stream.EndArray();
        }

        static void ExchangeCount(Glacier::RTP::ZDataProperty<int8_t>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            // PC 0x6A2F00 uses PT_Char, not PT_Int8, for this signed one-byte field.
            auto& count = static_cast<ZHM3ClothBundle&>(object).m_iNumAccessoryGeoms;
            stream.ExchangeHeader(stream.GetToken(property->m_Node.m_Name), Glacier::ISerializerStream::PT_Char);
            stream.ExchangeData(count);
            stream.ExchangeFooter(Glacier::ISerializerStream::PT_Char);
        }

        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<int8_t>> CountTable{ExchangeCount, ExchangeCount};
        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<AccessoryArray>> AccessoriesTable{
            LoadAccessories, SaveAccessories};
        static Glacier::RTP::ZDataProperty<int8_t> Count{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &CountTable,
            .m_Offset = CLASS_PROPERTY(ZHM3ClothBundle, m_iNumAccessoryGeoms)};
        static Glacier::RTP::ZDataProperty<AccessoryArray> Accessories{
            .m_Node = {.m_Next = Count, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &AccessoriesTable,
            .m_Offset = CLASS_PROPERTY(ZHM3ClothBundle, m_aAccessoryGeoms)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Action{
            .m_Node = {.m_Next = Accessories, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3ClothBundle, m_rAction))};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Elevator{
            .m_Node = {.m_Next = Action, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3ClothBundle, m_rContainingElevator))};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> OriginalParent{
            .m_Node = {.m_Next = Elevator, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3ClothBundle, m_rOriginalParent))};
        static Glacier::RTP::ZDataProperty<bool> Bloody{
            .m_Node = {.m_Next = OriginalParent, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3ClothBundle, m_bBloody)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> HitmanAs{
            .m_Node = {.m_Next = Bloody, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3ClothBundle, m_rHitmanAs))};
    }

    // The PC property-info name is null, independently of the factory's class name.
    STATIC_CLASS_VAR_IMPL(ZHM3ClothBundle, const char*, FactoryName, 0x7888E0, "ZHM3ClothBundle");
    STATIC_CLASS_VAR_IMPL(ZHM3ClothBundle, Glacier::RTP::ZPropertyInfo, Info, 0x812590,
        (Glacier::RTP::ZPropertyInfo{ClothProperties::HitmanAs, &Glacier::ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZHM3ClothBundle, 0x9ADCA8, 0x9ADCAC);
    REGISTER_GLACIER_GEOM_CLASS(ZHM3ClothBundle, ZSTDOBJ, ZHM3ClothBundle::m_TypeId, 0x9ADCF8);

    ZHM3ClothBundle::ZHM3ClothBundle(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom)
        , m_rHitmanAs(0)
        , m_bBloody(false)
        , m_rOriginalParent(0)
        , m_rContainingElevator(0)
        , m_rAction(0)
        , m_iNumAccessoryGeoms(0)
    {
        // PC leaves the three accessory records untouched until RTP or SetAccessoryGeoms populates them.
    }

    ZHM3ClothBundle::~ZHM3ClothBundle() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3ClothBundle::GetProperties() const { return Info; }
    uint32_t ZHM3ClothBundle::GetObjectId() const { return m_Id; }
    void ZHM3ClothBundle::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZHM3ClothBundle::GetOldClassInfo() const { return m_OldClassInfo; }

    void ZHM3ClothBundle::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        Glacier::ZGEOM::LoadObject(stream);
        if (stream.TestStreamFilter(2))
        {
            for (auto& accessory : m_aAccessoryGeoms)
            {
                stream.Exchange("rGeom", accessory.rGeom);
                stream.Exchange("iBoneId", accessory.iBoneId);
            }
        }
    }

    void ZHM3ClothBundle::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        Glacier::ZGEOM::SaveObject(stream);
        if (stream.TestStreamFilter(2))
        {
            for (auto& accessory : m_aAccessoryGeoms)
            {
                stream.Exchange("rGeom", accessory.rGeom);
                stream.Exchange("iBoneId", accessory.iBoneId);
            }
        }
    }

    void ZHM3ClothBundle::CopyData(ZHM3ClothBundle* source)
    {
        if (source->IsDerivedFrom<ZHM3ClothBundle>())
        {
            m_rHitmanAs = source->m_rHitmanAs;
            m_bBloody = source->m_bBloody;
        }
        Glacier::ZGEOM::CopyData(source);
    }

    void ZHM3ClothBundle::ClassInit2()
    {
        Glacier::ZSTDOBJ::ClassInit2();
        m_rOriginalParent = Parent()->GetRef();
    }

    void ZHM3ClothBundle::PostClassInit()
    {
        Glacier::ZSTDOBJ::PostClassInit();
        if (m_rAction)
            return;

        auto* suit = Glacier::ZGEOM::RefToPtr(m_rHitmanAs);
        if (suit && !suit->IsDerivedFrom<ZHM3HmAs>())
            suit = nullptr;
        auto* resources = Glacier::g_pEngineData->m_pLocaleResources;
        const char* actionName = resources->GetResourceText("AllLevels/Actions", "PickupClothes");
        Glacier::zstring localized(actionName);
        if (suit)
        {
            localized.append(" ", 1);
            const char* extra = resources->GetResourceText("AllLevels", static_cast<ZHM3HmAs*>(suit)->ExtraOptionName.c_str());
            localized.append(extra, static_cast<uint32_t>(std::strlen(extra)));
            m_rAction = AddCUIAction(this, localized.c_str(), actionName, 4, 0, 0, 0, 270);
        }
        else
        {
            Hide(true);
            MakeInactive();
        }
    }

    Glacier::ZREF ZHM3ClothBundle::IsClothInElevator()
    {
        const auto elevatorRef = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->FindClosestElevator(GetRef(), 1000.0f);
        if (!elevatorRef)
            return 0;

        auto* elevator = Glacier::ZGEOM::RefToPtr(elevatorRef);
        Glacier::ZGEOM* bound = nullptr;
        SendCommand(elevator, Glacier::g_pEngineData->RegisterZMsg("GETELEVBOUND", 0, __FILE__, __LINE__), &bound);
        Glacier::ZMat3x3 elevatorMat;
        Glacier::ZVector3 elevatorPos, size;
        if (bound)
        {
            bound->GetSize(size);
            bound->GetRootTM(elevatorMat, elevatorPos);
            bound->GetCen(elevatorPos);
            bound->GetRootPoint(elevatorPos);
            size.y += 50.0f;
        }
        else
        {
            elevator->GetSize(size);
            elevator->GetRootTM(elevatorMat, elevatorPos);
            elevatorPos.y += size.y;
            size.y += 100.0f;
        }

        Glacier::ZMat3x3 clothMat;
        Glacier::ZVector3 clothPos;
        GetRootTM(clothMat, clothPos);
        auto relativePos = clothPos - elevatorPos;
        Glacier::vmtmul(relativePos, elevatorMat);
        return std::fabs(relativePos.x) <= size.x && std::fabs(relativePos.y) <= size.y && std::fabs(relativePos.z) <= size.z
            ? elevatorRef : 0;
    }

    void ZHM3ClothBundle::AttachToElevator()
    {
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetRootTM(mat, pos);
        auto* elevator = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(m_rContainingElevator));
        MakeDynamic(false);
        elevator->AttachGeom(BaseGeom(), true);
        SetRootTM(mat, pos);
    }

    void ZHM3ClothBundle::DetachFromElevator()
    {
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetRootTM(mat, pos);
        Parent()->DetachGeom(BaseGeom(), false);
        if (m_rOriginalParent)
        {
            auto* parent = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(m_rOriginalParent));
            parent->AttachGeom(this, true);
            MakeDynamic(false);
            SetAutoRoomAssign(false);
        }
        else
        {
            Glacier::g_pEngineData->m_pRoot->AttachGeom(this, true);
            MakeDynamic(true);
            SetAutoRoomAssign(true);
        }
        SetRootTM(mat, pos);
    }

    void ZHM3ClothBundle::SetAccessoryGeoms(SAccessoryGeom* accessories)
    {
        // PC copies all three records without changing the separately maintained count.
        if (accessories)
            std::memcpy(m_aAccessoryGeoms, accessories, sizeof(m_aAccessoryGeoms));
    }

    void ZHM3ClothBundle::RetireFromLevel()
    {
        if (m_rContainingElevator)
            DetachFromElevator();
        m_bBloody = false;
        MakeInactive();
        MakeDynamic(false);
        Hide(true);
        if (auto* action = Glacier::ZEventBase::RefToPtr(m_rAction))
            static_cast<Glacier::ZAction*>(action)->SafeDelete();
        m_rHitmanAs = 0;
        m_rAction = 0;
    }

    void ZHM3ClothBundle::PlaceOnLevel(float* transform, float* position)
    {
        if (auto* parent = Parent(); parent && parent->GetRef() == m_rOriginalParent)
        {
            Glacier::ZMat3x3 identity;
            Glacier::mreset(identity);
            parent->SetRootTM(identity, Glacier::ZVector3{});
        }
        SetRootTM(Glacier::ZMat3x3(transform), Glacier::ZVector3(position));
        MakeActive();
        MakeDynamic(true);
        SetAutoRoomAssign(true);
        Hide(false);
        m_rContainingElevator = IsClothInElevator();
        if (m_rContainingElevator)
        {
            float deltaY = 0.0f;
            SendCommand(m_rContainingElevator,
                Glacier::g_pEngineData->RegisterZMsg("RequestDeltaY", 0, __FILE__, __LINE__), &deltaY);
            AttachToElevator();
            // The original mutates the caller's position, not just the bundle transform.
            position[1] += deltaY;
            SetRootTM(Glacier::ZMat3x3(transform), Glacier::ZVector3(position));
        }
        BaseGeom()->SetControl(0, 0x20);
        auto* resources = Glacier::g_pEngineData->m_pLocaleResources;
        const char* actionName = resources->GetResourceText("AllLevels/Actions", "PickupClothes");
        Glacier::zstring localized(actionName);
        auto* suit = Glacier::ZGEOM::RefToPtr(m_rHitmanAs);
        if (suit && suit->IsDerivedFrom<ZHM3HmAs>())
        {
            localized.append(" ", 1);
            const char* extra = resources->GetResourceText("AllLevels", static_cast<ZHM3HmAs*>(suit)->ExtraOptionName.c_str());
            localized.append(extra, static_cast<uint32_t>(std::strlen(extra)));
        }
        m_rAction = AddCUIAction(this, localized.c_str(), actionName, 4, 0, 0, 0, 270);
    }
}
