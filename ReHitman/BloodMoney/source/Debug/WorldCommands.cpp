#include <BloodMoney/Debug/WorldCommands.h>

#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>

#include <Glacier/EventBase/ZBaseConRout.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Render/Debug/Globals.h>
#include <Glacier/Render/View/ZRenderViewBase.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/ZUniAssert.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>


namespace Hitman
{
    namespace
    {
        using namespace Glacier;

        ZEngineDataBase* RequireEngineData(const char* command)
        {
            if (!g_pSysInterface || !g_pSysInterface->m_pEngineData)
            {
                printf("%s: engine data is unavailable; start the engine first\n", command);
                return nullptr;
            }
            return g_pSysInterface->m_pEngineData;
        }

        // Match InventoryCommands' checked lookup: RefToPtr asserts for base-only
        // slots, while direct-offset references need bounds checks before lookup.
        ZGEOM* Resolve(ZREF ref)
        {
            auto* buffer = ZGeomBuffer::m_Instance;
            if (!ref || !buffer || !buffer->m_BaseGeomMemoryManager)
                return nullptr;
            auto* memory = buffer->m_BaseGeomMemoryManager;
            if (!memory->GetCapacity() || !memory->GetBufferPtr() || !memory->m_ID)
                return nullptr;
            if (ref & 0x40000000u)
            {
                const uint32_t offset = ref & 0x3FFFFFFFu;
                if (offset % sizeof(ZBaseGeom) || offset / sizeof(ZBaseGeom) >= memory->GetCapacity())
                    return nullptr;
            }
            auto* base = buffer->GeomRefToBasePtr(ref);
            return base && memory->IsAllocated(base) ? base->GetGeom() : nullptr;
        }

        void PrintCamera(ZCAMERA* camera)
        {
            ZVector4 viewport;
            camera->GetViewport(&viewport);
            ZGEOM* root = camera->GetCameraRoot();
            const MYSTR name = camera->CalcTotalName(true);
            const MYSTR rootName = root ? root->CalcTotalName(true) : MYSTR("unknown");
            printf("Camera %s %s %.1f [%.3f %.3f %.3f %.3f] Looking at %s\n",
                camera->IsActive() ? "" : "(inactive)", name.String,
                camera->GetFOV(),
                viewport.x * g_pSysInterface->m_lResolution[0],
                viewport.y * g_pSysInterface->m_lResolution[1],
                viewport.z * g_pSysInterface->m_lResolution[0],
                viewport.w * g_pSysInterface->m_lResolution[1], rootName.String);
        }

        void PrintCameras(int mode)
        {
            if (!g_pSysInterface || !g_pSysInterface->WindowFirst)
            {
                printf("Cams: no render window; initialize the renderer first\n");
                return;
            }
            ZRender* render = g_pSysInterface->WindowFirst;
            if (mode == 2)
            {
                printf("List of cameras by view index\n");
                for (int i = 0; IView* view = render->GetViewByIndex(i); ++i)
                {
                    for (int j = 0; ZCAMERA* camera = view->GetCamera(j); ++j)
                    {
                        printf("[%d, id %u] ", i, static_cast<ZRenderViewBase*>(view)->m_lViewId);
                        PrintCamera(camera);
                    }
                }
                return;
            }
            printf("List of cameras in WindowFirst\n");
            LINKSORTREFTAB* cameras = render->GetCameraList();
            if (!cameras)
                return;
            RefRun cursor{};
            cameras->RunInitNxtRef(&cursor);
            while (uint32_t* ref = cameras->RunNxtRefPtr(&cursor))
            {
                if (auto* camera = geom_cast<ZCAMERA>(Resolve(*ref)))
                    PrintCamera(camera);
                else
                    printf("Cams: registered camera ref %u no longer resolves to a camera\n", *ref);
            }
        }

