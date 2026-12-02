#include <BloodMoney/Game/Doors/ZWindowNormal.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    ZWindowNormal::ZWindowNormal()
        : m_bClosed(false)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZWindowNormal::GetProperties() const { return Info; }
    Glacier::ZGEOM& ZWindowNormal::GetBaseGeom() { ZASSERT(m_pBaseGeom); return *m_pBaseGeom; }
    void ZWindowNormal::FindRootNormal() { ZOpeningBase::FindRootNormal(); }
    void ZWindowNormal::RegisterMessages() {}

    void ZWindowNormal::Init()
    {
        ZOpeningBase::Init();
    }

    void ZWindowNormal::Init2()
    {
        ZOpeningBase::Init2();
    }

    void ZWindowNormal::PostInit2()
    {
        float attenuation = 1.0f;
        AdjustOpenness(m_bClosed ? 0.0f : 1.0f, attenuation);
    }

    int32_t ZWindowNormal::Command(Glacier::ZMSGID, Glacier::ZDATA data)
    {
        if (data)
            AdjustOpenness(*static_cast<float*>(data), 1.0f);
        return 0;
    }

    namespace cWindowProperties
    {
        static Glacier::RTP::ZDataProperty<bool> Closed{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_bClosed", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = reinterpret_cast<bool*>(0x44)};
    }

    DEFINE_ROUT_CLASS(ZWindowNormal, ZGEOM, WindowNormal, 32, 0, 0x0080BEA4, cWindowProperties::Closed, Glacier::ZEventBase);
}
