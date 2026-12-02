#include <Glacier/ScriptEngine/ZScriptCComponent.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/ScriptEngine/Globals.h>
#include <Glacier/Component/ZComponentProducer.h>


namespace Glacier
{
    ZScriptCComponent::ZScriptCComponent()
    {
        ScriptEngine::InstallScriptMessages(ZScriptC_ZMessages, Uniques);
    }

    ZScriptCComponent::~ZScriptCComponent()
    {
        ScriptEngine::DestroyScriptMessages();
    }

#ifndef REHITMAN_TESTS
    // PC/PS2: ZComponentProducer<ZScriptCComponent>("ZScriptCComponent", ""), group 0
    // (ZComponentDescription<0, ZComponentDefaultAllocator> on PC 0x43C260).
    GLACIER_SINGLETON_COMPONENT(ZScriptCComponent, "")
#endif

    // Global thing. The singleton pointer must match the actual base chain
    // (ZRuntimeComponentBase, group 0) — the previous ZGlobalComponentBase spelling
    // defined a second, never-published instance variable.
    template <>
    ZScriptCComponent* ZComponentSingleton<ZScriptCComponent, ZRuntimeComponentBase>::m_pInstance = nullptr;
}