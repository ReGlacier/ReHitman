#pragma once

#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <Glacier/Serializer/ISerializerStream.h>

namespace Hitman::ElevatorSerialization
{
    template <typename T>
    inline T& PropertyValue(Glacier::RTP::ZDataProperty<T>* property, Glacier::ZSerializableBase& object)
    {
        return *reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(&object)
            + reinterpret_cast<uintptr_t>(property->m_Offset));
    }

    template <typename T>
    inline void LoadStructure(Glacier::RTP::ZDataProperty<T>* property,
        Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
    {
        Glacier::RTP::LoadSerializable(&PropertyValue(property, object), &T::Info, stream);
    }

    template <typename T>
    inline void SaveStructure(Glacier::RTP::ZDataProperty<T>* property,
        Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
    {
        Glacier::RTP::SaveSerializable(&PropertyValue(property, object), &T::Info, stream);
    }

    template <typename T>
    inline Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<T>> DataStructure{
        .Load = LoadStructure<T>, .Save = SaveStructure<T>};

    template <typename T>
    inline void ExchangeObject(Glacier::RTP::ZDataProperty<T>* property,
        Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
    {
        stream.Exchange(property->m_Node.m_Name, PropertyValue(property, object));
    }

    template <typename T>
    inline Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<T>> DataObject{
        .Load = ExchangeObject<T>, .Save = ExchangeObject<T>};

    template <size_t Capacity, typename T>
    inline void LoadStackArray(Glacier::RTP::ZDataProperty<Glacier::ZStackArray<Capacity, T>>* property,
        Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
    {
        auto& array = PropertyValue(property, object);
        uint32_t count = 0;
        // PC uses the anonymous container token, not the property's name.
        stream.ExchangeContainer(Glacier::ZToken::Void, &count);
        array.m_lNrEntries = count;
        for (uint32_t i = 0; i < count; ++i)
            Glacier::RTP::LoadSerializable(array.Get(i), &T::Info, stream);
    }

    template <size_t Capacity, typename T>
    inline void SaveStackArray(Glacier::RTP::ZDataProperty<Glacier::ZStackArray<Capacity, T>>* property,
        Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
    {
        auto& array = PropertyValue(property, object);
        uint32_t count = array.m_lNrEntries;
        stream.ExchangeContainer(Glacier::ZToken::Void, &count);
        for (uint32_t i = 0; i < count; ++i)
            Glacier::RTP::SaveSerializable(array.Get(i), &T::Info, stream);
    }

    template <size_t Capacity, typename T>
    inline Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<Glacier::ZStackArray<Capacity, T>>> DataStackArray{
        .Load = LoadStackArray<Capacity, T>, .Save = SaveStackArray<Capacity, T>};

    inline auto& Request = DataStructure<sRequest>;
    inline auto& Manager = DataObject<CRequestElevatorManager>;
    inline auto& RequestArray = DataStackArray<50, sRequest>;
    inline auto& Cells = DataStackArray<64, sElevCell>;
}
