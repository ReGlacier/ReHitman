#pragma once

#include <Glacier/Component/ZComponentProducerData.h>

namespace Glacier
{
    template <typename Component>
    class ZComponentProducer : public ZComponentProducerData
    {
    public:
        // types
        using Description_t = typename Component::Description_t;

        // constants
        static constexpr ZComponentGroupId GROUP_ID = Description_t::COMPONENT_GROUP;

        // methods
        ZComponentProducer(ZComponentId id, char* creationParameters)
            : ZComponentProducerData(
                id,
                GROUP_ID,
                &Description_t::template MakeFunctions<Component>::Create,
                &Description_t::template MakeFunctions<Component>::Destroy,
                &Description_t::template MakeFunctions<Component>::SetInstance,
                creationParameters
            )
        {
            // PC 0x43C260 (ZScriptCComponent) / sub_446D20 (ZSysMem): a dependent
            // producer depends on its family root's ComponentId() — the type the
            // ZComponentManager<T> producer is registered under — so dependency
            // sorting creates the manager before the first component's
            // InitializeComponent().
            if (GetType() == ZComponentProducerData::Types::DEPENDENT)
            {
                AddDependency(typename Component::Family_t::ComponentId());
            }
        }

        ~ZComponentProducer() = default;
    };

    // Registers Type as an auto-created singleton component, mirroring the original
    // engine's static ZComponentProducer<T> registration (PC sysmem.cpp etc.): id ==
    // type name, Params is the creation-parameters string ("" or "parent ZSysMem" /
    // "depends ..." style). Type must be a single unqualified token resolvable in the
    // enclosing namespace. Skipped in the test build, where tests construct their own
    // singleton fixtures directly instead of going through CreateComponents().
#ifndef REHITMAN_TESTS
    #define GLACIER_SINGLETON_COMPONENT(Type, Params) \
        namespace \
        { \
            char g_szSingletonParams_##__LINE__[] = Params; \
            Glacier::ZComponentProducer<Type> g_singletonProducer_##__LINE__(#Type, g_szSingletonParams_##__LINE__); \
        }
#else
    #define GLACIER_SINGLETON_COMPONENT(Type, Params)
#endif
}
