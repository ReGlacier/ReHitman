#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>

namespace Hitman
{
    class ZHM3HitmanMovementGuide : public Glacier::ZSTDOBJ
    {
    public:
        enum EHM3GuideType : uint32_t
        {
            eClimbWall = 0,
            eLedge = 1,
            eClimbBox = 2,
            ePassObstacle = 3,
            eWindow = 4,
            eScaleWall = 5,
            eLadder = 6,
            eDrainPipe = 7,
            eJumpBalcony = 8,
            eNoGuide = 0x8000,
            eAnyGuide = 0x8001,
        };

        DECLARE_GEOM_CLASS(ZHM3HitmanMovementGuide, 0x200435u);

        ZHM3HitmanMovementGuide(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZHM3HitmanMovementGuide() override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        void CopyData(const Glacier::ZGEOM* source) override;

        // PC bodies; PS2 hyper symbols identify the anonymous nonvirtual names.
        void SetupGuideMoveLimits();
        void GetRootNormal(Glacier::ZVector3& normal) const;
        void WorldToGuidePos(Glacier::ZVector3& point) const;
        void GuideToWorldPos(Glacier::ZVector3& point) const;
        void GuideToWorldVect(Glacier::ZVector3& vector) const;
        bool IsLocalGuidePosValid(const Glacier::ZVector3& localPoint, float radius) const;
        float GetAttachDist() const;
        void InitializeVerticalPlane();
        void InitializeHorizontalUpperPlane();
        void InitializeClimbWindowGuide();
        void InitializeJumpBalconyGuide();
        void InitializeMountDismountPoints();
        void Initialize();
        void InitializeMountDismountPointsLedge();
        void InitializeMountDismountPointsDrainPipe();
        void GetNearestMountPos(Glacier::ZVector3& point, bool applyDepth) const;
        static bool CheckColi(const Glacier::ZVector3& position, const Glacier::ZVector3& direction);

        Glacier::ZMat3x3 m_mGuide;              // 0x10
        Glacier::ZVector3 m_vGuideOrigin;       // 0x34
        Glacier::ZVector3 m_vGuideSize;         // 0x40
        Glacier::ZVector2 m_vGuideMin;          // 0x4C
        Glacier::ZVector2 m_vGuideMax;          // 0x54
        Glacier::ZVector2 m_vUsableMin;         // 0x5C
        Glacier::ZVector2 m_vUsableMax;         // 0x64
        Glacier::ZVector3 m_vMountPoint;        // 0x6C
        Glacier::ZVector3 m_vDismountPoint;     // 0x78
        uint32_t m_lGuideFlags;                // 0x84
        EHM3GuideType m_eGuideType;             // 0x88, populated by RTP
        float m_aGuideVertices[12];            // 0x8C, populated by RTP
    };
    RE_VERIFY_SIZE(ZHM3HitmanMovementGuide, 0xBC);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_mGuide, 0x10);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vGuideOrigin, 0x34);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vGuideSize, 0x40);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vGuideMin, 0x4C);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vGuideMax, 0x54);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vUsableMin, 0x5C);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vUsableMax, 0x64);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vMountPoint, 0x6C);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_vDismountPoint, 0x78);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_lGuideFlags, 0x84);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_eGuideType, 0x88);
    RE_VERIFY_OFFSET(ZHM3HitmanMovementGuide, m_aGuideVertices, 0x8C);
}
