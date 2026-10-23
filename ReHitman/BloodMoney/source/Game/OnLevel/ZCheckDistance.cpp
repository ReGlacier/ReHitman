#include <BloodMoney/Game/OnLevel/ZCheckDistance.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver ActivateMessage("activate"); // PC 0x743B30
        Glacier::ZMessageResolver DeactivateMessage("deactivate"); // PC 0x743B50
    }

    // PC 0x5C6D80 leaves height and padding to the property loader.
    ZCheckDistance::ZCheckDistance()
        : m_Objects(32, 0), m_fRadius(1.0f), m_lInsideMask(0), m_bActive(true)
    {
    }

    // PC 0x5C7060 destroys the table before the base.
    ZCheckDistance::~ZCheckDistance() = default;

    const Glacier::RTP::ZPropertyInfo& ZCheckDistance::GetProperties() const
    {
        return Info;
    }

    // PC 0x5C6D10 appends references; it does not clear or copy base state.
    void ZCheckDistance::CopyData(const Glacier::ZEventBase* source)
    {
        const auto* check = static_cast<const ZCheckDistance*>(source);
        for (int index = 0; index < check->m_Objects.Count(); ++index)
            m_Objects.Add(check->m_Objects[index]);
        m_fRadius = check->m_fRadius;
        m_fHeight = check->m_fHeight;
        m_bActive = check->m_bActive;
        m_lInsideMask = check->m_lInsideMask;
    }

    // PC 0x5C6DF0 checks a cylinder in the owner's local space.
    void ZCheckDistance::TimeUpdate()
    {
        if (!m_bActive)
            return;
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->GetRef();

        uint32_t index = 0;
        Glacier::RefRun run;
        m_Objects.RunInitNxtRef(&run);
        for (auto reference = m_Objects.RunNxtRef(&run); run;
             reference = m_Objects.RunNxtRef(&run), ++index)
        {
            auto* object = Glacier::ZGEOM::RefToPtr(reference);
            if (!object)
                continue;

            Glacier::ZVector3 center;
            object->GetCen(center);
            object->GetRootPoint(center);
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->GetLocalPoint(center);

            // Native x87 comparisons send unordered values outside too.
            const bool inside = std::fabs(static_cast<double>(center.y)) < m_fHeight
                && std::sqrt(static_cast<double>(center.z) * center.z
                    + static_cast<double>(center.x) * center.x) < m_fRadius;
            // x86 SHL masks the shift count, including lists longer than 32.
            const uint32_t bit = uint32_t{1} << (index & 31u);
            if (inside)
            {
                if ((m_lInsideMask & bit) == 0)
                {
                    m_lInsideMask |= bit;
                    ZASSERT(m_pBaseGeom);
                    Glacier::ZREF objectRef = reference;
                    m_pBaseGeom->SendCommand(2103, &objectRef, nullptr);
                }
            }
            else if ((m_lInsideMask & bit) != 0)
            {
                m_lInsideMask &= ~bit;
                ZASSERT(m_pBaseGeom);
                Glacier::ZREF objectRef = reference;
                m_pBaseGeom->SendCommand(2104, &objectRef, nullptr);
            }
        }
    }

    // PC 0x5C6F60: deactivate performs its last check before clearing active.
    int ZCheckDistance::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        if (ActivateMessage == command)
        {
            m_bActive = true;
            TimeUpdate();
        }
        if (DeactivateMessage == command)
        {
            TimeUpdate();
            m_bActive = false;
        }
        return 0;
    }

    namespace CheckDistanceProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;

        static ZDataProperty<bool> Active{
            {nullptr, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZCheckDistance, m_bActive)};
        static ZDataProperty<int> InsideMask{
            {Active, nullptr, 2}, &VirtualTables::Data_int,
            reinterpret_cast<int*>(CLASS_PROPERTY(ZCheckDistance, m_lInsideMask))};
        static ZDataProperty<float> Height{
            {InsideMask, nullptr, 1}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZCheckDistance, m_fHeight)};
        static ZDataProperty<float> Radius{
            {Height, nullptr, 1}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZCheckDistance, m_fRadius)};
        static ZDataProperty<REFTAB> Objects{
            {Radius, nullptr, 1}, &VirtualTables::Data_REFTAB,
            CLASS_PROPERTY(ZCheckDistance, m_Objects)};
    }

    // PC 0x743AC0: class info 0x9AEDF0, size 92, priority 0, rout cases 40.
    DEFINE_ROUT_CLASS_NAMED(ZCheckDistance, ZGEOM, CheckDistance, 40, 0,
        0x815418, CheckDistanceProperties::Objects, Glacier::ZEventBase, nullptr);
}