        // PrintStatus was a debug-only virtual in PS2. Keep its port local rather
        // than inserting that virtual into the PC geometry vtables.
        void PrintGeomStatus(ZGEOM* geom, int indent, int mode, ZEngineDataBase* engine)
        {
            ZGROUP* group = geom_cast<ZGROUP>(geom);
            if (group && (group->GroupControl() & 0x800u))
                printf("%*sLoaded world file\n", indent, "");
            if (group && (group->GroupControl() & 2u))
                printf("%*sMaster world file\n", indent, "");
            const ZGEOMCLASSINFO* info = geom->GetOldClassInfo();
            const ZVector3& pos = geom->Pos();
            printf("%*s%s::%s [%.3f %.3f %.3f] (", indent, "",
                info ? info->ClassInfoName() : "unknown", geom->Name(), pos.x, pos.y, pos.z);
            if (group)
                printf("%s", (group->GroupControl() & ZGROUP::ZGRPCF_RESET) ? "(Reset)" : "(NoReset)");
            const uint32_t control = geom->Control();
            if (control & ZCDYNAMIC) printf("Dynamic ");
            if (control & ZCHIDDEN) printf("Hidden ");
            if (control & ZCINACTIVE) printf("Inactive ");
            if (control & ZCINVISIBLE) printf("Invisible ");
            if (control & ZCOWNERDRAW) printf("Ownerdraw ");
            if (group)
            {
                const uint32_t groupControl = group->GroupControl();
                if (groupControl & ZGROUP::ZGRPCF_LIGHT_SHINES_IN) printf("ShinesIn ");
                if (groupControl & ZGROUP::ZGRPCF_LIGHT_SHINES_OUT) printf("ShinesOut ");
                if (groupControl & ZGROUP::ZGRPCF_GROUP_CONTAINS_LIGHT) printf("ContainsLight ");
            }
            ZBaseGeom* base = geom->BaseGeom();
            if (control & ZCROOMASSIGN)
            {
                ZBaseGeomRoomList* rooms = base ? base->GetRoomList() : nullptr;
                ZROOM* room = rooms && rooms->Count() ? rooms->GetRoomNr(0) : nullptr;
                const MYSTR roomName = room ? room->CalcTotalName(true) : MYSTR("no room");
                printf("RoomAssign (%s) ", roomName.String);
            }
            printf(")\n");
            if (group)
            {
                printf("%*s{\n", indent, "");
                for (ZBaseGeom* child = group->FirstChild(); child; child = child->Next())
                {
                    if (ZGEOM* childGeom = child->GetGeom())
                        PrintGeomStatus(childGeom, indent + 4, mode, engine);
                }
                printf("%*s}\n", indent, "");
            }
            else if (mode > 0 && base && base->ListId() && engine->GetListUser())
            {
                uint32_t count = 0;
                uint32_t* nodes = engine->GetListUser()->UnfoldList(&count, base->ListId());
                if (!count)
                    printf("%*s  LL is empty!\n", indent, "");
                for (uint32_t i = 0; nodes && i < count; ++i)
                {
                    auto* node = reinterpret_cast<ZBaseGeom*>(nodes[i]);
                    if (node)
                    {
                        const MYSTR nodeName = node->CalcTotalName(true);
                        printf("%*s  LL%02u: %s\n", indent, "", i, nodeName.String);
                    }
                }
            }
        }

