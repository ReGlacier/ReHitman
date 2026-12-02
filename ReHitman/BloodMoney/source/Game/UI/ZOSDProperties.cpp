#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace OSDProperties
    {
        using namespace Glacier;

        // All 37 PC property names are null. Offsets in the native descriptors are
        // relative to ZSerializableBase (the complete object's +4 subobject).
#define OSD_PROPERTY(Name, Previous, Type, Table, Filter, Member) \
        static RTP::ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Previous, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &RTP::VirtualTables::Table, \
            .m_Offset = CLASS_PROPERTY(ZOSD, Member)}
#define OSD_REF_PROPERTY(Name, Previous, Member) \
        static RTP::ZDataProperty<ZGEOMREF> Name{ \
            .m_Node = {.m_Next = Previous, .m_Name = nullptr, .m_Filter = 1}, \
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF, \
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZOSD, Member))}
#define OSD_COMPASS_PROPERTY(Name, Previous, Index) \
        static RTP::ZDataProperty<ZGEOMREF> Name{ \
            .m_Node = {.m_Next = Previous, .m_Name = nullptr, .m_Filter = 1}, \
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF, \
            .m_Offset = reinterpret_cast<ZGEOMREF*>(offsetof(ZOSD, m_arCompassLabels) \
                + Index * sizeof(ZREF) - RTP::SerializableSubobjectDelta<ZOSD>())}

        OSD_PROPERTY(SpriteTextures, nullptr, uint32_t[128], Data_uint_128, 1, m_aSpriteTextures);
        OSD_PROPERTY(SoundDefinition, SpriteTextures, ZSDOwner, Data_ZSDOwner, 1, m_SoundDef);
        OSD_REF_PROPERTY(ContainerMenu, SoundDefinition, m_rContainerMenu);
        OSD_REF_PROPERTY(ActionMenu, ContainerMenu, m_rActionMenu);
        OSD_REF_PROPERTY(DropDisplay, ActionMenu, m_rDropDisplay);
        OSD_REF_PROPERTY(PickupMenu, DropDisplay, m_rPickupMenu);
        OSD_REF_PROPERTY(CheatsMenu, PickupMenu, m_rCheatsMenu);
        OSD_REF_PROPERTY(MapWindow, CheatsMenu, m_rMapWindow);
        OSD_PROPERTY(DisplayedVisibility, MapWindow, float, Data_float, 2, m_fDisplayedVisibility);
        OSD_PROPERTY(TargetVisibility, DisplayedVisibility, float, Data_float, 2, m_fTargetVisibility);
        OSD_PROPERTY(DisplayedDisguise, TargetVisibility, float, Data_float, 2, m_fDisplayedDisguise);
        OSD_PROPERTY(TargetDisguise, DisplayedDisguise, float, Data_float, 2, m_fTargetDisguise);
        OSD_PROPERTY(TensionDecaying, TargetDisguise, bool, Data_bool, 2, m_bTensionDecaying);
        OSD_PROPERTY(TargetTension, TensionDecaying, float, Data_float, 2, m_fTargetTension);
        OSD_PROPERTY(DisplayedTension, TargetTension, float, Data_float, 2, m_fDisplayedTension);
        OSD_PROPERTY(DisguiseTensionCapped, DisplayedTension, bool, Data_bool, 2, m_bDisguiseTensionCapped);
        OSD_COMPASS_PROPERTY(CompassOutline3, DisguiseTensionCapped, 7);
        OSD_COMPASS_PROPERTY(CompassOutline2, CompassOutline3, 6);
        OSD_COMPASS_PROPERTY(CompassOutline1, CompassOutline2, 5);
        OSD_COMPASS_PROPERTY(CompassOutline0, CompassOutline1, 4);
        OSD_COMPASS_PROPERTY(CompassLabel3, CompassOutline0, 3);
        OSD_COMPASS_PROPERTY(CompassLabel2, CompassLabel3, 2);
        OSD_COMPASS_PROPERTY(CompassLabel1, CompassLabel2, 1);
        OSD_COMPASS_PROPERTY(CompassLabel0, CompassLabel1, 0);
        OSD_REF_PROPERTY(CompassFrame, CompassLabel0, m_rCompassFrame);
        OSD_REF_PROPERTY(HealthFrame, CompassFrame, m_rHealthFrame);
        OSD_PROPERTY(Hitpoints, HealthFrame, float, Data_float, 2, m_fCurrentHitpointsFactor);
        OSD_REF_PROPERTY(InfoDisplay, Hitpoints, m_rInfoDisplay);
        OSD_PROPERTY(WeaponSprite, InfoDisplay, int32_t, Data_int, 2, m_iWeaponSprite);
        OSD_PROPERTY(NonWeaponItemEquipped, WeaponSprite, bool, Data_bool, 2, m_bNonWeaponItemEquipped);
        OSD_REF_PROPERTY(WeaponDisplay, NonWeaponItemEquipped, m_rWeaponDisplay);
        static RTP::ZDataProperty<float[3]> WeaponSpritePosition{
            .m_Node = {.m_Next = WeaponDisplay, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZOSD, m_vWeaponSpritePosition))};
        static RTP::ZDataProperty<float[3]> WeaponDisplayPosition{
            .m_Node = {.m_Next = WeaponSpritePosition, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZOSD, m_vWeaponDisplayPosition))};
        OSD_REF_PROPERTY(UnusedSceneObject, WeaponDisplayPosition, m_rUnusedSceneObject);
        OSD_REF_PROPERTY(SubtitleOutline, UnusedSceneObject, m_rSubtitleOutline);
        OSD_REF_PROPERTY(Subtitles, SubtitleOutline, m_rSubtitles);
        OSD_PROPERTY(DrawingLocked, Subtitles, bool, Data_bool, 2, m_bDrawingLocked);

#undef OSD_COMPASS_PROPERTY
#undef OSD_REF_PROPERTY
#undef OSD_PROPERTY
    }

    const char* ZOSD::FactoryName = "ZOSD";
    STATIC_CLASS_VAR_IMPL(ZOSD, Glacier::RTP::ZPropertyInfo, Info, 0x815224,
        (Glacier::RTP::ZPropertyInfo{.First = OSDProperties::DrawingLocked,
            .Super = &Glacier::ZSTDOBJ::Info, .Name = nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZOSD, 0x9B2D34, 0x9B2D38);
    REGISTER_GLACIER_GEOM_CLASS(ZOSD, ZSTDOBJ, 0x200427u, 0x9B2D88);
}
