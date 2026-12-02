#include <Glacier/EventBase/ZAttachGeomToBone.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace AttachBoneProperties
    {
        static ZEnumEntry Bones[] = {
            {nullptr, 0, "NA"}, {&Bones[0], 1, "GROUND"}, {&Bones[1], 2, "PELVIS"},
            {&Bones[2], 3, "SPINE"}, {&Bones[3], 4, "SPINE_1"}, {&Bones[4], 5, "SPINE_2"},
            {&Bones[5], 6, "NECK"}, {&Bones[6], 7, "HEAD"}, {&Bones[7], 8, "PONYTAIL"},
            {&Bones[8], 9, "LEFT_THIGH"}, {&Bones[9], 10, "LEFT_CALF"}, {&Bones[10], 11, "LEFT_FOOT"},
            {&Bones[11], 12, "LEFT_TOE"}, {&Bones[12], 13, "RIGHT_THIGH"}, {&Bones[13], 14, "RIGHT_CALF"},
            {&Bones[14], 15, "RIGHT_FOOT"}, {&Bones[15], 16, "RIGHT_TOE"}, {&Bones[16], 17, "LEFT_CLAVICLE"},
            {&Bones[17], 18, "LEFT_UPPER_ARM"}, {&Bones[18], 19, "LEFT_FOREARM"}, {&Bones[19], 20, "LEFT_HAND"},
            {&Bones[20], 21, "LEFT_FINGER_0"}, {&Bones[21], 22, "RIGHT_CLAVICLE"},
            {&Bones[22], 23, "RIGHT_UPPER_ARM"}, {&Bones[23], 24, "RIGHT_FOREARM"},
            {&Bones[24], 25, "RIGHT_HAND"}, {&Bones[25], 26, "RIGHT_FINGER_0"},
            {&Bones[26], 27, "RIGHT_FINGER_0_1"}, {&Bones[27], 28, "RIGHT_FINGER_0_2"},
            {&Bones[28], 29, "RIGHT_FINGER_0_3"}, {&Bones[29], 30, "RIGHT_FINGER_0_4"},
            {&Bones[30], 31, "RIGHT_HAND_ATTACHER"}, {&Bones[31], 32, "LEFT_HAND_ATTACHER"},
            {&Bones[32], 33, "FREE_ATTACHER"}
        };
        static ZEnumInfo BoneInfo{&Bones[33], "eBoneID", sizeof(uint32_t)};
        static RTP::ZDataProperty<bool> Attached{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZAttachGeomToBone, m_bAttached)};
        static RTP::ZDataProperty<bool> OwnerDraw{
            .m_Node = {.m_Next = Attached, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZAttachGeomToBone, m_bOwnerDraw)};
        static RTP::ZEnumProperty Bone{{OwnerDraw, nullptr, 1}, &RTP::VirtualTables::Enum,
            CLASS_PROPERTY(ZAttachGeomToBone, m_iBoneId), &BoneInfo};
        static RTP::ZDataProperty<ZGEOMREF> Geom{
            .m_Node = {.m_Next = Bone, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZAttachGeomToBone, m_rGeom))};
    }
    DEFINE_ROUT_CLASS_NAMED(ZAttachGeomToBone, ZGEOM, AttachGeomToBone, 32, 0,
        0x80E060, AttachBoneProperties::Geom, ZEventBase, nullptr);

    const RTP::ZPropertyInfo& ZAttachGeomToBone::GetProperties() const { return Info; }
    void ZAttachGeomToBone::Init()
    {
        if (!ZGEOM::RefToPtr(m_rGeom)) { Remove(); return; }
        m_bAttached = false;
        ZASSERT(m_pBaseGeom);
        if (!m_pBaseGeom->IsDerivedFrom<ZLNKOBJ>()) { Remove(); return; }
        m_pLinkedGeom = static_cast<ZLNKOBJ*>(m_pBaseGeom);
        ActivateFrameUpdate(false);
        m_msgAttach = g_pSysInterface->m_pEngineData->RegisterZMsg("AttachToBone", 0, __FILE__, __LINE__);
        m_msgDetach = g_pSysInterface->m_pEngineData->RegisterZMsg("DetachFromBone", 0, __FILE__, __LINE__);
    }
    void ZAttachGeomToBone::FrameUpdate()
    {
        if (m_bAttached) return;
        m_bAttached = true;
        auto* geom = ZGEOM::RefToPtr(m_rGeom);
        ZASSERT(geom);
        if (m_bOwnerDraw) geom->BaseGeom()->SetOwnerDraw(true);
        m_pLinkedGeom->AttachBaseGeomToBone(geom->BaseGeom(), m_iBoneId, nullptr, nullptr);
        DeactivateFrameUpdate();
    }
    void ZAttachGeomToBone::Attach()
    {
        if (m_bAttached || !m_pLinkedGeom) return;
        m_bAttached = true;
        auto* geom = ZGEOM::RefToPtr(m_rGeom);
        ZASSERT(geom);
        if (m_bOwnerDraw) geom->BaseGeom()->SetOwnerDraw(true);
        m_pLinkedGeom->AttachBaseGeomToBone(geom->BaseGeom(), m_iBoneId, nullptr, nullptr);
    }
    void ZAttachGeomToBone::Detach()
    {
        if (!m_bAttached || !m_pLinkedGeom) return;
        m_bAttached = false;
        auto* geom = ZGEOM::RefToPtr(m_rGeom);
        m_pLinkedGeom->DetachBaseGeomFromBone(geom->BaseGeom(), m_iBoneId);
    }
    int ZAttachGeomToBone::Command(ZMSGID command, ZDATA)
    {
        if (command == m_msgAttach) Attach();
        if (command == m_msgDetach) Detach();
        return 0;
    }
    void ZAttachGeomToBone::EditorCommand(ZMSGID, ZDATA) { ZASSERT(false); }
}