        void PrintGlobals(CGlobalCom* com)
        {
            if (!com)
            {
                printf("Globals: global COM is unavailable; initialize the engine first\n");
                return;
            }
            if (com->maxSize < 0 || com->memoryWritePtr < 0 || com->memoryWritePtr > com->maxSize
                || (com->memoryWritePtr && !com->memory))
            {
                printf("Globals: invalid COM buffer bounds\n");
                return;
            }
            printf("CGlobalCom::PrintStatus\n");
            if (!com->memoryWritePtr)
                printf("(Empty)\n");
            const auto* bytes = static_cast<const uint8_t*>(com->memory);
            using Entry = CGlobalCom::CGlobalComMemInfo;
            constexpr size_t headerSize = sizeof(Entry) + sizeof(ComValueInfo);
            for (size_t offset = 0; offset < static_cast<size_t>(com->memoryWritePtr);)
            {
                const size_t remaining = static_cast<size_t>(com->memoryWritePtr) - offset;
                if (remaining < sizeof(Entry) || bytes[offset + offsetof(Entry, used)] > 1)
                {
                    printf("Globals: truncated or invalid COM header at offset %zu\n", offset);
                    return;
                }
                // Entries are not necessarily aligned. Copy headers only after
                // checking their extent, rather than dereferencing typed pointers.
                Entry entry{};
                std::memcpy(&entry, bytes + offset, sizeof(entry));
                if (entry.size < headerSize + 1 || entry.size > remaining)
                {
                    printf("Globals: invalid COM entry at offset %zu\n", offset);
                    return;
                }
                ComValueInfo info{};
                std::memcpy(&info, bytes + offset + sizeof(Entry), sizeof(info));
                const size_t payloadSize = entry.size - headerSize;
                if (info.lNameLen <= 0 || static_cast<size_t>(info.lNameLen) > payloadSize
                    || info.lDataLen < 0
                    || static_cast<size_t>(info.lDataLen) > payloadSize - info.lNameLen)
                {
                    printf("Globals: invalid COM name/data bounds at offset %zu\n", offset);
                    return;
                }
                const char* name = reinterpret_cast<const char*>(bytes + offset + headerSize);
                if (name[info.lNameLen - 1] != '\0'
                    || !std::memchr(name, '\0', info.lNameLen))
                {
                    printf("Globals: unterminated COM name at offset %zu\n", offset);
                    return;
                }
                const uint8_t* data = bytes + offset + headerSize + info.lNameLen;
                offset += entry.size;
                if (!entry.used)
                    continue;
                // Do not use CComRead here: its scalar getters copy lDataLen
                // bytes into the destination and its lookup walks unchecked entries.
                if (name[0] == 'b' && info.lDataLen > 0 && info.lDataLen <= sizeof(int32_t))
                {
                    uint32_t value = 0;
                    std::memcpy(&value, data, info.lDataLen);
                    printf("  [BOOL]  %-24s = %s\n", name, value ? "true" : "false");
                }
                else if (name[0] == 'i' && info.lDataLen == sizeof(int32_t))
                {
                    int32_t value = 0;
                    std::memcpy(&value, data, sizeof(value));
                    printf("  [INT]   %-24s = %d\n", name, value);
                }
                else if (name[0] == 'f' && info.lDataLen == sizeof(float))
                {
                    float value = 0;
                    std::memcpy(&value, data, sizeof(value));
                    printf("  [FLOAT] %-24s = %.4f\n", name, value);
                }
                else if (name[0] == 's')
                {
                    if (!info.lDataLen || !std::memchr(data, '\0', info.lDataLen))
                    {
                        printf("Globals: unterminated COM string for %s\n", name);
                        return;
                    }
                    printf("  [STR]   %-24s = \"%s\"\n", name, reinterpret_cast<const char*>(data));
                }
                else
                    printf("  [RAW]   %-24s (Size: %d B)\n", name, info.lDataLen);
            }
        }

