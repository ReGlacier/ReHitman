#include <BloodMoney/Engine/ZHM3CameraPositional.h>

#include <Glacier/Animation/Model.h>

#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        // PC ctor/Deactivate sentinel for "no IK node".
        constexpr int kNodeIndexNone = 1023;

        // PC 0x5E6720: pops the top id from an externally maintained LIFO (depth <= 5).
        int PopModeId(ZHM3Camera::SCameraCutStack& stack)
        {
            ZASSERT(stack.m_nCount > 0 && stack.m_nCount <= 5);
            const int iTop = stack.m_nCount - 1;
            const int nId = stack.m_aModes[iTop];
            stack.m_nCount--;
            return nId;
        }

        // PC 0x428BB0: re-orthonormalizes the stored axes (Z = X x Y, X = Y x Z, Y = Z x X).
        void Orthonormalize(Glacier::Matrix3x3& mMat)
        {
            Glacier::vcross(mMat.data, mMat.data + 6, mMat.data + 3);
            Glacier::vnorm(mMat.data);
            Glacier::vcross(mMat.data + 6, mMat.data + 3, mMat.data);
            Glacier::vnorm(mMat.data + 6);
            Glacier::vcross(mMat.data + 3, mMat.data, mMat.data + 6);
            Glacier::vnorm(mMat.data + 3);
        }
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3CameraPositional::GetProperties() const
    {
        return Info;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC Info chain root 0x815698, including the embedded Spring and Coli object nodes.
        static Glacier::RTP::ZDataProperty<bool> UseCollision{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraPositional, m_bUseCollision)};

        static Glacier::RTP::ZDataProperty<bool> ModeFlag{
            .m_Node = {.m_Next = UseCollision, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraPositional, m_bModeFlag)};

        static Glacier::RTP::ZDataProperty<ZHM3CameraColi> Coli{
            .m_Node = {.m_Next = ModeFlag, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZHM3CameraColi,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraPositional, m_Coli)};

        static Glacier::RTP::ZDataProperty<ZHM3CameraSpring> Spring{
            .m_Node = {.m_Next = Coli, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZHM3CameraSpring,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraPositional, m_Spring)};

        static Glacier::RTP::ZDataProperty<float[3]> Pos{
            .m_Node = {.m_Next = Spring, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraPositional, m_vPos))};

        static Glacier::RTP::ZDataProperty<float[9]> Mat{
            .m_Node = {.m_Next = Pos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3CameraPositional, m_mMat))};

        static Glacier::RTP::ZDataProperty<float[3]> FocusPos{
            .m_Node = {.m_Next = Mat, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraPositional, m_vFocusPos))};

        static Glacier::RTP::ZDataProperty<float[3]> PositionPos{
            .m_Node = {.m_Next = FocusPos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraPositional, m_vPositionPos))};

        static Glacier::RTP::ZDataProperty<Glacier::ZSDOwner> NodeIndex{
            .m_Node = {.m_Next = PositionPos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZSDOwner,
            .m_Offset = reinterpret_cast<Glacier::ZSDOwner*>(CLASS_PROPERTY(ZHM3CameraPositional, m_nNodeIndex))};

        // PC exchange 0x6A3160 saves the geom ref as u32 and resolves it back through
        // ZGEOM::RefToPtr on load - the raw-pointer exchange (Data_ZGEOM_ptr) matches that.
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOM*> LookAtGeom{
            .m_Node = {.m_Next = NodeIndex, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraPositional, m_pLookAtGeom)};

        static Glacier::RTP::ZDataProperty<Glacier::ZGEOM*> Geom{
            .m_Node = {.m_Next = LookAtGeom, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraPositional, m_pGeom)};
    }

    STATIC_CLASS_VAR_IMPL(
        ZHM3CameraPositional,
        Glacier::RTP::ZPropertyInfo,
        Info,
        0x815698,
        (Glacier::RTP::ZPropertyInfo {
            .First = cProperties::Geom,
            .Super = &ZHM3CameraBase::Info,
            .Name = nullptr
        }));
