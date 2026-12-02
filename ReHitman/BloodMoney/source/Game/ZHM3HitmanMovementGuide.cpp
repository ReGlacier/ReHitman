#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <algorithm>
#include <cmath>

namespace Hitman
{
    using Glacier::ZVector3;

    ZHM3HitmanMovementGuide::ZHM3HitmanMovementGuide(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom), m_lGuideFlags(0)
    {
        Glacier::mreset(m_mGuide);
        // PC 0x5BFB20 does not initialize the two RTP-loaded members at 0x88/0x8C.
    }
    ZHM3HitmanMovementGuide::~ZHM3HitmanMovementGuide() = default;

    bool ZHM3HitmanMovementGuide::PostLoad(Glacier::ISerializerStream&)
    {
        Hide(true);
        return true;
    }
    const Glacier::RTP::ZPropertyInfo& ZHM3HitmanMovementGuide::GetProperties() const { return Info; }
    uint32_t ZHM3HitmanMovementGuide::GetObjectId() const { return m_Id; }
    void ZHM3HitmanMovementGuide::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZHM3HitmanMovementGuide::GetOldClassInfo() const { return m_OldClassInfo; }

    void ZHM3HitmanMovementGuide::ClassInit()
    {
        auto* root = Glacier::g_pSysInterface->m_pEngineData->m_pRoot;
        auto* list = root->FindGeom("MovementGuideList", nullptr);
        if (!list)
            list = root->CreateGeom("MovementGuideList", Glacier::ZLIST::m_TypeId, true);
        // PC 0x5BFBF0 dispatches offset 0x1DC: ZLIST::AddGeom(ZGEOM*).
        static_cast<Glacier::ZLIST*>(list)->AddGeom(this);
    }

    void ZHM3HitmanMovementGuide::ClassInit2()
    {
        Initialize();
        if (m_eGuideType == eLedge)
            InitializeMountDismountPointsLedge();
        else if (m_eGuideType == eLadder)
            m_lGuideFlags |= 0x3Cu;
        else if (m_eGuideType == eDrainPipe)
            InitializeMountDismountPointsDrainPipe();
    }

    void ZHM3HitmanMovementGuide::CopyData(const Glacier::ZGEOM* source)
    {
        const auto* guide = static_cast<const ZHM3HitmanMovementGuide*>(source);
        m_eGuideType = guide->m_eGuideType;
        for (int i = 0; i < 12; ++i)
            m_aGuideVertices[i] = guide->m_aGuideVertices[i];
        // PC 0x5BFC50 deliberately does not chain ZSTDOBJ::CopyData.
    }

    void ZHM3HitmanMovementGuide::SetupGuideMoveLimits()
    {
        m_vUsableMin = m_vGuideMin;
        m_vUsableMax = m_vGuideMax;
        switch (m_eGuideType)
        {
        case eClimbWall:
        case eLedge:
        case eLadder:
        case eDrainPipe:
            m_vUsableMin.x += 30.0f;
            m_vUsableMax.x -= 30.0f;
            m_vUsableMin.y += 30.0f;
            m_vUsableMax.y -= 190.0f;
            break;
        default:
            break;
        }
    }

    void ZHM3HitmanMovementGuide::GetRootNormal(ZVector3& normal) const
    {
        const ZVector3 a(m_aGuideVertices[0], m_aGuideVertices[1], m_aGuideVertices[2]);
        const ZVector3 b(m_aGuideVertices[3], m_aGuideVertices[4], m_aGuideVertices[5]);
        const ZVector3 c(m_aGuideVertices[6], m_aGuideVertices[7], m_aGuideVertices[8]);
        const ZVector3 ab = b - a, ac = c - a;
        Glacier::vcross(normal, ab, ac);
        Glacier::vnorm(normal);
        normal = static_cast<const ZVector3&>(normal) * -1.0f;
        GetRootVect(normal);
    }
    void ZHM3HitmanMovementGuide::WorldToGuidePos(ZVector3& point) const
    {
        point -= m_vGuideOrigin;
        Glacier::TransformLocalVector(point, m_mGuide);
    }
    void ZHM3HitmanMovementGuide::GuideToWorldPos(ZVector3& point) const
    {
        Glacier::TransformRootVector(point, m_mGuide);
        point += m_vGuideOrigin;
    }
    void ZHM3HitmanMovementGuide::GuideToWorldVect(ZVector3& vector) const
    {
        Glacier::TransformRootVector(vector, m_mGuide);
    }
    bool ZHM3HitmanMovementGuide::IsLocalGuidePosValid(const ZVector3& point, float radius) const
    {
        if (radius + point.x < m_vGuideMin.x || point.x - radius > m_vGuideMax.x)
            return false;
        const double maximumY = m_eGuideType == eClimbWall ? m_vGuideMax.y - 190.0 : m_vGuideMax.y;
        if (point.y - radius > maximumY)
            return false;
        return radius + point.y >= m_vGuideMin.y;
    }
    float ZHM3HitmanMovementGuide::GetAttachDist() const
    {
        switch (m_eGuideType)
        {
        case eClimbWall: return 31.0f;
        case eLedge:
        case eDrainPipe: return 15.0f;
        case eLadder: return 30.0f;
        default: return 0.0f;
        }
    }

