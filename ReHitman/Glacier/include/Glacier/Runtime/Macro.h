#pragma once

#include <Glacier/Glacier.h>
#include <Glacier/Runtime/ZGEOMCLASSINFO.h>
#include <Glacier/Runtime/ZROUTCLASSINFO.h>
#include <Glacier/Runtime/ZFactory.h>
#include <Glacier/Geom/ZGeomValidator.h>
#include <Glacier/ZUniMemory.h>
#include <type_traits>


#define REGISTER_GLACIER_GEOM_CLASS(Class, BaseClass, ClassID, OldClassInfoAddr) \
    Glacier::ZFactoryProducer<Glacier::ZGEOM, Class> Class##_Producer( \
        ClassID, \
        Glacier::ZGEOMCLASSINFO( \
            #Class, \
            sizeof(Class), \
            #BaseClass, \
            ClassID, \
            0, \
            nullptr, \
            Glacier::ZGeomValidator<Class>::SetTypeIDAndMask, \
            &Class::m_Id, \
            &Class::m_Mask \
        ) \
    ); \
    STATIC_CLASS_VAR_IMPL(Class, Glacier::ZGEOMCLASSINFO*, m_OldClassInfo, OldClassInfoAddr, &Class##_Producer.m_Data)

#define REGISTER_GLACIER_GEOM_BASE_CLASS(Class, ClassID, OldClassInfoAddr) \
    Glacier::ZFactoryProducerPure<Class> Class##_Producer( \
        ClassID, \
        Glacier::ZGEOMCLASSINFO( \
            #Class, \
            sizeof(Class), \
            nullptr, \
            ClassID, \
            0, \
            nullptr, \
            Glacier::ZGeomValidator<Class>::SetTypeIDAndMask, \
            &Class::m_Id, \
            &Class::m_Mask \
        ) \
    ); \
    STATIC_CLASS_VAR_IMPL(Class, Glacier::ZGEOMCLASSINFO*, m_OldClassInfo, OldClassInfoAddr, &Class##_Producer.m_Data)

#define REGISTER_GLACIER_GEOM_PURE_CLASS(Class, BaseClass, ClassID, OldClassInfoAddr) \
    Glacier::ZFactoryProducerPure<Glacier::ZGEOM, Class> Class##_Producer( \
        ClassID, \
        Glacier::ZGEOMCLASSINFO( \
            #Class, \
            sizeof(Class), \
            #BaseClass, \
            ClassID, \
            0, \
            nullptr, \
            Glacier::ZGeomValidator<Class>::SetTypeIDAndMask, \
            &Class::m_Id, \
            &Class::m_Mask \
        ) \
    ); \
    STATIC_CLASS_VAR_IMPL(Class, Glacier::ZGEOMCLASSINFO*, m_OldClassInfo, OldClassInfoAddr, &Class##_Producer.m_Data)

#define DECLARE_ID_AND_MASK(cls) \
    STATIC_CLASS_VAR(cls, uint32_t, m_Id); \
    STATIC_CLASS_VAR(cls, uint32_t, m_Mask);

#define DECLARE_ID_AND_MASK_IMPL(cls, id_addr, mask_addr) \
    STATIC_CLASS_VAR_IMPL(cls, uint32_t, m_Id, id_addr, 0u); \
    STATIC_CLASS_VAR_IMPL(cls, uint32_t, m_Mask, mask_addr, 0u);

#define DECLARE_GEOM_CLASS(ClassName, ClassTypeId)                \
    static constexpr uint32_t m_TypeId = ClassTypeId;             \
    STATIC_CLASS_VAR(ClassName, const char*, FactoryName);        \
    STATIC_CLASS_VAR(ClassName, Glacier::RTP::ZPropertyInfo, Info);        \
    STATIC_CLASS_VAR(ClassName, Glacier::ZGEOMCLASSINFO*, m_OldClassInfo); \
    DECLARE_ID_AND_MASK(ClassName);

#define DECLARE_GEOM_CLASS_IMPL(ClassName, BaseClass, OldClassInfoAddr, FactroryName, FactoryAddr, FirstProperty, PropertiesAddr, IDAddr, MaskAddr) \
    static_assert(!std::is_abstract<ClassName>::value, "Looks like you trying to use DECLARE_GEOM_CLASS_IMPL on class with pure virtual methods (one or many). Use DECLARE_GEOM_CLASS_PURE_IMPL instead"); \
    STATIC_CLASS_VAR_IMPL(ClassName, const char*, FactoryName, FactoryAddr, FactroryName);                                                          \
    STATIC_CLASS_VAR_IMPL(ClassName, Glacier::RTP::ZPropertyInfo, Info, PropertiesAddr, (Glacier::RTP::ZPropertyInfo {                              \
        .First = FirstProperty,                                                                                                                     \
        .Super = &BaseClass::Info,                                                                                                                  \
        .Name = ClassName::FactoryName                                                                                                              \
    }));                                                                                                                                            \
    DECLARE_ID_AND_MASK_IMPL(ClassName, IDAddr, MaskAddr);                                                                                          \
    REGISTER_GLACIER_GEOM_CLASS(ClassName, BaseClass, ClassName::m_TypeId, OldClassInfoAddr);

#define DECLARE_GEOM_CLASS_PURE_IMPL(ClassName, BaseClass, OldClassInfoAddr, FactroryName, FactoryAddr, FirstProperty, PropertiesAddr, IDAddr, MaskAddr) \
    STATIC_CLASS_VAR_IMPL(ClassName, const char*, FactoryName, FactoryAddr, FactroryName);                                                               \
    STATIC_CLASS_VAR_IMPL(ClassName, Glacier::RTP::ZPropertyInfo, Info, PropertiesAddr, (Glacier::RTP::ZPropertyInfo {                                   \
        .First = FirstProperty,                                                                                                                          \
        .Super = &BaseClass::Info,                                                                                                                       \
        .Name = ClassName::FactoryName                                                                                                                   \
    }));                                                                                                                                                 \
    DECLARE_ID_AND_MASK_IMPL(ClassName, IDAddr, MaskAddr);                                                                                               \
    REGISTER_GLACIER_GEOM_PURE_CLASS(ClassName, BaseClass, ClassName::m_TypeId, OldClassInfoAddr);

// Legacy metadata arguments remain accepted; only DEFINE_ROUT_CLASS registers producers.
#define DECLARE_ROUT_CLASS(Class, ...) \
    static Glacier::ZFactoryProducer<Glacier::ZBaseConRout, Class> Class##_Producer; \
    static Glacier::ZFactoryProducer<Glacier::ZBaseConRout, Class> Class##_Producer2; \
    STATIC_CLASS_VAR(Class, Glacier::RTP::ZPropertyInfo, Info);

#define DEFINE_ROUT_CLASS(Class, BaseClass, _FactoryName, RoutCases, Prio, PropertiesAddr, FirstProperty, SuperClass) \
    DEFINE_ROUT_CLASS_NAMED(Class, BaseClass, _FactoryName, RoutCases, Prio, PropertiesAddr, FirstProperty, SuperClass, #_FactoryName)

// Some PC event property tables are anonymous even though their factories have names.
#define DEFINE_ROUT_CLASS_NAMED(Class, BaseClass, _FactoryName, RoutCases, Prio, PropertiesAddr, FirstProperty, SuperClass, PropertyName) \
    GLACIER_API Glacier::ZROUTCLASSINFO BaseClass##_##_FactoryName##_ClassInfo(\
        #BaseClass "_" #_FactoryName, \
        sizeof(Class), \
        nullptr, \
        #_FactoryName, \
        #BaseClass, \
        Prio, \
        RoutCases, \
        nullptr \
    ); \
    Glacier::ZFactoryProducer<Glacier::ZBaseConRout, Class> Class::Class##_Producer { \
        #BaseClass "_" #_FactoryName, BaseClass##_##_FactoryName##_ClassInfo \
    }; \
    Glacier::ZFactoryProducer<Glacier::ZBaseConRout, Class> Class::Class##_Producer2 { \
        #_FactoryName, BaseClass##_##_FactoryName##_ClassInfo \
    }; \
    STATIC_CLASS_VAR_IMPL(Class, Glacier::RTP::ZPropertyInfo, Info, PropertiesAddr, (Glacier::RTP::ZPropertyInfo { \
        .First = FirstProperty, \
        .Super = &SuperClass::Info, \
        .Name = PropertyName \
    }));