#   pragma endregion

    ZHM3CameraPositional::ZHM3CameraPositional(ZHM3Camera* pMainCamera)
        : ZHM3CameraBase(pMainCamera)
        , m_pGeom(nullptr)
        , m_pLookAtGeom(nullptr)
        , m_nNodeIndex(kNodeIndexNone)
        , m_bUseCollision(true)
        , m_pModeAnimation(nullptr)
        , m_pCameraCuts(nullptr)
    {
        m_vPositionPos.Reset();
        m_vFocusPos.Reset();
    }

    void ZHM3CameraPositional::Update()
    {
        // PC slot 5 = 0x4715C0 (empty stub).
    }

    void ZHM3CameraPositional::Deactivate()
    {
        // PC 0x5E66F0: drop both geom attachments and reset the offsets.
        m_pGeom = nullptr;
        m_pLookAtGeom = nullptr;
        m_nNodeIndex = kNodeIndexNone;
        m_vPositionPos.Reset();
        m_vFocusPos.Reset();
    }

    void ZHM3CameraPositional::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
    {
        // PC 0x5E6850.
        if (m_pGeom && !m_pLookAtGeom && m_nNodeIndex == kNodeIndexNone)
        {
            // A: the camera rides the geom itself (rotation only, position = local offset).
            Glacier::mreset(mMat);
            Glacier::Vector3 vUnused;
            m_pGeom->GetRootMatPos(mMat, vUnused);

            vPos = m_vPositionPos;
            m_pGeom->GetRootPoint(vPos);
            return;
        }

        if (m_pGeom && !m_pLookAtGeom && m_nNodeIndex != kNodeIndexNone
            && m_pGeom->IsDerivedFrom<Glacier::ZIKLNKOBJ>())
        {
            // B: camera attached to an IK bone of the geom.
            auto* pIk = static_cast<Glacier::ZIKLNKOBJ*>(m_pGeom);

            if (m_pCameraCuts && m_pModeAnimation && m_pCameraCuts->m_nCount > 0)
            {
                const int iTop = m_pCameraCuts->m_nCount - 1;
                if (m_pModeAnimation->frame >= m_pCameraCuts->m_aFrames[iTop])
                    m_bModeFlag = (PopModeId(*m_pCameraCuts) == 7);
            }

            if (m_bModeFlag)
            {
                ZASSERT(pIk->m_Model != nullptr);
                ZASSERT(pIk->m_Model->m_BoneIdToIndexLookup != nullptr);
                const int nBoneId = pIk->m_Model->m_BoneIdToIndexLookup[m_nNodeIndex];

                Glacier::Matrix3x3 mNode;
                Glacier::Vector3 vNode;
                pIk->GetIKBoneMatPos(nBoneId, mNode, vNode);

                mMat = mNode;
                vPos = vNode;

                // Rebuild the look matrix from the negated node Y axis, rotated into the
                // geom root space, and re-transform the node position as a geom-local point.
                Glacier::Vector3 vDir = mMat.YAxis(); vDir = Glacier::Vector3(-vDir.x, -vDir.y, -vDir.z);
                Glacier::Matrix3x3 mLook;
                Glacier::createmat(mLook, vDir, nullptr);
                Glacier::Vector3 vUnused;
                m_pGeom->GetRootMatPos(mLook, vUnused);

                mMat = mLook;
                m_pGeom->GetRootPoint(vPos);

                m_mMat = mMat;
                m_vPos = vPos;
                return;
            }

            // Freeze on the last cached pair while the mode flag is clear.
            mMat = m_mMat;
            vPos = m_vPos;
            return;
        }

        if (m_pGeom && m_pLookAtGeom)
        {
            // D: look from the position offset to the focus offset, with collision pull-in.
            Glacier::Vector3 vFocusWorld = m_vFocusPos;
            m_pLookAtGeom->GetRootPoint(vFocusWorld);

            Glacier::Vector3 vPositionWorld = m_vPositionPos;
            m_pGeom->GetRootPoint(vPositionWorld);

            Glacier::Vector3 vDir = vFocusWorld - vPositionWorld;
            Glacier::vnorm(vDir);
            Glacier::createmat(mMat, vDir, nullptr);
            Orthonormalize(mMat);

            if (m_bUseCollision && m_Coli.CheckColi(vFocusWorld, vPositionWorld))
            {
                Glacier::Vector3 vPull = vPositionWorld - vFocusWorld;
                // PC sub_5E4270: shrink distance = m_fBestDist - m_fRayExtend (>= 0).
                Glacier::vsetlen(vPull, m_Coli.m_fBestDist - m_Coli.m_fRayExtend);
                vPositionWorld = vFocusWorld + vPull;
            }

            vPos = vPositionWorld;
            return;
        }

        if (!m_pGeom && m_pLookAtGeom)
        {
            // C: no position geom - look from the raw position offset at the focus point.
            Glacier::Vector3 vFocusWorld = m_vFocusPos;
            m_pLookAtGeom->GetRootPoint(vFocusWorld);

            Glacier::Vector3 vDir = vFocusWorld - m_vPositionPos;
            Glacier::vnorm(vDir);
            Glacier::createmat(mMat, vDir, nullptr);
            Orthonormalize(mMat);

            vPos = m_vPositionPos;
            return;
        }

        // Fallback: both offsets used raw.
        Glacier::Vector3 vDir = m_vFocusPos - m_vPositionPos;
        Glacier::vnorm(vDir);
        Glacier::createmat(mMat, vDir, nullptr);
        Orthonormalize(mMat);
        vPos = m_vPositionPos;
    }
}