    void ZHM3HitmanMovementGuide::InitializeVerticalPlane()
    {
        ZVector3 center = m_baseGeom->m_vCen;
        GetRootPoint(center);
        ZVector3 minimum, maximum;
        for (int i = 0; i < 4; ++i)
        {
            ZVector3 point(m_aGuideVertices[3 * i], m_aGuideVertices[3 * i + 1], m_aGuideVertices[3 * i + 2]);
            GetRootPoint(point);
            point -= center;
            Glacier::TransformLocalVector(point, m_mGuide);
            if (i == 0)
                minimum = maximum = point;
            else
            {
                Glacier::vmin(minimum, point);
                Glacier::vmax(maximum, point);
            }
        }
        m_vGuideSize = maximum - minimum;
        m_vGuideSize.z = 0.0f;
        m_vGuideMin = {};
        m_vGuideMax.x = m_vGuideSize.x;
        m_vGuideMax.y = m_vGuideSize.y;
        SetupGuideMoveLimits();
        Glacier::TransformRootVector(minimum, m_mGuide);
        m_vGuideOrigin = center + minimum;
    }

    void ZHM3HitmanMovementGuide::InitializeHorizontalUpperPlane()
    {
        m_vGuideSize = m_baseGeom->m_vSize;
        m_vGuideOrigin = m_baseGeom->m_vCen;
        m_vGuideOrigin.y += m_baseGeom->m_vSize.y;
        GetRootPoint(m_vGuideOrigin);
        Glacier::ZMat3x3 root;
        Glacier::mreset(root);
        m_baseGeom->GetRootMat(root);
        Glacier::createmat(m_mGuide, root.ZAxis(), nullptr);
    }

    void ZHM3HitmanMovementGuide::InitializeClimbWindowGuide()
    {
        m_vGuideOrigin = m_baseGeom->m_vCen;
        m_vGuideOrigin.y += m_baseGeom->m_vSize.y;
        GetRootPoint(m_vGuideOrigin);
        ZVector3 normal(0.0f, 0.0f, -1.0f);
        GetRootVect(normal);
        Glacier::createmat(m_mGuide, normal, nullptr);
        m_vMountPoint = static_cast<const ZVector3&>(m_baseGeom->m_vSize) * -1.0f;
        m_vMountPoint += m_baseGeom->m_vCen;
        m_vMountPoint.z -= 20.0f;
        m_vMountPoint.x += 30.0f;
        GetRootPoint(m_vMountPoint);
        m_vDismountPoint = ZVector3(m_baseGeom->m_vSize.x, -m_baseGeom->m_vSize.y, m_baseGeom->m_vSize.z);
        m_vDismountPoint += m_baseGeom->m_vCen;
        m_vDismountPoint.z += 20.0f;
        m_vDismountPoint.x -= 30.0f;
        GetRootPoint(m_vDismountPoint);
    }

    void ZHM3HitmanMovementGuide::InitializeJumpBalconyGuide()
    {
        m_vGuideOrigin = m_baseGeom->m_vCen;
        m_vGuideOrigin.y += m_baseGeom->m_vSize.y;
        GetRootPoint(m_vGuideOrigin);
        ZVector3 normal(0.0f, 0.0f, -1.0f);
        GetRootVect(normal);
        Glacier::createmat(m_mGuide, normal, nullptr);
        m_vMountPoint = ZVector3(0.0f, m_baseGeom->m_vSize.y, -m_baseGeom->m_vSize.z);
        m_vMountPoint += m_baseGeom->m_vCen;
        GetRootPoint(m_vMountPoint);
        m_vDismountPoint = ZVector3(0.0f, m_baseGeom->m_vSize.y, m_baseGeom->m_vSize.z);
        m_vDismountPoint += m_baseGeom->m_vCen;
        GetRootPoint(m_vDismountPoint);
    }

