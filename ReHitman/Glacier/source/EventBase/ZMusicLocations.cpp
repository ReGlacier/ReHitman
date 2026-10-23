#include <Glacier/EventBase/ZMusicLocations.h>
#include <Glacier/Audio/ZMusicControllerBase.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    RE_VERIFY_OFFSET(ZROOM, m_lMusicId, 0x10C);

    namespace
    {
        // PC 0x4C61E0 followed by 0x547FC0: this uses the effective listener,
        // not just the player listener. Free-camera mode resolves to its room.
        bool IsListenerInsideVolume(ZGEOM* volume)
        {
            auto* sound = g_pSysInterface->GetSoundDll();
            auto* camera = sound->GetCameraListener();
            ZGEOM* listener;
            if (sound->IsListenerFreeCam(camera))
                listener = sound->GetListenerRoom();
            else
            {
                listener = sound->GetPlayerListener();
                if (!listener)
                    listener = camera;
            }
            if (!listener || !volume)
                return false;

            ZVector3 position;
            listener->GetCen(position);
            listener->GetRootPoint(position);
            volume->GetLocalPoint(position);
            return volume->CheckPointInside(position, -10.0f);
        }
    }

    // PC 0x5351F0: the music ID is supplied by RTP, not initialized here.
    ZMusicLocations::ZMusicLocations()
        : m_pVolumes(nullptr), m_bInside(false)
    {
    }

    // PC 0x5359C0 destroys only the embedded table before the base.
    ZMusicLocations::~ZMusicLocations() = default;

    const RTP::ZPropertyInfo& ZMusicLocations::GetProperties() const { return Info; }

    // PC 0x535290: rooms get a static ID; only non-room refs need frame checks.
    void ZMusicLocations::PostInit()
    {
        int volumeCount = 0;
        RefRun run;
        m_Objects.RunInitNxtRef(&run);
        for (auto ref = m_Objects.RunNxtRef(&run); run; ref = m_Objects.RunNxtRef(&run))
        {
            if (auto* object = ZGEOM::RefToPtr(ref))
            {
                if (object->IsDerivedFrom<ZROOM>())
                    static_cast<ZROOM*>(object)->m_lMusicId = m_lMusicId;
                else
                    ++volumeCount;
            }
        }
        if (!volumeCount || !g_pSysInterface->m_pSoundDll)
        {
            Remove();
            return;
        }

        m_pVolumes = ZUniMemory::New<REFTAB>(volumeCount, 0);
        m_Objects.RunInitNxtRef(&run);
        for (auto ref = m_Objects.RunNxtRef(&run); run; ref = m_Objects.RunNxtRef(&run))
        {
            if (auto* object = ZGEOM::RefToPtr(ref))
            {
                if (!object->IsDerivedFrom<ZROOM>())
                    m_pVolumes->Add(ref);
            }
        }
    }

    // PC 0x535440: unchanged-outside also stops traversal; only an exit continues.
    bool ZMusicLocations::UpdateLocation(ZGEOM* volume)
    {
        if (IsListenerInsideVolume(volume))
        {
            if (!m_bInside)
            {
                m_bInside = true;
                if (g_pSysInterface->GetSoundDll()->GetMusicController())
                    g_pSysInterface->GetSoundDll()->GetMusicController()->SetLocation(m_lMusicId, true);
            }
            return true;
        }
        if (!m_bInside)
            return true;
        m_bInside = false;
        if (g_pSysInterface->GetSoundDll()->GetMusicController())
            g_pSysInterface->GetSoundDll()->GetMusicController()->SetLocation(m_lMusicId, false);
        return false;
    }

    // PC 0x535A10; a surviving PostInit or saved-game load supplies m_pVolumes.
    void ZMusicLocations::FrameUpdate()
    {
        if (!m_pVolumes->Count())
            return;
        RefRun run;
        m_pVolumes->RunInitNxtRef(&run);
        for (auto ref = m_pVolumes->RunNxtRef(&run); run; ref = m_pVolumes->RunNxtRef(&run))
        {
            if (UpdateLocation(ZGEOM::RefToPtr(ref)))
                break;
        }
    }

    namespace MusicLocationProperties
    {
        static RTP::ZDataProperty<bool> Inside{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZMusicLocations, m_bInside)};
        static RTP::ZDataProperty<REFTAB*> Volumes{
            .m_Node = {.m_Next = Inside, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZMusicLocations, m_pVolumes)};
        static RTP::ZDataProperty<uint32_t> MusicId{
            .m_Node = {.m_Next = Volumes, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZMusicLocations, m_lMusicId)};
        static RTP::ZDataProperty<REFTAB32> Objects{
            .m_Node = {.m_Next = MusicId, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZMusicLocations, m_Objects)};
    }

    // PC 0x73E750: class info 0x99D9E4, size 0xE8, priority 0, cases 16.
    DEFINE_ROUT_CLASS_NAMED(ZMusicLocations, ZGEOM, MusicLocationDef, 16, 0,
        0x814DB0, MusicLocationProperties::Objects, ZEventBase, nullptr);
}
