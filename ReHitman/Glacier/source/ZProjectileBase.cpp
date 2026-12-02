#include <Glacier/ZProjectileBase.h>

#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZGameStats.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZBloodStains.h>
#include <Glacier/Geom/ZBulletMarks.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZProjectMarks.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cstring>


namespace Glacier
{
    // PC 0x540760 (inlined into ZProjectile::Ctor) / PS2 0x2E222C: chain to the base event, clear
    // the ammo enum and let Initialize() register the messages, allocate the COLI and cache the
    // scene refs.
    ZProjectileBase::ZProjectileBase()
        : CBaseEvent<ZGEOM>()
        , m_bOwnerIsPlayer(false)
        , m_rWeaponOwner(0)
        , m_rWeapon(0)
        , m_eAmmoMaterialEnumId(0)
        , m_pWeaponTemplate(nullptr)
        , m_lStatusFlag(0)
        , m_msgActivate(0)
        , m_msgCanPenetrate(0)
        , m_msgProjectileHit(0)
        , m_msgHitObject(0)
        , m_msgWarningMessage(0)
        , m_pColi(nullptr)
    {
        Initialize();
    }

    // PC 0x53ECD0 / PS2 0x2E275C: release the collision record, then chain to ZBaseConRout.
    ZProjectileBase::~ZProjectileBase()
    {
        ZUniMemory::Delete(m_pColi);
        m_pColi = nullptr;
    }

    const RTP::ZPropertyInfo& ZProjectileBase::GetProperties() const
    {
        return ZProjectileBase::Info;
    }

    // PC 0x53ED30: reset dispatch must reach the concrete projectile.
    void ZProjectileBase::Init()
    {
        Reset();
    }

    // PC 0x53ED00: preserve authored penetration/explosion flags.
    void ZProjectileBase::Reset()
    {
        m_rWeapon = 0;
        m_rWeaponOwner = 0;
        m_lStatusFlag &= 0xFFFFFFB1u;
    }