    void ZHM3HitmanMovementGuide::InitializeMountDismountPoints()
    {
        // PC 0x5C08B0 subtracts min.Y from max.X, not min.X.
        m_vMountPoint = ZVector3((m_vGuideMax.x - m_vGuideMin.y) * 0.5f, m_vGuideMin.y, 0.0f);
        GuideToWorldPos(m_vMountPoint);
        m_vDismountPoint = ZVector3((m_vGuideMax.x - m_vGuideMin.y) * 0.5f, m_vGuideMax.y, 0.0f);
        GuideToWorldPos(m_vDismountPoint);
    }

    bool ZHM3HitmanMovementGuide::CheckColi(const ZVector3& position, const ZVector3& direction)
    {
        Glacier::COLI collision;
        collision.lp = position;
        collision.ln = direction;
        collision.m_bBothSides = false;
        return Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 255, 0x200002, true, false);
    }

    void ZHM3HitmanMovementGuide::Initialize()
    {
        if (!m_baseGeom->m_lPrim)
        {
            ZVector3 minimum(9.9999997e37f), maximum(-9.9999997e37f);
            // PC bounds loop: add edi,4. These are four overlapping scalar windows.
            for (int i = 0; i < 4; ++i)
            {
                const ZVector3 point(m_aGuideVertices[i], m_aGuideVertices[i + 1], m_aGuideVertices[i + 2]);
                Glacier::vmin(minimum, point);
                Glacier::vmax(maximum, point);
            }
            const ZVector3 center = (minimum + maximum) * 0.5f;
            SetCen(center);
            const ZVector3 size = maximum - center;
            SetSize(size);
            SetRadius(static_cast<float>(std::sqrt(size.z * size.z + size.y * size.y + size.x * size.x) + 1.0));
        }
        ZVector3 normal;
        GetRootNormal(normal);
        Glacier::createmat(m_mGuide, normal, nullptr);
        m_mGuide.data[3] = 0.0f;
        m_mGuide.data[5] = 0.0f;
        Glacier::vcross(m_mGuide.ZAxis(), m_mGuide.XAxis(), m_mGuide.YAxis());
        Glacier::vnorm(m_mGuide.ZAxis());
        Glacier::vcross(m_mGuide.XAxis(), m_mGuide.YAxis(), m_mGuide.ZAxis());
        Glacier::vnorm(m_mGuide.XAxis());
        Glacier::vcross(m_mGuide.YAxis(), m_mGuide.ZAxis(), m_mGuide.XAxis());
        Glacier::vnorm(m_mGuide.YAxis());
        switch (m_eGuideType)
        {
        case eClimbBox:
        case ePassObstacle:
        case eScaleWall:
            InitializeHorizontalUpperPlane();
            break;
        case eWindow:
            InitializeHorizontalUpperPlane();
            InitializeClimbWindowGuide();
            break;
        case eLadder:
        case eDrainPipe:
            InitializeVerticalPlane();
            InitializeMountDismountPoints();
            break;
        case eJumpBalcony:
            InitializeJumpBalconyGuide();
            break;
        default:
            InitializeVerticalPlane();
            break;
        }
    }

    void ZHM3HitmanMovementGuide::InitializeMountDismountPointsLedge()
    {
        for (int side = 0; side < 2; ++side)
        {
            const float edge = side == 0 ? m_vGuideMax.x : m_vGuideMin.x;
            const float outside = side == 0 ? edge + 15.0f : edge - 15.0f;
            ZVector3 start(edge, 15.0f, 10.0f), end(outside, 15.0f, 10.0f);
            GuideToWorldPos(start);
            GuideToWorldPos(end);
            if (CheckColi(start, end - start))
                continue;
            start = end;
            end.y -= 40.0f;
            if (CheckColi(start, end - start))
                m_lGuideFlags |= side == 0 ? 2u : 1u;
            start = ZVector3(outside, 15.0f, 10.0f);
            end = ZVector3(outside, 15.0f, -25.0f);
            GuideToWorldPos(start);
            GuideToWorldPos(end);
            if (CheckColi(start, end - start))
                m_lGuideFlags |= side == 0 ? 0x100u : 0x200u;
        }
    }

    void ZHM3HitmanMovementGuide::InitializeMountDismountPointsDrainPipe()
    {
        const float middle = (m_vGuideMax.x - m_vGuideMin.x) * 0.5f;
        ZVector3 position(middle, m_vGuideMin.y + 50.0f, 25.0f);
        GuideToWorldPos(position);
        ZVector3 direction(0.0f, -100.0f, 0.0f);
        if (CheckColi(position, direction))
            m_lGuideFlags |= 0x28u;
        position = ZVector3(middle, m_vGuideMax.y - 50.0f, 25.0f);
        GuideToWorldPos(position);
        direction = ZVector3(0.0f, 100.0f, 0.0f);
        if (CheckColi(position, direction))
            return;
        position += direction;
        direction = ZVector3(0.0f, 0.0f, -50.0f);
        GuideToWorldVect(direction);
        if (CheckColi(position, direction))
            return;
        position += direction;
        direction = ZVector3(0.0f, -50.0f, 0.0f);
        if (CheckColi(position, direction))
            m_lGuideFlags |= 0x14u;
    }

    void ZHM3HitmanMovementGuide::GetNearestMountPos(ZVector3& point, bool applyDepth) const
    {
        switch (m_eGuideType)
        {
        case eClimbWall:
        case eLedge:
        case eLadder:
        case eDrainPipe:
            WorldToGuidePos(point);
            if (m_eGuideType == eLadder || m_eGuideType == eDrainPipe)
                point.x = (m_vGuideMax.x - m_vGuideMin.x) * 0.5f;
            else
                point.x = (std::max)((std::min)(point.x, m_vGuideMax.x), m_vGuideMin.x);
            point.y = m_eGuideType == eLedge ? 0.0f :
                (std::max)((std::min)(point.y, m_vGuideMax.y), m_vGuideMin.y);
            point.z = applyDepth ? GetAttachDist() : 0.0f;
            GuideToWorldPos(point);
            break;
        case eClimbBox:
        case ePassObstacle:
        case eWindow:
        case eScaleWall:
            GetLocalPoint(point);
            point -= m_baseGeom->m_vCen;
            if (std::fabs(point.x) > m_baseGeom->m_vSize.x)
                point.x = point.x < 0.0f ? -m_baseGeom->m_vSize.x : m_baseGeom->m_vSize.x;
            if (std::fabs(point.z) > m_baseGeom->m_vSize.z)
                point.z = point.z < 0.0f ? -m_baseGeom->m_vSize.z : m_baseGeom->m_vSize.z;
            if (m_eGuideType == eWindow || m_eGuideType == eScaleWall)
                point.y = m_baseGeom->m_vSize.y;
            else if (std::fabs(point.y) > m_baseGeom->m_vSize.y)
                point.y = point.y < 0.0f ? -m_baseGeom->m_vSize.y : m_baseGeom->m_vSize.y;
            point += m_baseGeom->m_vCen;
            GetRootPoint(point);
            break;
        default:
            break;
        }
    }

    namespace movementGuideProperties
    {
        static Glacier::ZEnumEntry GuideEntries[] = {
            {nullptr, ZHM3HitmanMovementGuide::eClimbWall, "eClimbWall"},
            {&GuideEntries[0], ZHM3HitmanMovementGuide::eLedge, "eLedge"},
            {&GuideEntries[1], ZHM3HitmanMovementGuide::eClimbBox, "eClimbBox"},
            {&GuideEntries[2], ZHM3HitmanMovementGuide::ePassObstacle, "ePassObstacle"},
            {&GuideEntries[3], ZHM3HitmanMovementGuide::eWindow, "eWindow"},
            {&GuideEntries[4], ZHM3HitmanMovementGuide::eScaleWall, "eScaleWall"},
            {&GuideEntries[5], ZHM3HitmanMovementGuide::eLadder, "eLadder"},
            {&GuideEntries[6], ZHM3HitmanMovementGuide::eDrainPipe, "eDrainPipe"},
            {&GuideEntries[7], ZHM3HitmanMovementGuide::eJumpBalcony, "eJumpBalcony"},
            {&GuideEntries[8], ZHM3HitmanMovementGuide::eNoGuide, "eNoGuide"},
            {&GuideEntries[9], ZHM3HitmanMovementGuide::eAnyGuide, "eAnyGuide"}};
        static Glacier::ZEnumInfo GuideInfo{&GuideEntries[10], "EHM3GuideType", 4};
        static Glacier::RTP::ZDataProperty<float[12]> Vertices{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_12,
            .m_Offset = CLASS_PROPERTY(ZHM3HitmanMovementGuide, m_aGuideVertices)};
        static Glacier::RTP::ZEnumProperty GuideType{
            .m_Node = {.m_Next = Vertices, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZHM3HitmanMovementGuide, m_eGuideType), .m_Info = &GuideInfo};
    }
    DECLARE_GEOM_CLASS_IMPL(ZHM3HitmanMovementGuide, Glacier::ZSTDOBJ, 0x9AE698,
        "ZHM3HitmanMovementGuide", 0x789C80, movementGuideProperties::GuideType,
        0x80FE24, 0x9AE648, 0x9AE64C);
}
