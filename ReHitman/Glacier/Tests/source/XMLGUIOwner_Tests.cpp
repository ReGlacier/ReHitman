// Define the serializer before TIMETYPE's conflicting class forward declaration (MSVC ABI).
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/GUI/Font/ZTTFONT.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstring>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    enum class MenuLifecycleStep { ReadXML, ResetInput, InitMenus };

    class OwnerMenuElements final : public ZMenuElements
    {
    public:
        void Init() override
        {
            ++InitCalls;
            Steps.push_back(MenuLifecycleStep::InitMenus);
        }
        void ReadXML() override
        {
            if (!AllowReadXML)
                ADD_FAILURE() << "Owner tests must not load XML";
            ++ReadXMLCalls;
            Steps.push_back(MenuLifecycleStep::ReadXML);
        }

        void WindowClosed(const char* name) override
        {
            ClosedNames.emplace_back(name ? name : "");
            CountsAtNotification.push_back(m_pXMLGUISystem->GetOpenWindowsCount());
            auto* top = m_pXMLGUISystem->GetTopWindow();
            TopClosedAtNotification.push_back(top && !top->m_bOpen);
        }

        std::vector<std::string> ClosedNames;
        std::vector<int> CountsAtNotification;
        std::vector<bool> TopClosedAtNotification;
        bool AllowReadXML = false;
        int InitCalls = 0;
        int ReadXMLCalls = 0;
        std::vector<MenuLifecycleStep> Steps;
    };

    class OwnerInput final : public ZSysInput
    {
    public:
        void ResetTables(bool clearKeys) override
        {
            EXPECT_TRUE(clearKeys);
            ++ResetCalls;
            Elements->Steps.push_back(MenuLifecycleStep::ResetInput);
        }
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }

        OwnerMenuElements* Elements = nullptr;
        int ResetCalls = 0;
    };

    // Empty resource pools avoid geometry duplication/render work during event Init.
    class OwnerInitResources final : public ZWINGROUP
    {
    public:
        using ZWINGROUP::ZWINGROUP;
        ZGEOM* FindGeom(const char*, ZBaseGeom*) override { return this; }
    };

    // Record the release target without letting the old bug create a hierarchy cycle.
    class OwnerReleasePool final : public ZWINGROUP
    {
    public:
        using ZWINGROUP::ZWINGROUP;
        void AttachGeom(ZGEOM* geom, bool calcMinMax) override
        {
            ++AttachCalls;
            Released = geom;
            CalcMinMax = calcMinMax;
        }

        int AttachCalls = 0;
        ZGEOM* Released = nullptr;
        bool CalcMinMax = false;
    };

    class OwnerInitFonts final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        ZGEOM* FindGeom(const char*, ZBaseGeom*) override { return Font; }
        ZTTFONT* Font = nullptr;
    };

    class OwnerInitWindow final : public ZWINDOW
    {
    public:
        using ZWINDOW::ZWINDOW;
        ZGEOM* FindGeom(const char*, ZBaseGeom*) override { return this; }
    };

    class OwnerGameData final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return {}; }
    };

    class OwnerSound final : public ZDllSound
    {
    public:
        bool InstallSynthesizer() override { ADD_FAILURE() << "No audio device expected"; return false; }
        void AddSourceCommand(ZSoundObject*, SStartSoundBase*) override { ADD_FAILURE(); }
        void AddListenerCommands() override { ADD_FAILURE(); }
        void FreeSynth() override {}
        bool SynthModuleReady() override { return false; }
        void Pause(bool pause, bool mute) override
        {
            ++PauseCalls;
            Paused = pause;
            Muted = mute;
        }

        void DeleteSnd(ZREF reference) override
        {
            ++ReleaseCalls;
            LastReleasedReference = reference;
            CleanupCountAtRelease = CleanupCount;
            ZDllSound::DeleteSnd(reference);
        }

        int PauseCalls = 0;
        bool Paused = false;
        bool Muted = false;
        int CleanupCount = 0;
        int CleanupCountAtRelease = -1;
        int ReleaseCalls = 0;
        ZREF LastReleasedReference = 0;
    };

    class OwnerSoundCleanup final : public SoundObject::ZUpdater
    {
    public:
        explicit OwnerSoundCleanup(int* cleanupCount) : CleanupCount(cleanupCount) {}
        ~OwnerSoundCleanup() override { ++*CleanupCount; }

    private:
        int* CleanupCount;
    };

    class OwnerWindows final : public ZWINDOWS
    {
    public:
        OwnerWindows(const char* name, ZBaseGeom* base) : ZWINDOWS(name, base)
        {
            m_pControlInFocus = nullptr;
            m_pMainCamera = nullptr;
            m_bClearScreen = true;
        }

        bool Notify(ZWM_MESSAGE, int, int, ZWINGROUP*) override { return true; }
        void SetFocusedControl(ZWINGROUP* group) override
        {
            ++FocusCalls;
            ZWINDOWS::SetFocusedControl(group);
        }
        void ForceUpdateMouse() override
        {
            ++MouseUpdates;
            ZWINDOWS::ForceUpdateMouse();
        }

        int FocusCalls = 0;
        int MouseUpdates = 0;

    };

    class OwnerView final : public IView
    {
    public:
        explicit OwnerView(ZRender* render) : Renderer(render) {}
        ZRender* Render() override { return Renderer; }
        void Init() override {}
        void End() override {}
        const uint32_t* Viewport() override { return Bounds; }
        void EnablePostfilter() override { ++Postfilters; }
        void RemoveCameras() override { Camera = nullptr; }
        void SetViewport(const uint32_t* viewport) override
        {
            ++ViewportCalls;
            std::memcpy(Bounds, viewport, sizeof(Bounds));
        }
        void SetOverrideScissor(const uint32_t*) override {}
        void AddCamera(ZCAMERA* camera) override { ++AddCalls; Camera = camera; }
        void RemoveCamera(ZCAMERA* camera) override { if (Camera == camera) Camera = nullptr; }
        ZCAMERA* GetCamera(int index) override { return index == 0 ? Camera : nullptr; }
        void CreateSurface(ZDrawSurface::TARGET) override { ADD_FAILURE() << "No GPU surface expected"; }
        void GetDrawInfo(ZOldDrawInfo*) override {}
        bool IsCameraInView(ZBaseGeom* base) override { return Camera && Camera->BaseGeom() == base; }

        ZRender* Renderer;
        ZCAMERA* Camera = nullptr;
        uint32_t Bounds[4]{};
        int ViewportCalls = 0;
        int AddCalls = 0;
        int Postfilters = 0;
    };

    class OwnerRender final : public ZRender
    {
    public:
        explicit OwnerRender(std::initializer_list<unsigned int> ids = {3u})
            : ZRender(0, nullptr),
              Views{OwnerView(this), OwnerView(this), OwnerView(this),
                    OwnerView(this), OwnerView(this), OwnerView(this)}, ExpectedIds(ids)
        {
            SetSize(1280, 720);
        }
        void Flip() override { ADD_FAILURE() << "No rendering expected"; }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void ForceAllLeave() override { ++LeaveCalls; }
        IView* CreateView(unsigned int id, ZDrawSurface::TARGET target) override
        {
            const auto index = static_cast<size_t>(CreateCalls++);
            CreatedIds.push_back(id);
            EXPECT_EQ(target, ZDrawSurface::SCREEN);
            if (index >= ExpectedIds.size() || index >= 6)
            {
                ADD_FAILURE() << "Unexpected view " << id;
                return &Views[0];
            }
            EXPECT_EQ(id, ExpectedIds[index]);
            return &Views[index];
        }

        // Keep stack views out of ZRender's owning view list (IView has no virtual destructor).
        OwnerView Views[6];
        std::vector<unsigned int> ExpectedIds;
        std::vector<unsigned int> CreatedIds;
        int CreateCalls = 0;
        int LeaveCalls = 0;
    };

    class OwnerWindow final : public IWindowInterface
    {
    public:
        OwnerWindow(ZMenuElements* elements, OwnerWindows* system)
            : IWindowInterface(elements), System(system) {}

        void OpenWindow(ZResourceManager* resources, bool push, ZWINGROUP* parent, bool focus) override
        {
            ++OpenCalls;
            Resources = resources;
            Parent = parent;
            Push = push;
            Focus = focus;
            FocusAtOpen = System->GetFocusedControl();
            if (SoundReferenceToObserve)
            {
                SoundAtOpen = g_pEngineData->SRefToPtr(SoundReferenceToObserve);
                g_pEngineData->GetSceneCom()->GetVal("TraningInfoDialog", &DialogReferenceAtOpen);
            }
            m_bOpen = true;
        }
        void CloseWindow(ZResourceManager* resources, bool pop) override
        {
            ++CloseCalls;
            Resources = resources;
            Pop = pop;
            FocusAtClose = System->GetFocusedControl();
            if (SoundReferenceToObserve)
                SoundAtClose = g_pEngineData->SRefToPtr(SoundReferenceToObserve);
            m_bOpen = false;
        }

        bool IsDialog() override { return Dialog; }
        bool IsTRC() override { return TRC; }

        bool Dialog = false;
        bool TRC = false;
        ZREF SoundReferenceToObserve = 0;
        ZSoundObject* SoundAtOpen = nullptr;
        ZSoundObject* SoundAtClose = nullptr;
        int DialogReferenceAtOpen = 0;
        OwnerWindows* System;
        ZResourceManager* Resources = nullptr;
        ZWINGROUP* Parent = nullptr;
        ZWINGROUP* FocusAtOpen = nullptr;
        ZWINGROUP* FocusAtClose = nullptr;
        int OpenCalls = 0;
        int CloseCalls = 0;
        bool Push = false;
        bool Pop = false;
        bool Focus = false;
    };

    class OwnerlessGUI final : public ZXMLGUISystem
    {
    public:
        ZWINDOWS* GetSystem() override { ++Lookups; return System; }
        ZWINDOWS* System = nullptr;
        int Lookups = 0;
    };

    class XMLGUIOwnerTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {

            PreviousGame = g_pGameData;
            PreviousInput = SysInput::instance;
            PreviousAction = Action::instance;
            PreviousActionSequence = ZActionManager::m_iSeq;
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});

            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x10000, 4096, 0x10000);
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_lResolution[0] = 1280;
            SysInterface().m_lResolution[1] = 720;
            Elements = ZUniMemory::New<OwnerMenuElements>();
            Input = ZUniMemory::New<OwnerInput>();
            Input->Elements = Elements;
            SysInput::instance = Input;
            Game = ZUniMemory::New<OwnerGameData>();
            Game->m_pMenuElements = Elements;
            g_pGameData = Game;
            Sound = ZUniMemory::New<OwnerSound>();
            SysInterface().m_pSoundDll = Sound;
            OSD = ZUniMemory::New<ZSDOwner>();
            Game->SetAudioOSDInterface(OSD);

            System = MakeGeom<OwnerWindows>("XMLGUIWindows");
            Owner = MakeGeom<ZWINDOW>("XMLGUIOwner");
            Owner->m_rWindows = System->GetRef();
            Gui = MakeEvent<ZXMLGUISystem>();
            Owner->AttachEvent(*Gui);
            Elements->m_pXMLGUISystem = Gui;
            Gui->m_bCloseSystem = false;
            for (auto& layer : Gui->m_aMenuLayer)
            {
                layer.pParent = nullptr;
                layer.pOverlayFrame = nullptr;
            }
            Gui->m_aMenuLayer[ZXMLGUISystem::EMENU].pParent = Owner;
            for (auto& index : Gui->m_aLastIndex)
                index = -1;

            ASSERT_EQ(Owner->FindEvent("ZXMLGUISystem"), Gui);
            ASSERT_EQ(&Gui->GetProperties(), &ZXMLGUISystem::Info);
            ASSERT_EQ(ZGEOM::RefToPtr(System->GetRef()), System);
            ASSERT_EQ(Gui->GetSystem(), System);
            AssertColdCaches();
        }

        void TearDown() override
        {
            if (Sound && Sound->m_ObjectManager.m_pObjects)
            {
                for (int i = 0; i < 511; ++i)
                {
                    auto* sound = &Sound->m_ObjectManager.m_pObjects[i];
                    if (sound->m_lKey)
                    {
                        Sound->RemovePlayBuffer(sound->m_lKey);
                        ZSoundObject::DestroyAndRelease(sound);
                    }
                }
            }
            for (int i = EventCount - 1; i >= 0; --i)
                ZUniMemory::Delete(Events[i]);
            // ZGUIBase has no virtual destructor; destroy the exact spy type ourselves.
            if (Elements)
                Elements->m_iNumOfGUIBaseType = 0;
            for (int i = WindowCount - 1; i >= 0; --i)
                ZUniMemory::Delete(Windows[i]);
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Actions);
            Action::instance = PreviousAction;
            ZActionManager::m_iSeq = PreviousActionSequence;
            ZUniMemory::Delete(OSD);
            ZUniMemory::Delete(Game);
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            ZUniMemory::Delete(Elements);
            SysInterface().m_pSoundDll = nullptr;
            ZUniMemory::Delete(Sound);
            g_pGameData = PreviousGame;
            EngineFixture::TearDown();

            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;

            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* MakeGeom(const char* name, ZREF reference = 0)
        {
            auto* base = znew_placement(reference
                ? EngineData().m_pGeomBuffer->AllocBaseGeomDirect(reference)
                : EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            geom->m_eStatus = ZGEOM::STATUS_New;
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
                geom->m_LightList = 0;
            }
            if constexpr (std::is_base_of_v<ZWINDOW, T>)
                geom->m_rWindows = 0;
            Geoms[GeomCount++] = geom;
            return geom;
        }

        template <typename T>
        T* MakeEvent()
        {
            auto* event = ZUniMemory::New<T>();
            event->InitBaseConRout(&ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
            Events[EventCount++] = event;
            return event;
        }

        OwnerWindow* MakeWindow(const char* name)
        {
            auto* window = ZUniMemory::New<OwnerWindow>(Elements, System);
            window->SetName(name);
            Elements->AddGUIBase(window, ZMenuElements::EWINDOW);
            Windows[WindowCount++] = window;
            return window;
        }

        ZSoundObject* MakePoolSound()
        {
            if (!Sound->m_ObjectManager.m_pObjects)
                Sound->m_ObjectManager.Initialize();
            return Sound->AllocateObject();
        }

        void ObserveSoundCleanup(ZSoundObject* sound)
        {
            auto* owner = ZUniMemory::New<SoundObject::ZControllerOwner>();
            owner->m_pPackedAudioObject = nullptr;
            owner->m_Controllers.push_back(ZUniMemory::New<OwnerSoundCleanup>(&Sound->CleanupCount));
            sound->m_pControllers->m_Controllers.push_back(owner);
        }

        void ExpectSceneSoundReference(const char* name, ZREF reference)
        {
            int storedReference = 0;
            EngineData().GetSceneCom()->GetVal(name, &storedReference);
            EXPECT_EQ(static_cast<ZREF>(storedReference), reference);
        }

        template <typename Release>
        void CheckSceneSoundRelease(const char* name, bool withGeometryCollision, Release release,
            bool geometryHasSound = true)
        {
            auto* neighbour = MakePoolSound();
            auto* otherNeighbour = MakePoolSound();
            auto* sound = MakePoolSound();
            ASSERT_NE(neighbour, nullptr);
            ASSERT_NE(otherNeighbour, nullptr);
            ASSERT_NE(sound, nullptr);
            const ZREF neighbourReference = neighbour->m_lKey;
            const ZREF otherNeighbourReference = otherNeighbour->m_lKey;
            const ZREF reference = sound->m_lKey;
            auto* pool = Sound->m_ObjectManager.m_pObjects;
            auto* controllers = sound->m_pControllers;
            ASSERT_NE(sound, pool);
            ObserveSoundCleanup(sound);
            neighbour->SetActive(true);
            sound->SetActive(true);
            const auto neighbourFlags = neighbour->m_lSoundFlags;
            const auto otherNeighbourFlags = otherNeighbour->m_lSoundFlags;

            // The first two geometry slots belong to System/Owner. Use the third
            // sound's real key to allocate a distinct geometry in the free third slot.
            auto* collision = withGeometryCollision
                ? MakeGeom<ZSNDOBJ>("UnrelatedSoundGeometry", reference) : nullptr;
            const ZREF geometrySoundReference = geometryHasSound ? neighbourReference : 0;
            uint32_t geometryControl = 0;
            if (collision)
            {
                collision->m_rZSoundRef = geometrySoundReference;
                geometryControl = collision->BaseGeom()->m_lControl;
                ASSERT_EQ(collision->GetRef(), reference);
                ASSERT_EQ(ZGEOM::RefToPtr(reference), collision);
                ASSERT_EQ(collision->GetSoundObject(), geometryHasSound ? neighbour : nullptr);
            }
            else
                ASSERT_EQ(ZGEOM::RefToPtr(reference), nullptr);
            ASSERT_EQ(EngineData().SRefToPtr(reference), sound);
            EngineData().GetSceneCom()->SetVal(name, reference, CCOM_TYPE_REF);

            release(reference);

            EXPECT_EQ(Sound->CleanupCount, 1);
            EXPECT_EQ(Sound->CleanupCountAtRelease, 1);
            EXPECT_EQ(Sound->ReleaseCalls, 1);
            EXPECT_EQ(Sound->LastReleasedReference, reference);
            EXPECT_EQ(EngineData().SRefToPtr(reference), nullptr);
            EXPECT_EQ(Sound->m_ObjectManager.GetNumAllocated(), 2);
            EXPECT_EQ(Sound->m_ObjectManager.m_pObjects, pool);
            EXPECT_EQ(Sound->SRefToPtr(neighbourReference), neighbour);
            EXPECT_EQ(Sound->SRefToPtr(otherNeighbourReference), otherNeighbour);
            EXPECT_EQ(neighbour->m_lSoundFlags, neighbourFlags);
            EXPECT_EQ(otherNeighbour->m_lSoundFlags, otherNeighbourFlags);
            EXPECT_TRUE(controllers->m_Controllers.empty());
            EXPECT_TRUE(controllers->m_RemoveThese.empty());
            ExpectSceneSoundReference(name, reference);
            if (collision)
            {
                EXPECT_EQ(ZGEOM::RefToPtr(reference), collision);
                EXPECT_EQ(collision->m_rZSoundRef, geometrySoundReference);
                EXPECT_EQ(collision->BaseGeom()->m_lControl, geometryControl);
                EXPECT_EQ(collision->m_eStatus, ZGEOM::STATUS_New);
            }

            auto* reused = MakePoolSound();
            ASSERT_EQ(reused, sound);
            EXPECT_NE(reused->m_lKey, reference);
            EXPECT_EQ(reused->m_pControllers, controllers);
            EXPECT_EQ(EngineData().SRefToPtr(reference), nullptr);
            EXPECT_EQ(Sound->m_ObjectManager.GetNumAllocated(), 3);
        }

        template <typename Operation>
        void CheckInvalidSceneSoundReference(const char* name, bool stale, Operation operation)
        {
            auto* neighbour = MakePoolSound();
            auto* otherNeighbour = MakePoolSound();
            auto* sound = MakePoolSound();
            ASSERT_NE(neighbour, nullptr);
            ASSERT_NE(otherNeighbour, nullptr);
            ASSERT_NE(sound, nullptr);
            const ZREF staleReference = sound->m_lKey;
            ZSoundObject::DestroyAndRelease(sound);
            auto* replacement = MakePoolSound();
            ASSERT_EQ(replacement, sound);
            ASSERT_NE(replacement->m_lKey, staleReference);
            const ZREF replacementReference = replacement->m_lKey;
            const ZREF reference = stale ? staleReference : 0xDEADu;
            ASSERT_EQ(EngineData().SRefToPtr(reference), nullptr);
            auto* collision = MakeGeom<ZSNDOBJ>("GeometryWithoutMatchingSound", reference);
            collision->m_rZSoundRef = neighbour->m_lKey;
            neighbour->SetActive(true);
            const auto neighbourFlags = neighbour->m_lSoundFlags;
            const auto replacementFlags = replacement->m_lSoundFlags;
            const auto geometryControl = collision->BaseGeom()->m_lControl;
            const int releasesBefore = Sound->ReleaseCalls;
            EngineData().GetSceneCom()->SetVal(name, reference, CCOM_TYPE_REF);

            operation();

            EXPECT_EQ(Sound->ReleaseCalls, releasesBefore);
            EXPECT_EQ(Sound->CleanupCount, 0);
            EXPECT_EQ(Sound->m_ObjectManager.GetNumAllocated(), 3);
            EXPECT_EQ(EngineData().SRefToPtr(reference), nullptr);
            EXPECT_EQ(EngineData().SRefToPtr(replacementReference), replacement);
            EXPECT_EQ(replacement->m_lSoundFlags, replacementFlags);
            EXPECT_EQ(neighbour->m_lSoundFlags, neighbourFlags);
            EXPECT_EQ(ZGEOM::RefToPtr(reference), collision);
            EXPECT_EQ(collision->m_rZSoundRef, neighbour->m_lKey);
            EXPECT_EQ(collision->BaseGeom()->m_lControl, geometryControl);
            EXPECT_EQ(collision->m_eStatus, ZGEOM::STATUS_New);
            ExpectSceneSoundReference(name, reference);
        }

        void CheckNestedSoundPause(ZXMLGUISystem::EMenuLayer layer)
        {
            auto* neighbour = MakePoolSound();
            auto* otherNeighbour = MakePoolSound();
            auto* ambient = MakePoolSound();
            auto* briefing = MakePoolSound();
            ASSERT_NE(neighbour, nullptr);
            ASSERT_NE(otherNeighbour, nullptr);
            ASSERT_NE(ambient, nullptr);
            ASSERT_NE(briefing, nullptr);
            const ZREF ambientReference = ambient->m_lKey;
            const ZREF briefingReference = briefing->m_lKey;
            auto* ambientGeometry = MakeGeom<ZSNDOBJ>("UnrelatedAmbientGeometry", ambientReference);
            auto* briefingGeometry = MakeGeom<ZSNDOBJ>("UnrelatedBriefingGeometry", briefingReference);
            ambientGeometry->m_rZSoundRef = neighbour->m_lKey;
            briefingGeometry->m_rZSoundRef = otherNeighbour->m_lKey;
            const auto ambientControl = ambientGeometry->BaseGeom()->m_lControl;
            const auto briefingControl = briefingGeometry->BaseGeom()->m_lControl;
            ObserveSoundCleanup(ambient);
            ObserveSoundCleanup(briefing);
            // StopAndSetMusicFlags clears this bit before the nested branch sets it again.
            ambient->SetActive(true);
            briefing->SetActive(true);
            neighbour->SetActive(false);
            otherNeighbour->SetActive(false);
            const auto ambientFlags = ambient->m_lSoundFlags;
            const auto briefingFlags = briefing->m_lSoundFlags;
            const auto neighbourFlags = neighbour->m_lSoundFlags;
            const auto otherNeighbourFlags = otherNeighbour->m_lSoundFlags;
            EngineData().GetSceneCom()->SetVal("TraningInfoAmbient", ambientReference, CCOM_TYPE_REF);
            EngineData().GetSceneCom()->SetVal("MissionBriefing", briefingReference, CCOM_TYPE_REF);
            ASSERT_EQ(ZGEOM::RefToPtr(ambientReference), ambientGeometry);
            ASSERT_EQ(ZGEOM::RefToPtr(briefingReference), briefingGeometry);
            ASSERT_EQ(EngineData().SRefToPtr(ambientReference), ambient);
            ASSERT_EQ(EngineData().SRefToPtr(briefingReference), briefing);

            auto* previous = MakeWindow("PreviousMenu");
            auto* next = MakeWindow("NestedMenu");
            previous->Dialog = next->Dialog = layer == ZXMLGUISystem::EDIALOG;
            previous->TRC = next->TRC = layer == ZXMLGUISystem::ETRC;
            previous->m_bOpen = true;
            next->m_bPauseEngine = true;
            Gui->m_apWindowStack[0] = previous;
            Gui->m_iNumOfWindows = 1;
            // Stay within an already active layer: no overlay/GPU resource initialization.
            Gui->m_eCurrentLayer = layer;
            Gui->m_aMenuLayer[layer].pParent = Owner;

            ASSERT_NO_THROW(Gui->OpenWindow("NestedMenu", true, false));

            EXPECT_EQ(Gui->GetOpenWindowsCount(), 2);
            EXPECT_EQ(Gui->GetTopWindow(), next);
            EXPECT_EQ(next->OpenCalls, 1);
            EXPECT_EQ(previous->CloseCalls, layer == ZXMLGUISystem::EDIALOG ? 0 : 1);
            EXPECT_EQ(Gui->m_eCurrentLayer, layer);
            EXPECT_TRUE(EngineData().m_bPause);
            EXPECT_EQ(Sound->PauseCalls, 1);
            EXPECT_TRUE(Sound->Paused);
            EXPECT_EQ(Sound->m_ObjectManager.GetNumAllocated(), 4);
            EXPECT_EQ(Sound->ReleaseCalls, 0);
            EXPECT_EQ(Sound->CleanupCount, 0);
            EXPECT_EQ(EngineData().SRefToPtr(ambientReference), ambient);
            EXPECT_EQ(EngineData().SRefToPtr(briefingReference), briefing);
            EXPECT_EQ(ambient->m_lSoundFlags, ambientFlags);
            EXPECT_EQ(briefing->m_lSoundFlags, briefingFlags);
            EXPECT_EQ(neighbour->m_lSoundFlags, neighbourFlags);
            EXPECT_EQ(otherNeighbour->m_lSoundFlags, otherNeighbourFlags);
            EXPECT_EQ(ZGEOM::RefToPtr(ambientReference), ambientGeometry);
            EXPECT_EQ(ZGEOM::RefToPtr(briefingReference), briefingGeometry);
            EXPECT_EQ(ambientGeometry->m_rZSoundRef, neighbour->m_lKey);
            EXPECT_EQ(briefingGeometry->m_rZSoundRef, otherNeighbour->m_lKey);
            EXPECT_EQ(ambientGeometry->BaseGeom()->m_lControl, ambientControl);
            EXPECT_EQ(briefingGeometry->BaseGeom()->m_lControl, briefingControl);
            ExpectSceneSoundReference("TraningInfoAmbient", ambientReference);
            ExpectSceneSoundReference("MissionBriefing", briefingReference);
        }

        void AssertColdCaches()
        {
            ASSERT_EQ(Owner->m_pSystem, nullptr);
            ASSERT_EQ(System->m_pSystem, nullptr);
        }

        void CheckMenuCamera(bool explicitReference)
        {
            Owner->m_rWindows = explicitReference ? System->GetRef() : 0;
            EngineData().GetSceneCom()->SetVal("rWindows", System->GetRef(), CCOM_TYPE_REF);
            auto* camera = MakeGeom<ZCAMERA>("XMLGUIMenuCam");
            EngineData().GetSceneCom()->SetVal("MenuCam", camera->GetRef(), CCOM_TYPE_REF);
            EngineData().GetSceneCom()->SetVal("MenuZWindows", System->GetRef(), CCOM_TYPE_REF);
            Gui->m_aMenuLayer[ZXMLGUISystem::EMENU].pParent = nullptr;
            ASSERT_EQ(Gui->GetSystem(), System);
            AssertColdCaches();

            const auto geomControl = camera->BaseGeom()->Control();
            ASSERT_TRUE(camera->IsActive());
            OwnerRender render;
            EXPECT_NO_THROW(Gui->SetupCameras());

            EXPECT_EQ(render.CreateCalls, 1);
            CheckView(render.Views[0], camera, 0);
            EXPECT_EQ(render.LeaveCalls, 1);
            EXPECT_FALSE(camera->IsActive());
            EXPECT_EQ(camera->BaseGeom()->Control(), geomControl);
            EXPECT_EQ(Gui->m_pMenuCam, camera);
            EXPECT_EQ(Gui->GetCurrentWindowParent(), Owner);
            EXPECT_FALSE(System->m_bClearScreen);
            EXPECT_FALSE(Gui->m_bGot3dBackground);
            EXPECT_EQ(Owner->m_rWindows, explicitReference ? System->GetRef() : 0u);
            AssertColdCaches();
        }


        void CheckView(const OwnerView& view, ZCAMERA* camera, int postfilters)
        {
            EXPECT_EQ(view.Renderer, SysInterface().WindowFirst);
            EXPECT_EQ(view.ViewportCalls, 1);
            EXPECT_EQ(view.AddCalls, 1);
            EXPECT_EQ(view.Camera, camera);
            EXPECT_EQ(view.Bounds[0], 0u);
            EXPECT_EQ(view.Bounds[1], 0u);
            EXPECT_EQ(view.Bounds[2], 1280u);
            EXPECT_EQ(view.Bounds[3], 720u);
            EXPECT_EQ(view.Postfilters, postfilters);
        }

        void CheckAllGUICameras(bool geometryActive, bool with3dBackground = false)
        {
            auto* root = MakeGeom<ZGROUP>("XMLGUICameraRoot");
            ASSERT_TRUE(root->BaseGeom()->IsDerivedFrom<ZGROUP>());
            const auto groupControl = root->m_lGroupCon;
            const char* names[]{"BackgroundCam", "MenuCam", "DialogCam", "TRCCam", "MouseCam"};
            ZCAMERA* cameras[5]{};
            uint32_t geomControls[5]{};
            for (int i = 0; i < 5; ++i)
            {
                cameras[i] = MakeGeom<ZCAMERA>(names[i]);
                cameras[i]->BaseGeom()->SetParent(root->BaseGeom());
                cameras[i]->SetCameraRoot(root->GetRef());
                // Seed loaded-scene geometry state without starting tree/render updates.
                if (geometryActive)
                    cameras[i]->BaseGeom()->m_lControl &= ~ZCINACTIVE;
                else
                    cameras[i]->BaseGeom()->m_lControl |= ZCINACTIVE;
                geomControls[i] = cameras[i]->BaseGeom()->Control();
                ASSERT_EQ(cameras[i]->BaseGeom()->ParentGroup(), root);
                ASSERT_TRUE(cameras[i]->IsActive());
                EngineData().GetSceneCom()->SetVal(names[i], cameras[i]->GetRef(), CCOM_TYPE_REF);
            }
            EngineData().GetSceneCom()->SetVal("MenuZWindows", System->GetRef(), CCOM_TYPE_REF);

            auto* gameplay = MakeGeom<ZCAMERA>("GameplayCam");
            gameplay->SetCameraRoot(root->GetRef());
            System->m_pMainCamera = gameplay;
            const auto gameplayControl = gameplay->CameraCon;
            const auto gameplayGeomControl = gameplay->BaseGeom()->Control();
            ZCAMERA* background3d = nullptr;
            if (with3dBackground)
            {
                background3d = MakeGeom<ZCAMERA>("3dBackgroundCam");
                background3d->SetCameraRoot(root->GetRef());
                EngineData().GetSceneCom()->SetVal("3dBackgroundCam", background3d->GetRef(), CCOM_TYPE_REF);
            }
            const auto backgroundControl = background3d ? background3d->CameraCon : 0;
            const auto backgroundGeomControl = background3d ? background3d->BaseGeom()->Control() : 0u;

            OwnerRender render(with3dBackground
                ? std::initializer_list<unsigned int>{1u, 2u, 3u, 177u, 178u, 179u}
                : std::initializer_list<unsigned int>{2u, 3u, 177u, 178u, 179u});
            ASSERT_NO_THROW(Gui->SetupCameras());

            EXPECT_EQ(render.CreateCalls, with3dBackground ? 6 : 5);
            EXPECT_EQ(render.CreatedIds, render.ExpectedIds);
            EXPECT_EQ(render.LeaveCalls, 5);
            EXPECT_EQ(Gui->m_pBackgroundCam, cameras[0]);
            EXPECT_EQ(Gui->m_pMenuCam, cameras[1]);
            EXPECT_EQ(Gui->m_pDialogCam, cameras[2]);
            EXPECT_EQ(Gui->m_pTRCCam, cameras[3]);
            EXPECT_EQ(Gui->m_pMouseCam, cameras[4]);
            EXPECT_EQ(root->m_lGroupCon, groupControl | 0x400u);
            EXPECT_EQ(Gui->m_bGot3dBackground, with3dBackground);
            EXPECT_FALSE(System->m_bClearScreen);
            EXPECT_EQ(Gui->GetCurrentWindowParent(), Owner);
            const int cameraControls[]{with3dBackground ? 0x208000 : 0x200000,
                                       0, 0x208000, 0x208000, 0x208000};
            for (int i = 0; i < 5; ++i)
            {
                SCOPED_TRACE(names[i]);
                EXPECT_FALSE(cameras[i]->IsActive());
                EXPECT_EQ(cameras[i]->CameraCon, cameraControls[i]);
                EXPECT_EQ(cameras[i]->BaseGeom()->Control(), geomControls[i]);
                EXPECT_EQ(cameras[i]->BaseGeom()->Active(), geometryActive);
                EXPECT_EQ(cameras[i]->GetCameraRoot(), root);
                CheckView(render.Views[i + (with3dBackground ? 1 : 0)], cameras[i], 0);
            }
            if (background3d)
            {
                CheckView(render.Views[0], background3d, 1);
                EXPECT_TRUE(background3d->IsActive());
                EXPECT_EQ(background3d->CameraCon, backgroundControl);
                EXPECT_EQ(background3d->BaseGeom()->Control(), backgroundGeomControl);
                EXPECT_EQ(background3d->GetCameraRoot(), root);
            }
            EXPECT_TRUE(gameplay->IsActive());
            EXPECT_EQ(System->m_pMainCamera, gameplay);
            EXPECT_EQ(gameplay->CameraCon, gameplayControl);
            EXPECT_EQ(gameplay->BaseGeom()->Control(), gameplayGeomControl);
            EXPECT_EQ(gameplay->GetCameraRoot(), root);
            AssertColdCaches();

            // Setup must leave the normal explicit activation path usable, not disable geometry.
            for (int i = 0; i < 5; ++i)
            {
                SCOPED_TRACE(names[i]);
                cameras[i]->ActivateCam();
                EXPECT_TRUE(cameras[i]->IsActive());
                EXPECT_EQ(cameras[i]->CameraCon, cameraControls[i] | 0x20);
                EXPECT_EQ(cameras[i]->BaseGeom()->Control(), geomControls[i]);
                CheckView(render.Views[i + (with3dBackground ? 1 : 0)], cameras[i], 0);
            }
            EXPECT_EQ(render.LeaveCalls, 10);
            EXPECT_EQ(render.CreatedIds, render.ExpectedIds);
        }

        void CheckFinalCloseResources(bool withHeader, bool popWindow, bool closeAll)
        {
            auto* resources = MakeGeom<ZWINGROUP>("Resources");
            auto* pool = MakeGeom<OwnerReleasePool>("Groups");
            auto* header = withHeader ? MakeGeom<ZWINGROUP>("Header") : nullptr;
            // Loaded resource topology: the pool is inside the permanent resource root.
            pool->BaseGeom()->SetParent(resources->BaseGeom());
            if (header)
                header->BaseGeom()->SetParent(Owner->BaseGeom());
            Gui->m_pWinGroupResources = resources;
            Gui->m_pWinGroupHeader = header;
            Gui->m_ResourceManager.m_pWinGroupGroups = pool;
            Gui->m_bCloseSystem = true;
            auto* top = MakeWindow("ESCMenu");
            top->m_bOpen = true;
            top->m_bPopOnBack = true;
            Gui->m_apWindowStack[0] = top;
            Gui->m_iNumOfWindows = 1;
            Actions = ZUniMemory::New<ZActionManager>();
            Action::instance = Actions;
            SysInterface().m_fRealTime.secs = 4096;
            EngineData().m_bPause = true;

            if (popWindow)
                Gui->PopWindow();
            else
                Gui->CloseWindow(closeAll);

            EXPECT_EQ(top->CloseCalls, 1);
            EXPECT_TRUE(top->Pop);
            EXPECT_FALSE(top->m_bOpen);
            EXPECT_EQ(Gui->m_iNumOfWindows, 0);
            EXPECT_EQ(pool->AttachCalls, withHeader ? 1 : 0);
            EXPECT_EQ(pool->Released, header);
            if (withHeader)
                EXPECT_TRUE(pool->CalcMinMax);
            EXPECT_EQ(Gui->m_pWinGroupHeader, nullptr);
            EXPECT_EQ(Gui->m_pWinGroupResources, resources);
            EXPECT_EQ(resources->BaseGeom()->ParentGroup(), nullptr);
            EXPECT_EQ(pool->BaseGeom()->ParentGroup(), resources);
            EXPECT_FALSE(EngineData().m_bPause);
            EXPECT_EQ(Actions->GetDisableInputTimes().secs, 4403);
        }

        ZActionManager* PreviousAction = nullptr;
        int32_t PreviousActionSequence = 0;
        ZActionManager* Actions = nullptr;
        ZGameData* PreviousGame = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        OwnerInput* Input = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        OwnerMenuElements* Elements = nullptr;
        OwnerGameData* Game = nullptr;
        OwnerSound* Sound = nullptr;
        ZSDOwner* OSD = nullptr;
        OwnerWindows* System = nullptr;
        ZWINDOW* Owner = nullptr;
        ZXMLGUISystem* Gui = nullptr;
        ZGEOM* Geoms[12]{};
        int GeomCount = 0;
        ZXMLGUISystem* Events[2]{};
        int EventCount = 0;
        OwnerWindow* Windows[2]{};
        int WindowCount = 0;
    };

    TEST_F(XMLGUIOwnerTest, GameDataLifecycleReadsXMLBeforeResetAndInitializesMenusLater)
    {
        Elements->AllowReadXML = true;
        Elements->m_pXMLGUISystem = nullptr;
        ZGameData& runtime = *Game;

        runtime.OnLevelChangeBegin();
        EXPECT_EQ(Elements->ReadXMLCalls, 1);
        EXPECT_EQ(Input->ResetCalls, 1);
        EXPECT_EQ(Elements->InitCalls, 0);
        EXPECT_EQ(Elements->m_pXMLGUISystem, nullptr);
        EXPECT_EQ(Elements->Steps, (std::vector<MenuLifecycleStep>{
            MenuLifecycleStep::ReadXML, MenuLifecycleStep::ResetInput}));

        runtime.Init();
        runtime.Init2();
        EXPECT_EQ(Elements->ReadXMLCalls, 1);
        EXPECT_EQ(Input->ResetCalls, 1);
        EXPECT_EQ(Elements->InitCalls, 1);
        EXPECT_EQ(Elements->Steps, (std::vector<MenuLifecycleStep>{
            MenuLifecycleStep::ReadXML, MenuLifecycleStep::ResetInput,
            MenuLifecycleStep::InitMenus}));
    }

    TEST_F(XMLGUIOwnerTest, GameDataLifecycleWithoutMenusStillResetsInput)
    {
        Game->m_pMenuElements = nullptr;
        ZGameData& runtime = *Game;
        runtime.OnLevelChangeBegin();
        runtime.Init();
        runtime.Init2();

        EXPECT_EQ(Input->ResetCalls, 1);
        EXPECT_EQ(Elements->ReadXMLCalls, 0);
        EXPECT_EQ(Elements->InitCalls, 0);
        EXPECT_EQ(Elements->Steps, (std::vector<MenuLifecycleStep>{
            MenuLifecycleStep::ResetInput}));
    }

    TEST_F(XMLGUIOwnerTest, LevelChangeBeginReadsXMLAndResetsInputForEachScene)
    {
        Elements->AllowReadXML = true;
        ZGameData& runtime = *Game;
        runtime.OnLevelChangeBegin();
        runtime.OnLevelChangeBegin();

        EXPECT_EQ(Elements->ReadXMLCalls, 2);
        EXPECT_EQ(Input->ResetCalls, 2);
        EXPECT_EQ(Elements->InitCalls, 0);
        EXPECT_EQ(Elements->Steps, (std::vector<MenuLifecycleStep>{
            MenuLifecycleStep::ReadXML, MenuLifecycleStep::ResetInput,
            MenuLifecycleStep::ReadXML, MenuLifecycleStep::ResetInput}));
    }

    TEST_F(XMLGUIOwnerTest, XMLGUIInitPublishesSystemWithoutReparsingOrInitializingMenus)
    {
        Elements->AllowReadXML = true;
        Elements->m_pXMLGUISystem = nullptr;
        ZGameData& runtime = *Game;
        runtime.OnLevelChangeBegin();

        auto* resources = MakeGeom<OwnerInitResources>("Resources");
        auto* fonts = MakeGeom<OwnerInitFonts>("Fonts");
        fonts->Font = MakeGeom<ZTTFONT>("MenuFont");
        auto* menuOwner = MakeGeom<OwnerInitWindow>("Menu");
        menuOwner->m_rWindows = System->GetRef();
        Owner->RemoveEventFromList(Gui);
        menuOwner->AttachEvent(*Gui);
        Gui->m_pWinGroupResources = resources;
        Gui->m_pGroupFonts = fonts;
        EngineData().m_bPause = true;

        ASSERT_NO_THROW(Gui->Init());
        EXPECT_EQ(Elements->m_pXMLGUISystem, Gui);
        EXPECT_FALSE(EngineData().m_bPause);
        EXPECT_EQ(Elements->ReadXMLCalls, 1);
        EXPECT_EQ(Elements->InitCalls, 0);
        EXPECT_EQ(Input->ResetCalls, 1);
        EXPECT_EQ(Elements->Steps, (std::vector<MenuLifecycleStep>{
            MenuLifecycleStep::ReadXML, MenuLifecycleStep::ResetInput}));

        runtime.Init();
        runtime.Init2();
        Gui->PostInit();
        Gui->PostInit2();
        EXPECT_EQ(Elements->ReadXMLCalls, 1);
        EXPECT_EQ(Elements->InitCalls, 1);
        EXPECT_EQ(Input->ResetCalls, 1);
        EXPECT_EQ(Elements->Steps, (std::vector<MenuLifecycleStep>{
            MenuLifecycleStep::ReadXML, MenuLifecycleStep::ResetInput,
            MenuLifecycleStep::InitMenus}));
    }

    TEST_F(XMLGUIOwnerTest, SetupCamerasUsesExplicitWindowOwnerWithColdSystemCache)
    {
        CheckMenuCamera(true);
    }

    TEST_F(XMLGUIOwnerTest, SetupCamerasUsesSceneWindowReferenceWithoutWarmingCaches)
    {
        CheckMenuCamera(false);
    }

    TEST_F(XMLGUIOwnerTest, SetupCamerasDeactivatesAllFiveWithoutDisablingGeometry)
    {
        CheckAllGUICameras(true);
    }

    TEST_F(XMLGUIOwnerTest, SetupCamerasDeactivatesAllFiveWithoutEnablingGeometry)
    {
        CheckAllGUICameras(false);
    }

    TEST_F(XMLGUIOwnerTest, SetupCamerasPreservesGameplayAnd3dBackgroundCameras)
    {
        CheckAllGUICameras(true, true);
    }

    TEST_F(XMLGUIOwnerTest, OpenWindowReplacesTopMenuWithColdSystemCache)
    {
        auto* previous = MakeWindow("PreviousMenu");
        auto* next = MakeWindow("NextMenu");
        previous->m_bOpen = true;
        next->m_bPauseEngine = true;
        Gui->m_apWindowStack[0] = previous;
        Gui->m_iNumOfWindows = 1;
        EngineData().m_bPause = false;

        ASSERT_NO_THROW(Gui->OpenWindow("NextMenu", false, false));

        EXPECT_EQ(Gui->GetOpenWindowsCount(), 1);
        EXPECT_EQ(Gui->GetTopWindow(), next);
        EXPECT_EQ(previous->CloseCalls, 1);
        EXPECT_FALSE(previous->Pop);
        EXPECT_FALSE(previous->m_bOpen);
        EXPECT_EQ(previous->FocusAtClose, Owner);
        EXPECT_EQ(next->OpenCalls, 1);
        EXPECT_TRUE(next->Push);
        EXPECT_TRUE(next->Focus);
        EXPECT_TRUE(next->m_bOpen);
        EXPECT_EQ(next->Parent, Owner);
        EXPECT_EQ(next->Resources, Gui->GetResourceManager());
        EXPECT_EQ(next->FocusAtOpen, Owner);
        EXPECT_EQ(System->GetFocusedControl(), Owner);
        EXPECT_EQ(System->FocusCalls, 1);
        EXPECT_EQ(System->MouseUpdates, 1);

        EXPECT_TRUE(EngineData().m_bPause);
        EXPECT_EQ(Sound->PauseCalls, 1);
        EXPECT_TRUE(Sound->Paused);
        EXPECT_TRUE(Sound->Muted);
        EXPECT_FALSE(Gui->m_bWindowPush);
        EXPECT_FALSE(Gui->m_bInvalidatingWindow);
        AssertColdCaches();
    }

    TEST_F(XMLGUIOwnerTest, CloseWindowRevealsPreviousMenuWithColdSceneSystemCache)
    {
        Owner->m_rWindows = 0;
        auto* previous = MakeWindow("PreviousMenu");
        auto* top = MakeWindow("TopMenu");
        previous->m_bPauseEngine = false;
        top->m_bOpen = true;
        Gui->m_apWindowStack[0] = previous;
        Gui->m_apWindowStack[1] = top;
        Gui->m_iNumOfWindows = 2;
        EngineData().m_bPause = true;
        ASSERT_EQ(Gui->GetSystem(), System);
        AssertColdCaches();

        ASSERT_NO_THROW(Gui->CloseWindow(false));

        EXPECT_EQ(Gui->GetOpenWindowsCount(), 1);
        EXPECT_EQ(Gui->GetTopWindow(), previous);
        EXPECT_EQ(top->CloseCalls, 1);
        EXPECT_TRUE(top->Pop);
        EXPECT_FALSE(top->m_bOpen);
        EXPECT_EQ(previous->OpenCalls, 1);
        EXPECT_FALSE(previous->Push);
        EXPECT_TRUE(previous->Focus);
        EXPECT_TRUE(previous->m_bOpen);
        EXPECT_EQ(previous->Parent, Owner);
        EXPECT_EQ(previous->Resources, Gui->GetResourceManager());
        EXPECT_EQ(previous->FocusAtOpen, Owner);
        EXPECT_EQ(System->GetFocusedControl(), Owner);
        EXPECT_EQ(System->FocusCalls, 1);
        EXPECT_EQ(System->MouseUpdates, 1);
        EXPECT_FALSE(EngineData().m_bPause);
        EXPECT_EQ(Sound->PauseCalls, 1);
        EXPECT_FALSE(Sound->Paused);
        EXPECT_TRUE(Sound->Muted);
        EXPECT_EQ(Gui->m_iLastFocusedElement, -1);
        EXPECT_EQ(Owner->m_rWindows, 0u);
        AssertColdCaches();
    }

    TEST_F(XMLGUIOwnerTest, CloseWindowNotifiesTopNameAfterCloseBeforePoppingStack)
    {
        auto* previous = MakeWindow("IngameMenu");
        auto* top = MakeWindow("TutorialMenu");
        previous->m_bPauseEngine = false;
        top->m_bOpen = true;
        Gui->m_apWindowStack[0] = previous;
        Gui->m_apWindowStack[1] = top;
        Gui->m_iNumOfWindows = 2;

        ASSERT_NO_THROW(Gui->CloseWindow(false));

        ASSERT_EQ(Elements->ClosedNames.size(), 1u);
        EXPECT_EQ(Elements->ClosedNames[0], "TutorialMenu");
        EXPECT_EQ(Elements->CountsAtNotification[0], 2);
        EXPECT_TRUE(Elements->TopClosedAtNotification[0]);
        EXPECT_EQ(top->CloseCalls, 1);
        EXPECT_EQ(Gui->GetOpenWindowsCount(), 1);
        EXPECT_EQ(Gui->GetTopWindow(), previous);
    }

    TEST_F(XMLGUIOwnerTest, CloseAllNotifiesBottomNameAfterTopCloseBeforeClearingStack)
    {
        auto* bottom = MakeWindow("IngameMenu");
        auto* top = MakeWindow("LoadSuccessMenu");
        top->m_bOpen = true;
        top->m_bPopOnBack = false;
        Gui->m_apWindowStack[0] = bottom;
        Gui->m_apWindowStack[1] = top;
        Gui->m_iNumOfWindows = 2;

        ASSERT_NO_THROW(Gui->CloseWindow(true));

        ASSERT_EQ(Elements->ClosedNames.size(), 1u);
        EXPECT_EQ(Elements->ClosedNames[0], "IngameMenu");
        EXPECT_EQ(Elements->CountsAtNotification[0], 2);
        EXPECT_TRUE(Elements->TopClosedAtNotification[0]);
        EXPECT_EQ(top->CloseCalls, 1);
        EXPECT_EQ(bottom->CloseCalls, 0);
        EXPECT_EQ(Gui->GetOpenWindowsCount(), 0);
    }

    TEST_F(XMLGUIOwnerTest, DeferredCloseDoesNotNotifyUntilWindowActuallyCloses)
    {
        auto* top = MakeWindow("IngameMenu");
        top->m_bOpen = true;
        Gui->m_apWindowStack[0] = top;
        Gui->m_iNumOfWindows = 1;
        Gui->m_bInsideUpdate = true;

        Gui->CloseWindow(true);

        EXPECT_TRUE(Elements->ClosedNames.empty());
        EXPECT_EQ(top->CloseCalls, 0);
        EXPECT_EQ(Gui->GetOpenWindowsCount(), 1);
        EXPECT_TRUE(Gui->m_CloseWindowParams.bCloseWindow);
        EXPECT_TRUE(Gui->m_CloseWindowParams.bCloseAll);
        Gui->m_bInsideUpdate = false;
        ASSERT_NO_THROW(Gui->CloseWindow(true));
        ASSERT_EQ(Elements->ClosedNames.size(), 1u);
        EXPECT_EQ(Elements->ClosedNames[0], "IngameMenu");
        EXPECT_EQ(Elements->CountsAtNotification[0], 1);
        EXPECT_TRUE(Elements->TopClosedAtNotification[0]);
    }

    TEST_F(XMLGUIOwnerTest, EmptyStackCloseDoesNotNotifyMenuElements)
    {
        ASSERT_NO_THROW(Gui->CloseWindow(false));
        ASSERT_NO_THROW(Gui->CloseWindow(true));
        EXPECT_TRUE(Elements->ClosedNames.empty());
    }

    TEST_F(XMLGUIOwnerTest, CloseWindowReleasesHeaderInsteadOfPermanentResourceRoot)
    {
        CheckFinalCloseResources(true, false, false);
    }

    TEST_F(XMLGUIOwnerTest, PopLastWindowWithoutHeaderPreservesPermanentResourceRoot)
    {
        CheckFinalCloseResources(false, true, false);
    }

    TEST_F(XMLGUIOwnerTest, CloseAllWindowsReleasesHeaderInsteadOfPermanentResourceRoot)
    {
        CheckFinalCloseResources(true, false, true);
    }

    TEST_F(XMLGUIOwnerTest, FinalCloseReleasesAmbientFromSoundPoolWithoutGeometry)
    {
        CheckSceneSoundRelease("TraningInfoAmbient", false, [this](ZREF)
        {
            CheckFinalCloseResources(false, false, false);
        });
    }

    TEST_F(XMLGUIOwnerTest, FinalCloseReleasesAmbientInsteadOfCollidingGeometrySound)
    {
        CheckSceneSoundRelease("TraningInfoAmbient", true, [this](ZREF)
        {
            CheckFinalCloseResources(false, false, false);
        });
    }

    TEST_F(XMLGUIOwnerTest, FinalCloseReleasesAmbientWithCollidingGeometryWithoutSound)
    {
        CheckSceneSoundRelease("TraningInfoAmbient", true, [this](ZREF)
        {
            CheckFinalCloseResources(false, false, false);
        }, false);
    }

    TEST_F(XMLGUIOwnerTest, PopLastWindowReleasesAmbientWithoutChangingNativeReference)
    {
        CheckSceneSoundRelease("TraningInfoAmbient", true, [this](ZREF)
        {
            CheckFinalCloseResources(false, true, false);
        });
    }

    TEST_F(XMLGUIOwnerTest, FinalCloseAllReleasesAmbientInsteadOfCollidingGeometrySound)
    {
        CheckSceneSoundRelease("TraningInfoAmbient", true, [this](ZREF)
        {
            CheckFinalCloseResources(false, false, true);
        });
    }

    TEST_F(XMLGUIOwnerTest, FinalCloseIgnoresStaleAmbientEvenWhenPoolSlotIsReused)
    {
        CheckInvalidSceneSoundReference("TraningInfoAmbient", true, [this]
        {
            CheckFinalCloseResources(false, false, false);
        });
    }

    TEST_F(XMLGUIOwnerTest, FinalCloseIgnoresGeometryReferenceMissingFromSoundPool)
    {
        CheckInvalidSceneSoundReference("TraningInfoAmbient", false, [this]
        {
            CheckFinalCloseResources(false, false, false);
        });
    }

    TEST_F(XMLGUIOwnerTest, OpenWindowDestroysTrainingDialogBeforeOpeningWithoutClearingCOM)
    {
        auto* next = MakeWindow("NextMenu");
        CheckSceneSoundRelease("TraningInfoDialog", false, [this, next](ZREF reference)
        {
            next->SoundReferenceToObserve = reference;
            ASSERT_NO_THROW(Gui->OpenWindow("NextMenu", true, false));
            EXPECT_EQ(next->OpenCalls, 1);
            EXPECT_EQ(next->SoundAtOpen, nullptr);
            EXPECT_EQ(static_cast<ZREF>(next->DialogReferenceAtOpen), reference);
            EXPECT_EQ(Gui->GetTopWindow(), next);
        });
    }

    TEST_F(XMLGUIOwnerTest, OpenWindowReleasesTrainingDialogInsteadOfCollidingGeometrySound)
    {
        auto* previous = MakeWindow("PreviousMenu");
        auto* next = MakeWindow("NextMenu");
        previous->m_bOpen = true;
        Gui->m_apWindowStack[0] = previous;
        Gui->m_iNumOfWindows = 1;
        CheckSceneSoundRelease("TraningInfoDialog", true, [this, previous, next](ZREF reference)
        {
            previous->SoundReferenceToObserve = reference;
            next->SoundReferenceToObserve = reference;
            ASSERT_NO_THROW(Gui->OpenWindow("NextMenu", false, false));
            EXPECT_EQ(previous->CloseCalls, 1);
            EXPECT_EQ(previous->SoundAtClose, nullptr);
            EXPECT_EQ(next->OpenCalls, 1);
            EXPECT_EQ(next->SoundAtOpen, nullptr);
            EXPECT_EQ(static_cast<ZREF>(next->DialogReferenceAtOpen), reference);
            EXPECT_EQ(Gui->GetTopWindow(), next);
        });
    }

    TEST_F(XMLGUIOwnerTest, OpenWindowIgnoresStaleTrainingDialogWithoutClearingCOM)
    {
        auto* next = MakeWindow("NextMenu");
        CheckInvalidSceneSoundReference("TraningInfoDialog", true, [this, next]
        {
            ASSERT_NO_THROW(Gui->OpenWindow("NextMenu", true, false));
            EXPECT_EQ(next->OpenCalls, 1);
            EXPECT_EQ(Gui->GetTopWindow(), next);
        });
    }

    TEST_F(XMLGUIOwnerTest, OpenWindowIgnoresTrainingDialogMissingFromSoundPool)
    {
        auto* next = MakeWindow("NextMenu");
        CheckInvalidSceneSoundReference("TraningInfoDialog", false, [this, next]
        {
            ASSERT_NO_THROW(Gui->OpenWindow("NextMenu", true, false));
            EXPECT_EQ(next->OpenCalls, 1);
            EXPECT_EQ(Gui->GetTopWindow(), next);
        });
    }

    TEST_F(XMLGUIOwnerTest, NestedSameLayerMenuPausesAmbientAndBriefingBySoundReference)
    {
        CheckNestedSoundPause(ZXMLGUISystem::EMENU);
    }

    TEST_F(XMLGUIOwnerTest, NestedDialogPausesAmbientAndBriefingInsteadOfCollidingGeometrySounds)
    {
        CheckNestedSoundPause(ZXMLGUISystem::EDIALOG);
    }

    TEST_F(XMLGUIOwnerTest, NestedTRCPausesAmbientAndBriefingBySoundReference)
    {
        CheckNestedSoundPause(ZXMLGUISystem::ETRC);
    }

    TEST_F(XMLGUIOwnerTest, SetFocusAcceptsValidOwnerWithoutWarmingCaches)
    {
        ASSERT_NO_THROW(Gui->SetFocus());
        EXPECT_EQ(System->GetFocusedControl(), Owner);
        EXPECT_EQ(System->FocusCalls, 1);
        AssertColdCaches();

        Owner->m_rWindows = 0;
        ASSERT_NO_THROW(Gui->SetFocus());
        EXPECT_EQ(System->GetFocusedControl(), Owner);
        EXPECT_EQ(System->FocusCalls, 2);
        EXPECT_EQ(Owner->m_rWindows, 0u);
        AssertColdCaches();
    }

    TEST_F(XMLGUIOwnerTest, SetFocusRejectsNullOwnerEvenWhenGetSystemSucceeds)
    {
        auto* ownerless = MakeEvent<OwnerlessGUI>();
        ownerless->System = System;
        ASSERT_EQ(ownerless->m_pBaseGeom, nullptr);
        ASSERT_EQ(ownerless->GetSystem(), System);
        ownerless->Lookups = 0;

        // Bypass CWinEvent::GetSystem's owner check: SetFocus must enforce its own PC invariant.
        try
        {
            ownerless->SetFocus();
            FAIL() << "SetFocus accepted a null owner";
        }
        catch (const std::runtime_error& error)
        {
            EXPECT_NE(std::string(error.what()).find("ZASSERT failed: m_pBaseGeom"), std::string::npos);
        }
        EXPECT_EQ(ownerless->Lookups, 1);
        EXPECT_EQ(System->FocusCalls, 0);
        EXPECT_EQ(System->GetFocusedControl(), nullptr);
        AssertColdCaches();
    }
}