        template <typename T>
        void DumpUsedResources(const char* kind, int classInfoType)
        {
            stlp::multimap<uint32_t, const ZNonResourceClassInfo*> sorted;
            for (auto* info : T::GetFactory())
            {
                ZASSERT(info->ClassInfoType() == classInfoType);
                if (info->GetAllocatedCount())
                    sorted.insert(stlp::make_pair(info->GetAllocatedCount() * info->Size(), info));
            }
            printf("------- Dump used %s resources -------\n", kind);
            printf("NAME                        : CUR NUMBER ,   SIZE ,  DELTA , CUR ALLOC TOTAL , PEAK NUMBER , PEAK ALLOC TOTAL\n");
            for (auto it = sorted.rbegin(); it != sorted.rend(); ++it)
            {
                const ZNonResourceClassInfo* info = it->second;
                const uint32_t parentSize = info->Parent
                    ? static_cast<const ZNonResourceClassInfo*>(info->Parent)->Size() : 0;
                printf("%-28s: %10u , %6u , %6u , %15u , %11u , %16u\n",
                    info->ClassInfoName(), info->GetAllocatedCount(), info->Size(), info->Size() - parentSize,
                    info->GetAllocatedCount() * info->Size(), info->m_lAllocatedPeakCount,
                    info->m_lAllocatedPeakCount * info->Size());
            }
            printf("------- End dump used %s resources -------\n", kind);
        }
    }

    ZLoadCommand::ZLoadCommand(const char* name, const char* description)
        : ZDebugCommand(name, description)
    {
    }

    void ZLoadCommand::Execute(uint32_t, const char**)
    {
        if (Glacier::ZSysInterface::GetOption("AlwaysPack", nullptr))
        {
            printf("Bad idea to load with AlwaysPack on..\n");
            return;
        }
        // PS2 0x192594: LoadGame(unsigned) returns 1 without performing I/O.
        // PC profile loading is a separate, stateful operation, not this stub.
        printf("Load: unsupported; PS2 numbered LoadGame(0) is a no-op; PC profile saves are not used\n");
    }

    ZSaveCommand::ZSaveCommand(const char* name, const char* description)
        : ZDebugCommand(name, description)
    {
    }

    void ZSaveCommand::Execute(uint32_t, const char**)
    {
        // PS2 0x192564: SaveGame(unsigned) returns 1 without performing I/O.
        // Do not translate that inert command into an overwrite of PC profile slot 0.
        printf("Save: unsupported; PS2 numbered SaveGame(0) is a no-op; PC profile saves are not used\n");
    }

    ZShowCommand::ZShowCommand(const char* name, const char* description)
        : ZDebugCommand(name, description)
    {
    }

    void ZShowCommand::Execute(uint32_t argc, const char** argv)
    {
        if (argc > 1 && argv && argv[1])
            Glacier::g_lTimerDisplayEnabled = static_cast<uint32_t>(std::atol(argv[1]));
        printf("Usage: show_timer [0;4]\n");
        printf("Example: 'show_timer 1' Shows the global timer tree\n");
    }

    CEngineDataCommand::CEngineDataCommand(const char* name, const char* description)
        : ZDebugCommand(name, description)
    {
    }

    void CEngineDataCommand::Display(const char*, int)
    {
    }

