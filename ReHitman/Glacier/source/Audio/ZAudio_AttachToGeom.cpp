#include <Glacier/Audio/ZAudio_AttachToGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace AttachToGeomProperties
    {
        static RTP::ZDataProperty<uint> SoundIndex{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZAudio_AttachToGeom, m_lSoundIndex)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZAudio_AttachToGeom, ZGEOM, Audio_AttachToGeom, 32, 0,
        0x808414, AttachToGeomProperties::SoundIndex, ZEventBase, nullptr);

    ZAudio_AttachToGeom::ZAudio_AttachToGeom() : m_lSoundIndex(0)
    {
    }

    ZAudio_AttachToGeom::~ZAudio_AttachToGeom()
    {
        // VERIFIED WITH PC AT 0x548B40
    }

    const RTP::ZPropertyInfo& ZAudio_AttachToGeom::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x548B50
        return Info;
    }

    void ZAudio_AttachToGeom::CopyData(const ZEventBase* source)
    {
        // VERIFIED WITH PC AT 0x6AC5D0
        m_lSoundIndex = static_cast<const ZAudio_AttachToGeom*>(source)->m_lSoundIndex;
    }

    void ZAudio_AttachToGeom::Init()
    {
        // VERIFIED WITH PC AT 0x548B90
        if (!g_pSysInterface->m_pSoundDll || !m_lSoundIndex)
            return;

        auto* parent = GetGeom()->BaseGeom()->ParentGroup();
        auto* room = parent->BaseGeom()->GetOwnerRoom();
        ZMat3x3 matrix;
        matrix.Reset();
        ZVector3 position{0.0f, 0.0f, 0.0f};
        GetGeom()->GetRootMatPos(matrix, position);
        room->AddSound3d(matrix.data, position.Get(), static_cast<int>(m_lSoundIndex), 0, 0, 0);
    }
}