    // PC 0x53ED40: Activate initializes the shot before its first movement step.
    int ZProjectileBase::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgActivate)
        {
            Reset();
            SetProjectileInfo(static_cast<const CProjectileActivate*>(data));
            FrameUpdate();
        }
        return 1;
    }

    // PC 0x53F3B0.
    void ZProjectileBase::SetTarget(const float* pTarget)
    {
        ZASSERT(m_pBaseGeom);

        ZVector3 rootPoint {};
        m_pBaseGeom->GetRootPoint(rootPoint);

        ZVector3 direction {
            pTarget[0] - rootPoint.x,
            pTarget[1] - rootPoint.y,
            pTarget[2] - rootPoint.z
        };

        ZASSERT(m_pBaseGeom->m_baseGeom);
        ZGROUP* pParentGroup = m_pBaseGeom->m_baseGeom->ParentGroup();
        ZASSERT(pParentGroup);
        pParentGroup->GetLocalPoint(direction);
        vnorm(direction.Get());
        vneg(direction.Get());

        ZMat3x3 matrix;
        createmat(matrix.data, direction.Get(), nullptr);

        const ZVector3 oldRow0 { &matrix.data[0] };
        const ZVector3 oldRow1 { &matrix.data[3] };
        const ZVector3 oldRow2 { &matrix.data[6] };
        matrix.SetRow(0, oldRow1);
        matrix.SetRow(1, oldRow2);
        matrix.SetRow(2, oldRow0);

        m_pBaseGeom->SetMat(matrix);
    }

    // PC 0x53F4B0, inlined here because it is private to projectile setup.
    static void SetProjectilePrecision(ZGEOM* pProjectile, float fPrecision)
    {
        ZASSERT(pProjectile);

        ZMat3x3 matrix;
        ZVector3 position;
        pProjectile->GetMatPos(matrix, position);

        ZMat3x3 rotation;
        mreset(rotation.data);
        const ZVector3 firstAxis { &matrix.data[0] };
        mrotaxis(rotation.data, g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__) * fPrecision,
            firstAxis.x, firstAxis.y, firstAxis.z);
        mmmul(matrix.data, rotation.data);

        mreset(rotation.data);
        const ZVector3 secondAxis { &matrix.data[3] };
        mrotaxis(rotation.data, g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__) * fPrecision,
            secondAxis.x, secondAxis.y, secondAxis.z);
        mmmul(matrix.data, rotation.data);

        pProjectile->SetMat(matrix);
    }

    static ZGEOM* SelectImpactGeom(ZGEOM* pImpactTemplate, bool& bQuarterVariant)
    {
        bQuarterVariant = true;
        if (!pImpactTemplate || !pImpactTemplate->IsDerivedFrom<ZGROUP>())
            return pImpactTemplate;

        ZGROUP* pGroup = static_cast<ZGROUP*>(pImpactTemplate);
        if (!pGroup->m_pGroupFirst || !pGroup->m_NrAttachGeom)
            return nullptr;

        const uint32_t lRandom = static_cast<uint32_t>(g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__));
        uint32_t lIndex = static_cast<uint32_t>(
            static_cast<float>(lRandom) * static_cast<float>(pGroup->m_NrAttachGeom) * (1.0f / 32768.0f));
        if (lIndex >= pGroup->m_NrAttachGeom)
            lIndex = pGroup->m_NrAttachGeom - 1;

        bQuarterVariant = (lIndex & 3u) == 0;
        ZBaseGeom* pChild = pGroup->m_pGroupFirst;
        while (pChild && lIndex--)
            pChild = pChild->Next();

        return pChild ? pChild->GetGeom() : nullptr;
    }

    static ZREF GetSceneProperty(BS_Runtime::ZMaterialDescriptionDB& materialDb, int32_t lMaterialId,
        int32_t lPropertyId, int32_t lEnumId)
    {
        if (!lMaterialId)
            return 0;

        return *materialDb.GetProperty<ZREF>(BS_Runtime::PT_ResID_Scene, lMaterialId, lPropertyId, lEnumId);
    }

    static ZREF GetSceneProperty(BS_Runtime::ZMaterialDescriptionDB& materialDb, int32_t lMaterialId,
        int32_t lPropertyId)
    {
        if (!lMaterialId)
            return 0;

        return *materialDb.GetProperty<ZREF>(BS_Runtime::PT_ResID_Scene, lMaterialId, lPropertyId);
    }

    static float GetFloatProperty(BS_Runtime::ZMaterialDescriptionDB& materialDb, int32_t lMaterialId,
        int32_t lPropertyId, int32_t lEnumId)
    {
        if (!lMaterialId)
            return 0.0f;

        return *materialDb.GetProperty<float>(BS_Runtime::PT_Float, lMaterialId, lPropertyId, lEnumId);
    }

    static bool AddProjectedMark(ZProjectMarks* pMarks, const COLI& coli, uint32_t lSourcePrim,
        float fSize, float fRotation = 0.0f)
    {
        if (!pMarks || !lSourcePrim)
            return false;

        IDraw* pDraw = IDraw::Instance();
        if (!pDraw)
            return false;

        return pDraw->AddMark(coli.cp.Get(), coli.ln.Get(), pMarks->m_lArrayIndex, lSourcePrim,
            fSize, fSize, nullptr, pMarks->m_bStoreUV, fRotation) != 0;
    }

    static bool ProjectBloodMark(ZBloodStains* pBloodStains, const ZVector3& vPosition,
        const ZVector3& vDirection, uint32_t lSourcePrim, float fSize)
    {
        COLI coli;
        coli.lp = vPosition;
        coli.ln = vDirection;
        coli.m_bBothSides = true;

        if (!ZROOT->ChkLineColi(&coli, GT_StdObjs, 3, -1, true, false))
            return false;

        return AddProjectedMark(pBloodStains, coli, lSourcePrim, fSize);
    }

    static void SwapImpactMatrixAxes(ZMat3x3& matrix)
    {
        const ZVector3 firstAxis { &matrix.data[0] };
        matrix.SetRow(0, ZVector3 { &matrix.data[3] });
        matrix.SetRow(1, firstAxis);
        vneg(matrix.data);
    }

    // PC 0x53FB80.
    void ZProjectileBase::SetProjectileInfo(const CProjectileActivate* pInfo)
    {
        ZASSERT(pInfo);

        m_rWeapon = pInfo->m_rWeapon;
        m_rWeaponOwner = pInfo->m_rOwner;

        ZGEOM* pOwner = ZGEOM::RefToPtr(m_rWeaponOwner);
        m_bOwnerIsPlayer = pOwner && pOwner->IsDerivedFrom<ZPlayer>();

        if (pInfo->m_bExplodeOnImpact)
            m_lStatusFlag |= 0x20u;
        else
            m_lStatusFlag &= ~0x20u;

        if (pInfo->m_vTarget.x != 0.0f || pInfo->m_vTarget.y != 0.0f || pInfo->m_vTarget.z != 0.0f)
            SetTarget(pInfo->m_vTarget.Get());

        SetProjectilePrecision(m_pBaseGeom, pInfo->m_fPrecision);
        m_eAmmoMaterialEnumId = pInfo->m_eAmmoMaterialEnumId;
        m_pWeaponTemplate = pInfo->m_pWeaponTemplate;

        if (pInfo->m_bCanPenetrate)
            m_lStatusFlag |= 1u;
        else
            m_lStatusFlag &= ~1u;

        g_pGameData->GetStats().IncreaseCurrentShotCount();
    }

    // PC 0x53FF10.
    void ZProjectileBase::ShotImpact(COLI* pColi)
    {
        ZASSERT(pColi);
        g_pGameData->GetStats().DecreaseCurrentShotCount();

        const int32_t lMaterialId = pColi->m_iColiMaterialDescId
            ? static_cast<int32_t>(pColi->m_iColiMaterialDescId)
            : 1;
        const int32_t lAmmoMaterialId = static_cast<int32_t>(m_eAmmoMaterialEnumId);

        ZGEOM* pHitGeom = ZGEOM::RefToPtr(pColi->ColiRef);
        if (!pHitGeom)
            return;

        ZROOM* pOwnerRoom = pHitGeom->BaseGeom()->GetOwnerRoom();
        ZASSERT(pOwnerRoom);

        BS_Runtime::ZMaterialDescriptionDB& materialDb = BS_Runtime::ZMaterialDescriptionDB::Instance();
        ZItemWeapon* pWeapon = nullptr;
        ZItemTemplateAmmo* pAmmoTemplate = nullptr;
        ZGEOM* pWeaponGeom = ZGEOM::RefToPtr(m_rWeapon);
        if (pWeaponGeom && pWeaponGeom->IsDerivedFrom<ZItemWeapon>())
        {
            pWeapon = static_cast<ZItemWeapon*>(pWeaponGeom);
            pAmmoTemplate = pWeapon->GetAmmoTemplate();
        }

        if (g_pSysInterface->m_pSoundDll && pAmmoTemplate && pAmmoTemplate->m_bUseImpactSound
            && m_MaterialProperty_SoundEnter != -1)
        {
            ZVector3 vSoundPosition = pColi->cp;
            pOwnerRoom->GetLocalPoint(vSoundPosition);

            ZMat3x3 soundMatrix;
            mreset(soundMatrix.data);
            soundMatrix.data[0] = 0.0f;
            soundMatrix.data[1] = 0.0f;
            soundMatrix.data[2] = 1.0f;

            const int lSoundIndex = *materialDb.GetProperty<int>(
                BS_Runtime::PT_ResID_Audio, lMaterialId, m_MaterialProperty_SoundEnter);
            const SREF rSound = pOwnerRoom->AddSound3d(soundMatrix.data, vSoundPosition.Get(),
                lSoundIndex, 11, pColi->ColiRef, 0);
            if (ZSoundObject* pSound = g_pEngineData->SRefToPtr(rSound))
                pSound->m_lSoundFlags &= ~4u;
        }

        if (m_MaterialProperty_BulletHole != -1 && m_MaterialProperty_BulletHoleSize != -1)
        {
            const ZREF rBulletTemplate = GetSceneProperty(materialDb, lMaterialId,
                m_MaterialProperty_BulletHole, lAmmoMaterialId);
            float fBulletSize = GetFloatProperty(materialDb, lMaterialId,
                m_MaterialProperty_BulletHoleSize, lAmmoMaterialId);
            if (m_MaterialProperty_BulletHoleSizeVariation != -1)
            {
                const float fVariation = GetFloatProperty(materialDb, lMaterialId,
                    m_MaterialProperty_BulletHoleSizeVariation, lAmmoMaterialId);
                if (fVariation != 0.0f)
                    fBulletSize *= 1.0f - g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * fVariation;
            }
            if (fBulletSize < 2.0f)
                fBulletSize = 2.0f;

            // PC 0x53FCC0: only ZBulletMarks owns this route; linked receivers never fall back
            // to projected marks. The direct call passes zero rotation, not a quarter-atlas angle.
            ZGEOM* pMarksGeom = ZGEOM::RefToPtr(m_rBulletMarks);
            if (pMarksGeom && pMarksGeom->IsDerivedFrom<ZBulletMarks>())
            {
                ZGEOM* pBulletTemplate = ZGEOM::RefToPtr(rBulletTemplate);
                if (pBulletTemplate && pBulletTemplate->IsDerivedFrom<ZGROUP>())
                {
                    ZGROUP* pGroup = static_cast<ZGROUP*>(pBulletTemplate);
                    uint32_t lIndex = static_cast<uint32_t>(
                        static_cast<double>(g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__))
                        * static_cast<double>(pGroup->m_NrAttachGeom) * (1.0 / 32768.0));
                    ZBaseGeom* pChild = pGroup->m_pGroupFirst;
                    while (pChild && lIndex--)
                        pChild = pChild->Next();
                    if (pChild && pChild->IsDerivedFrom<ZSTDOBJ>())
                        pBulletTemplate = pChild->GetGeom();
                }

                if (pBulletTemplate && pBulletTemplate->BaseGeom()->m_lPrim)
                {
                    if (pHitGeom->IsDerivedFrom<ZLNKOBJ>())
                    {
                        if (pBulletTemplate->IsDerivedFrom<ZLNKOBJ>())
                        {
                            if (IDraw* pDraw = IDraw::Instance())
                            {
                                pDraw->AddBoneMark(pHitGeom->BaseGeom(), pColi->cp.Get(), pColi->ln.Get(),
                                    fBulletSize, pColi->m_BoneId, pBulletTemplate->BaseGeom()->m_lPrim);
                            }
                        }
                    }
                    else
                    {
                        static_cast<ZBulletMarks*>(pMarksGeom)->CreateBulletMark(pColi,
                            pBulletTemplate->BaseGeom()->m_lPrim, fBulletSize, 0.0f);
                    }
                }
            }
        }

        if (!g_pSysInterface->m_bWantBlood && pHitGeom->IsDerivedFrom<ZLNKOBJ>())
            return;

        if (pHitGeom->IsDerivedFrom<ZActor>() || pHitGeom->IsDerivedFrom<ZPlayer>())
        {
            ZLNKOBJ* pLnkObj = static_cast<ZLNKOBJ*>(pHitGeom);
            if (pLnkObj->WantBloodOnHit() && m_MaterialProperty_BloodSplatter != -1)
            {
                const ZREF rBloodTemplate = GetSceneProperty(
                    materialDb, lMaterialId, m_MaterialProperty_BloodSplatter);
                ZGEOM* pBloodTemplate = ZGEOM::RefToPtr(rBloodTemplate);
                bool bQuarterVariant = true;
                pBloodTemplate = SelectImpactGeom(pBloodTemplate, bQuarterVariant);

                ZGEOM* pBloodMarksGeom = ZGEOM::RefToPtr(m_rBloodSplatters);
                const bool bWeaponAllowsBlood = !m_pWeaponTemplate || !pWeapon
                    || m_pWeaponTemplate->CalcDamage(pWeapon, vlen(pColi->ln.Get())) != 0.0;
                if (pBloodMarksGeom && pBloodMarksGeom->IsDerivedFrom<ZBloodStains>()
                    && pBloodTemplate && pBloodTemplate->BaseGeom()->m_lPrim && bWeaponAllowsBlood)
                {
                    float fMarkSize = m_pWeaponTemplate && pWeapon
                        ? static_cast<float>(m_pWeaponTemplate->CalcDamage(pWeapon, vlen(pColi->ln.Get())))
                            * (1.0f / 78.0f)
                        : 10.0f;
                    if (lAmmoMaterialId == 7)
                        fMarkSize *= 10.0f;
                    if (fMarkSize < 10.0f)
                        fMarkSize = 10.0f;
                    else if (fMarkSize > 100.0f)
                        fMarkSize = 100.0f;

                    ZBloodStains* pBloodStains = static_cast<ZBloodStains*>(pBloodMarksGeom);
                    ZVector3 vPosition = pColi->cp;
                    ZVector3 vDirection = pColi->ln;
                    vnorm(vDirection.Get());
                    vscalar(vDirection.Get(), 350.0f);
                    if (!ProjectBloodMark(pBloodStains, vPosition, vDirection,
                        pBloodTemplate->BaseGeom()->m_lPrim, fMarkSize))
                    {
                        vDirection.y -= 100.0f;
                        ProjectBloodMark(pBloodStains, vPosition, vDirection,
                            pBloodTemplate->BaseGeom()->m_lPrim, fMarkSize);
                    }

                    ProjectBloodMark(pBloodStains, vPosition, ZVector3 { 0.0f, -150.0f, 0.0f },
                        pBloodTemplate->BaseGeom()->m_lPrim, fMarkSize);
                }
            }
        }

        if (m_MaterialProperty_DebrisEnter != -1)
        {
            const ZREF rImpact = GetSceneProperty(materialDb, lMaterialId,
                m_MaterialProperty_DebrisEnter, lAmmoMaterialId);
            ZGEOM* pImpact = ZGEOM::RefToPtr(rImpact);
            if (pImpact && pImpact->IsDerivedFrom<ZGROUP>())
            {
                ZVector3 vEdge0 = pColi->vP2 - pColi->vP1;
                ZVector3 vEdge1 = pColi->vP3 - pColi->vP1;
                ZVector3 vTriangleNormal;
                vcross(vTriangleNormal.Get(), vEdge1.Get(), vEdge0.Get());
                vnorm(vTriangleNormal.Get());

                ZVector3 vShotDirection = pColi->ln;
                pHitGeom->Zvmmul(vShotDirection);
                vnorm(vShotDirection.Get());
                vneg(vShotDirection.Get());

                const float fDot = vdot(vTriangleNormal.Get(), vShotDirection.Get());
                ZVector3 vProjected = vTriangleNormal * fDot;
                ZVector3 vRemainder = vShotDirection - vProjected;
                ZVector3 vImpactDirection = vProjected
                    + vRemainder * -g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);

                constexpr float fDegreesToRadians = 0.017453292f;
                ZVector3 vRandomRotation {
                    (g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) - 0.5f) * 45.0f * fDegreesToRadians,
                    (g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) - 0.5f) * 45.0f * fDegreesToRadians,
                    (g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) - 0.5f) * 45.0f * fDegreesToRadians
                };
                vrot(vImpactDirection.Get(), vRandomRotation.Get());
                pHitGeom->GetRootVect(vImpactDirection);

                ZMat3x3 impactMatrix;
                createmat(impactMatrix.data, vImpactDirection.Get(), nullptr);
                SwapImpactMatrixAxes(impactMatrix);

                ZVector3 vImpactPosition = pColi->cp;
                pOwnerRoom->GetLocalMatPos(impactMatrix, vImpactPosition);
                pImpact->DuplicateInit(pOwnerRoom, &impactMatrix, &vImpactPosition, nullptr, true);
            }
        }

        if (m_MaterialProperty_DebrisExit != -1)
        {
            const ZREF rImpact = GetSceneProperty(materialDb, lMaterialId, m_MaterialProperty_DebrisExit);
            ZGEOM* pImpact = ZGEOM::RefToPtr(rImpact);
            if (pImpact && pImpact->IsDerivedFrom<ZGROUP>())
            {
                COLI exitColi;
                exitColi.ln = pColi->ln;
                exitColi.m_bBothSides = true;
                vsetlen(exitColi.ln.Get(), 100.0f);
                exitColi.lp = pColi->cp + exitColi.ln;
                vneg(exitColi.ln.Get());
                pHitGeom->Zvmmul(exitColi.ln);
                pHitGeom->GetLocalPoint(exitColi.lp);

                if (pHitGeom->ChkLineColi(&exitColi, false))
                {
                    ZVector3 vImpactDirection = exitColi.ln;
                    vneg(vImpactDirection.Get());
                    ZVector3 vImpactPosition = exitColi.cp;
                    pHitGeom->GetRootPoint(vImpactPosition);
                    pHitGeom->GetRootVect(vImpactDirection);

                    ZMat3x3 impactMatrix;
                    createmat(impactMatrix.data, vImpactDirection.Get(), nullptr);
                    SwapImpactMatrixAxes(impactMatrix);
                    pOwnerRoom->GetLocalMatPos(impactMatrix, vImpactPosition);
                    pImpact->DuplicateInit(pOwnerRoom, &impactMatrix, &vImpactPosition, nullptr, true);
                }
            }
        }
    }

    // PC 0x53F130 / PS2 0x2E22A0 / iOS 0x10031BC0C. The PC registers the messages through
    // ZEngineDataBase::RegisterZMsg, allocates 104 bytes (0x68) for the COLI and reads the three
    // scene refs from the scene COM.
    void ZProjectileBase::Initialize()
    {
        ZEngineDataBase* pEngineData = g_pEngineData;
        ZASSERT(pEngineData);

        m_msgActivate = pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        m_msgCanPenetrate = pEngineData->RegisterZMsg("CanPenetrate", 0, __FILE__, __LINE__);
        m_msgProjectileHit = pEngineData->RegisterZMsg("ProjectileHit", 0, __FILE__, __LINE__);
        m_msgHitObject = pEngineData->RegisterZMsg("HitObject", 0, __FILE__, __LINE__);

        m_pColi = ZUniMemory::New<COLI>();
        std::memset(m_pColi, 0, sizeof(COLI));
        m_pColi->m_bBothSides = true;
        m_lStatusFlag = 0;

        m_msgWarningMessage = pEngineData->RegisterZMsg("Explode_Warning", 0, __FILE__, __LINE__);

        BS_Runtime::ZMaterialDescriptionDB& materialDb = BS_Runtime::ZMaterialDescriptionDB::Instance();
        ZASSERT(materialDb.m_ByteStream);

        m_MaterialProperty_SoundEnter = materialDb.GetPropertyId("SoundEnter");
        m_MaterialProperty_DebrisEnter = materialDb.GetPropertyId("DebrisEnter");
        m_MaterialProperty_DebrisExit = materialDb.GetPropertyId("DebrisExit");
        m_MaterialProperty_BulletHole = materialDb.GetPropertyId("BulletHole");
        m_MaterialProperty_BulletHoleSize = materialDb.GetPropertyId("HoleSize");
        m_MaterialProperty_BulletHoleSizeVariation = materialDb.GetPropertyId("HoleSizeVariation");
        m_MaterialProperty_BloodSplatter = materialDb.GetPropertyId("BloodSplatter");

        CCom* pSceneCom = pEngineData->GetSceneCom();
        ZASSERT(pSceneCom);

        int lRef = 0;
        pSceneCom->GetVal("rBulletMarks", &lRef);
        m_rBulletMarks = static_cast<uint32_t>(lRef);

        lRef = 0;
        pSceneCom->GetVal("rCrowd", &lRef);
        m_rCrowd = static_cast<uint32_t>(lRef);

        lRef = 0;
        pSceneCom->GetVal("rBloodSplatters", &lRef);
        m_rBloodSplatters = static_cast<uint32_t>(lRef);

        m_bOwnerIsPlayer = false;
        m_rWeaponOwner = 0;
        m_rWeapon = 0;
        m_eAmmoMaterialEnumId = 0;
        m_pWeaponTemplate = nullptr;
        m_lStatusFlag = 0;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PS2 ZProjectileBase::Info chain at 0x9417F8 (names/filter/order), matched against the PC
        // records at 0x80764C. The PC release serializes the game offset (class offset - 4);
        // CLASS_PROPERTY yields the real class offset so both platforms agree.
        static RTP::ZDataProperty<uint32_t> StatusFlag{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_lStatusFlag", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZProjectileBase, m_lStatusFlag)};

        static RTP::ZDataProperty<ZGEOMREF> WeaponTemplate{
            .m_Node = {.m_Next = StatusFlag, .m_Name = "m_pWeaponTemplate", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZProjectileBase, m_pWeaponTemplate))};

        static RTP::ZDataProperty<int32_t> AmmoMaterialEnumId{
            .m_Node = {.m_Next = WeaponTemplate, .m_Name = "m_eAmmoMaterialEnumId", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int32_t*>(CLASS_PROPERTY(ZProjectileBase, m_eAmmoMaterialEnumId))};

        static RTP::ZDataProperty<ZGEOMREF> Weapon{
            .m_Node = {.m_Next = AmmoMaterialEnumId, .m_Name = "m_rWeapon", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZProjectileBase, m_rWeapon))};

        static RTP::ZDataProperty<ZGEOMREF> WeaponOwner{
            .m_Node = {.m_Next = Weapon, .m_Name = "m_rWeaponOwner", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZProjectileBase, m_rWeaponOwner))};

        static RTP::ZDataProperty<bool> OwnerIsPlayer{
            .m_Node = {.m_Next = WeaponOwner, .m_Name = "m_bOwnerIsPlayer", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZProjectileBase, m_bOwnerIsPlayer)};
    }

    // PC 0x807660: ZProjectileBase is an unregistered rout base. The concrete ZProjectile and
    // ZProjectileBallistic classes own the factory producers and link their Info.Super here.
    STATIC_CLASS_VAR_IMPL(ZProjectileBase, Glacier::RTP::ZPropertyInfo, Info, 0x00807660,
        (Glacier::RTP::ZPropertyInfo {
            .First = &cProperties::OwnerIsPlayer.m_Node,
            .Super = &ZEventBase::Info,
            .Name = nullptr
        }));
#   pragma endregion


}
