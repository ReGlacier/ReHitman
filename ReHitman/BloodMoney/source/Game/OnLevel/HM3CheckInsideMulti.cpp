#include <BloodMoney/Game/OnLevel/HM3CheckInsideMulti.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver ActivateMessage("activate"); // PC 0x743A80
        Glacier::ZMessageResolver DeactivateMessage("deactivate"); // PC 0x743AA0

        // PC 0x5C6800 / 0x5C6830: listener receives owner then object, not pointers.
        void NotifyListener(Glacier::ZGEOM* listener, Glacier::ZMSGID message,
            Glacier::ZREF owner, Glacier::ZREF object)
        {
            Glacier::ZREF references[2]{owner, object};
            listener->SendCommand(message, references, nullptr);
        }
    }

    // PC 0x5C68F0 leaves configuration and padding to the property loader.
    HM3CheckInsideMulti::HM3CheckInsideMulti()
        : m_Objects(32, 0), m_lInsideMask(0), m_bActive(true)
    {
    }

    // PC 0x5C6C50 destroys the REFTAB before the base.
    HM3CheckInsideMulti::~HM3CheckInsideMulti() = default;

    const Glacier::RTP::ZPropertyInfo& HM3CheckInsideMulti::GetProperties() const
    {
        return Info;
    }

    // PC 0x5C6860 appends; listener and per-object notification flag are not copied.
    void HM3CheckInsideMulti::CopyData(const Glacier::ZEventBase* source)
    {
        const auto* check = static_cast<const HM3CheckInsideMulti*>(source);
        for (int index = 0; index < check->m_Objects.Count(); ++index)
            m_Objects.Add(check->m_Objects[index]);
        m_MsgEnter = check->m_MsgEnter;
        m_MsgLeave = check->m_MsgLeave;
        m_bSerializedState = check->m_bSerializedState;
        m_bActive = check->m_bActive;
        m_lInsideMask = check->m_lInsideMask;
    }

    // PC 0x5C6960: checks object centers in the owner's local space.
    void HM3CheckInsideMulti::TimeUpdate()
    {
        if (!m_bActive)
            return;
        ZASSERT(m_pBaseGeom);
        Glacier::ZREF ownerReference = m_pBaseGeom->GetRef();
        Glacier::ZMSGID lastMessage = 0;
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
            ZASSERT(m_pBaseGeom);
            const bool inside = m_pBaseGeom->CheckPointInside(center, -10.0f);
            // Native x86 SHL wraps its count even for tables longer than 32.
            const uint32_t bit = uint32_t{1} << (index & 31u);
            if (inside)
            {
                if ((m_lInsideMask & bit) == 0)
                {
                    m_lInsideMask |= bit;
                    if (m_bNotifyObjects)
                    {
                        ZASSERT(m_pBaseGeom);
                        m_pBaseGeom->SendCommand(object, m_MsgEnter, &ownerReference);
                    }
                    lastMessage = m_MsgEnter;
                    if (m_rListener)
                    {
                        const auto objectReference = object->GetRef();
                        NotifyListener(Glacier::ZGEOM::RefToPtr(m_rListener), 2097,
                            ownerReference, objectReference);
                    }
                }
            }
            else if ((m_lInsideMask & bit) != 0)
            {
                m_lInsideMask &= ~bit;
                if (m_bNotifyObjects)
                {
                    ZASSERT(m_pBaseGeom);
                    m_pBaseGeom->SendCommand(object, m_MsgLeave, &ownerReference);
                }
                lastMessage = m_MsgLeave;
                if (m_rListener)
                {
                    const auto objectReference = object->GetRef();
                    NotifyListener(Glacier::ZGEOM::RefToPtr(m_rListener), 2098,
                        ownerReference, objectReference);
                }
            }
        }
        if (lastMessage)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(m_pBaseGeom, lastMessage, &ownerReference);
        }
    }

    // PC 0x5C6B50: deactivate checks once while still active; no base fallback.
    int HM3CheckInsideMulti::Command(Glacier::ZMSGID command, Glacier::ZDATA)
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

    namespace CheckInsideMultiProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;

        static ZDataProperty<bool> Active{
            {nullptr, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(HM3CheckInsideMulti, m_bActive)};
        static ZDataProperty<int> InsideMask{
            {Active, nullptr, 2}, &VirtualTables::Data_int,
            reinterpret_cast<int*>(CLASS_PROPERTY(HM3CheckInsideMulti, m_lInsideMask))};
        static ZDataProperty<bool> NotifyObjects{
            {InsideMask, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(HM3CheckInsideMulti, m_bNotifyObjects)};
        static ZDataProperty<bool> SerializedState{
            {NotifyObjects, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(HM3CheckInsideMulti, m_bSerializedState)};
        static ZDataProperty<ZMsg> LeaveMessage{
            {SerializedState, nullptr, 1}, &VirtualTables::Data_ZMsg,
            reinterpret_cast<ZMsg*>(CLASS_PROPERTY(HM3CheckInsideMulti, m_MsgLeave))};
        static ZDataProperty<ZMsg> EnterMessage{
            {LeaveMessage, nullptr, 1}, &VirtualTables::Data_ZMsg,
            reinterpret_cast<ZMsg*>(CLASS_PROPERTY(HM3CheckInsideMulti, m_MsgEnter))};
        static ZDataProperty<ZGEOMREF> Listener{
            {EnterMessage, nullptr, 1}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(HM3CheckInsideMulti, m_rListener))};
        static ZDataProperty<REFTAB> Objects{
            {Listener, nullptr, 1}, &VirtualTables::Data_REFTAB,
            CLASS_PROPERTY(HM3CheckInsideMulti, m_Objects)};
    }

    // PC 0x743A10: class info 0x9AED20, aliases 0x743A40 / 0x743A60.
    DEFINE_ROUT_CLASS_NAMED(HM3CheckInsideMulti, ZGEOM, CheckInsideMulti, 40, 0,
        0x81341C, CheckInsideMultiProperties::Objects, Glacier::ZEventBase, nullptr);
}