    void CEngineDataCommand::Execute(uint32_t argc, const char** argv)
    {
        using namespace Glacier;
        if (!argc || !argv || !argv[0])
        {
            printf("EngineData: missing command name; pass the command as argv[0]\n");
            return;
        }
        const char* command = argv[0];
        const char* argument = argc > 1 ? argv[1] : nullptr;
        if (!_stricmp(command, "Cams"))
            PrintCameras(argument ? std::atoi(argument) : 0);
        else if (!_strnicmp(command, "KillScript", 10))
            printf("%s\n", argument && std::atoi(argument)
                ? "KillScript cmd not implemented yet -- smack Obi" : "Usage: KillScript int");
        else if (!_stricmp(command, "Globals"))
            PrintGlobals(ZEngineDataBase::GetGlobalCom());
        else if (!_stricmp(command, "Msg"))
            printf("PrintMsgList only works with DisablePack\n");
        else if (!_stricmp(command, "DumpTrees"))
            printf("This function is disabled!\n");
        else if (!_stricmp(command, "DumpGeomMem") || !_stricmp(command, "DumpEventMem")
            || !_stricmp(command, "dumpmemory") || !_stricmp(command, "resetmemorydump")
            || !_stricmp(command, "checkmemory"))
        {
            // These branches are intentionally empty in the PS2 debug build.
            printf("%s: unsupported; command is empty in the PS2 debug build\n", command);
        }
        else if (!_stricmp(command, "ReloadScripts") || !_stricmp(command, "ScriptStatus")
            || !_stricmp(command, "dumpframeupdate"))
            printf("%s: unsupported; registered but unhandled in the PS2 debug build\n", command);
        else if (!_stricmp(command, "DumpUsedResources"))
        {
            DumpUsedResources<ZGEOM>("geom", 0);
            DumpUsedResources<ZBaseConRout>("controller", 1);
        }
        else if (!_stricmp(command, "Dump"))
        {
            if (!argument)
                printf("Usage: Dump filename\n");
            else
                printf("Dump: unavailable; PC ZRender::Dump is a null stub\n");
        }
        else if (!_stricmp(command, "XpressQuit"))
        {
            if (!g_pSysInterface)
            {
                printf("XpressQuit: system interface is unavailable\n");
                return;
            }
            g_pSysInterface->CloseDown();
            std::exit(0);
        }
        else if (!_stricmp(command, "Dir") || !_stricmp(command, "Hira")
            || !_stricmp(command, "ZDefines") || !_stricmp(command, "Reload")
            || !_stricmp(command, "InfAmmo") || !_stricmp(command, "disableCUI")
            || !_stricmp(command, "enableCUI"))
        {
            ZEngineDataBase* engine = RequireEngineData(command);
            if (!engine)
                return;
            if (!_stricmp(command, "ZDefines"))
            {
                if (CCom* com = engine->GetSceneCom())
                    com->PrintStatus();
                else
                    printf("ZDefines: scene COM is unavailable; load a scene first\n");
            }
            else if (!_stricmp(command, "InfAmmo"))
            {
                engine->m_bInfAmmo = true;
                printf("Infinte ammo added\n");
            }
            else if (!_stricmp(command, "Reload"))
            {
                const char* sceneName = engine->GetSceneName();
                if (!engine->m_pScene || !sceneName || !*sceneName)
                    printf("Reload: no current scene; load a scene first\n");
                else
                {
                    const MYSTR sceneSnapshot(sceneName);
                    engine->LoadScene(sceneSnapshot.String);
                }
            }
            else if (!engine->m_pRoot)
                printf("%s: no scene root; load a scene first\n", command);
            else if (!_stricmp(command, "Dir") || !_stricmp(command, "Hira"))
                PrintGeomStatus(engine->m_pRoot, 0,
                    !_stricmp(command, "Dir") && argc == 2 && argument ? std::atoi(argument) : 0, engine);
            else
            {
                CCom* com = engine->GetSceneCom();
                if (!com)
                {
                    printf("%s: scene COM is unavailable; load a scene first\n", command);
                    return;
                }
                if (!engine->m_pGeomBuffer || engine->m_pGeomBuffer != ZGeomBuffer::m_Instance)
                {
                    printf("%s: current scene geometry buffer is unavailable\n", command);
                    return;
                }
                const ComValueInfo* cuiInfo = com->GetpVal("CUI", 0);
                if (!cuiInfo || cuiInfo->lDataLen != sizeof(ZREF))
                {
                    printf("%s: scene COM has no scalar CUI reference\n", command);
                    return;
                }
                const ZREF cui = CComRead(com, "CUI");
                ZGEOM* target = Resolve(cui);
                if (!target)
                {
                    printf("%s: CUI reference %u is missing, stale, or has no extra geometry\n", command, cui);
                    return;
                }
                const ZMSGID message = engine->RegisterZMsg(command, 0, __FILE__, __LINE__);
                // The reference overload resolves the target, then dispatches with
                // this/root as caller. ZGROUP hides that reference overload.
                target->SendCommandRecursive(message, nullptr, engine->m_pRoot);
            }
        }
        else
            printf("Unknown pFunction :%s, pData:%s\n", command, argument ? argument : "(none)");
    }
}
