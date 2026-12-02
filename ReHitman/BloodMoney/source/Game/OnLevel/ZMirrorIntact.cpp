#include <BloodMoney/Game/OnLevel/ZMirrorIntact.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    // PC factory 0x5D3AD0; the mirror reference is property-owned.
    ZMirrorIntact::ZMirrorIntact() : m_bBroken(false), m_bHasShotActivate(false) {}
    ZMirrorIntact::~ZMirrorIntact() = default;

    const Glacier::RTP::ZPropertyInfo& ZMirrorIntact::GetProperties() const { return Info; }

    // PC 0x5D39A0 / 0x5D3A20 scan only immediate children, not descendants.
    bool ZMirrorIntact::HasShotActivate()
    {
        if (!m_rMirror)
            return false;
        auto* mirror = Glacier::ZGEOM::RefToPtr(m_rMirror);
        if (!mirror)
            return false;
        if (mirror->IsDerivedFrom<Glacier::ZGROUP>())
        {
            for (auto* child = static_cast<Glacier::ZGROUP*>(mirror)->m_pGroupFirst;
                 child; child = child->Next())
            {
                if (child->GetGeom()->FindEvent("ShotActivate"))
                    return true;
            }
            return false;
        }
        return mirror->FindEvent("ShotActivate") != nullptr;
    }

    void ZMirrorIntact::Init2()
    {
        if (HasShotActivate())
            m_bHasShotActivate = true;
    }

    // PC 0x5D3A20: suppress CheckInsideEnter after an initially intact mirror
    // loses its ShotActivate event. The broken latch is never reset here.
    void ZMirrorIntact::SendInsideMessage(Glacier::ZMSGID message)
    {
        if (message == 2085 && m_rMirror && m_bHasShotActivate)
        {
            if (m_bBroken)
                return;
            if (!HasShotActivate())
            {
                m_bBroken = true;
                return;
            }
        }
        Glacier::CCheckInside::SendInsideMessage(message);
    }

    namespace MirrorIntactProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;
        static ZDataProperty<bool> HasShotActivate{{nullptr, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZMirrorIntact, m_bHasShotActivate)};
        static ZDataProperty<bool> Broken{{HasShotActivate, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZMirrorIntact, m_bBroken)};
        static ZDataProperty<ZGEOMREF> Mirror{{Broken, nullptr, 5}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZMirrorIntact, m_rMirror))};
    }

    // PC 0x7445E0, class info 0x9AF860: size 0x54, priority 0, cases 8.
    DEFINE_ROUT_CLASS_NAMED(ZMirrorIntact, ZGEOM, MirrorIntact, 8, 0,
        0x80F5AC, MirrorIntactProperties::Mirror, Glacier::CCheckInside, nullptr);
}
