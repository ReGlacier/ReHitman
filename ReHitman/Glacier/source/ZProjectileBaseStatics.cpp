#include <Glacier/ZProjectileBase.h>

#include <Glacier/Runtime/Macro.h>


namespace Glacier
{
    // Keep these data-only definitions separate from ZProjectileBase's vtable.
    // Registrar TUs may reference the globals before the projectile implementation
    // itself is needed by the final binary.
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, uint32_t, m_rBulletMarks, 0x009A1294, 0u);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, uint32_t, m_rCrowd, 0x009A129C, 0u);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, uint32_t, m_rBloodSplatters, 0x009A1298, 0u);

    STATIC_CLASS_VAR_IMPL(ZProjectileBase, int32_t, m_MaterialProperty_SoundEnter, 0x009A1410, 0);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, int32_t, m_MaterialProperty_DebrisEnter, 0x009A1414, 0);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, int32_t, m_MaterialProperty_DebrisExit, 0x009A1418, 0);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, int32_t, m_MaterialProperty_BulletHole, 0x009A141C, 0);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, int32_t, m_MaterialProperty_BulletHoleSize, 0x009A1420, 0);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, int32_t, m_MaterialProperty_BulletHoleSizeVariation, 0x009A1424, 0);
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, int32_t, m_MaterialProperty_BloodSplatter, 0x009A1428, 0);
}
