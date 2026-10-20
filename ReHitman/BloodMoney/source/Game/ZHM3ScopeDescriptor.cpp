#include <BloodMoney/Game/ZHM3ScopeDescriptor.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    // PC producer 0x64AF70 leaves the scene-authored descriptor data untouched.
    ZHM3ScopeDescriptor::ZHM3ScopeDescriptor()
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3ScopeDescriptor::GetProperties() const
    {
        return Info;
    }

    // PC 0x64ACB0; consumed by the overlay setup at 0x5DFEF0.
    void ZHM3ScopeDescriptor::GetViewRect(float* rectangle) const
    {
        rectangle[0] = m_fViewX;
        rectangle[1] = m_fViewY;
        rectangle[2] = m_fViewWidth;
        rectangle[3] = m_fViewHeight;
    }

    namespace ScopeDescriptorProperties
    {
        using namespace Glacier::RTP;
        static ZDataProperty<int> ZoomLevels{
            {nullptr, nullptr, 1}, &VirtualTables::Data_int,
            CLASS_PROPERTY(ZHM3ScopeDescriptor, m_iNumZoomLevels)};
        static ZDataProperty<bool> UseCenter{
            {ZoomLevels, nullptr, 1}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZHM3ScopeDescriptor, m_bUseCenter)};
        static ZDataProperty<float> Height{
            {UseCenter, nullptr, 1}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZHM3ScopeDescriptor, m_fViewHeight)};
        static ZDataProperty<float> Width{
            {Height, nullptr, 1}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZHM3ScopeDescriptor, m_fViewWidth)};
        static ZDataProperty<float> Y{
            {Width, nullptr, 1}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZHM3ScopeDescriptor, m_fViewY)};
        static ZDataProperty<float> X{
            {Y, nullptr, 1}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZHM3ScopeDescriptor, m_fViewX)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZHM3ScopeDescriptor, ZGEOM, ZHM3ScopeDescriptor, 32, 0,
        0x80FCB8, ScopeDescriptorProperties::X, Glacier::ZEventBase, nullptr);
}
