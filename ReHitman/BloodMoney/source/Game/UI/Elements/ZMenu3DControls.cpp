#include <BloodMoney/Game/UI/ZGUITool.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Glacier
{
    ZMapping::ZMapping()
        : m_bFlip(false), m_bMirror(false), m_bRunWhenPause(false), m_fCurVal(0.0f),
          m_fDstVal(0.0f), m_fStartVal(0.0f)
    {
    }

    ZEaseIn::ZEaseIn() : m_iPolyDegree(1) {}

    ZMenu3DCam::ZMenu3DCam()
        : m_pCamera(nullptr), m_pIView(nullptr), m_pGeom(nullptr), m_bReserved(false), m_eState(JOYSTICK)
    {
        m_AnimateAngleY.m_iPolyDegree = 2;
        m_AnimateAngleY.m_fDstVal = 0.0f;
        m_AnimateAngleY.m_TimeInterval.secs = 2560;
        m_AnimateAngleY.m_bMirror = true;
        m_AnimateAngleY.m_bRunWhenPause = true;
        m_AnimateAngleZ = m_AnimateAngleY;
        m_AnimateCamPos.m_iPolyDegree = 2;
        m_AnimateCamPos.m_TimeInterval.secs = 512;
        m_AnimateCamPos.m_bRunWhenPause = true;
    }

    ZMenu3DCam* ZResourceManager::GetMenu3DCam()
    {
        for (auto& camera : m_aMenu3DCam)
            if (!camera.m_bReserved)
            {
                camera.SetReserved(true);
                return &camera;
            }
        return nullptr;
    }

    void ZMenu3DCam::ForceRotation(float angle)
    {
        if (!m_pGeom) return;
        ZMat3x3 rotation;
        mrotaxis(rotation.Get(), angle, 0.0f, 1.0f, 0.0f);
        ZMat3x3 transform;
        mmmul(transform.Get(), m_DefaultMat.Get(), rotation.Get());
        m_pGeom->SetMat(transform);
    }

    void ZMenu3DCam::SetViewPort(const ZVector2& position, const ZVector2& size)
    {
        const uint32_t viewport[]{
            static_cast<uint32_t>(static_cast<uint64_t>(position.x)),
            static_cast<uint32_t>(static_cast<uint64_t>(position.y)),
            static_cast<uint32_t>(static_cast<uint64_t>(position.x + size.x)),
            static_cast<uint32_t>(static_cast<uint64_t>(position.y + size.y))
        };
        m_pIView->SetViewport(viewport);
    }

    void ZMenu3DCam::SetReserved(bool reserved)
    {
        m_bReserved = reserved;
        if (!reserved) m_pCamera->DeactivateCam();
    }

    void ZMenu3DCam::ClearBackground(bool clear)
    {
        if (clear) m_pCamera->CameraCon &= ~0x8000;
        else m_pCamera->CameraCon |= 0x8000;
        m_pCamera->BackCol = 0x00FF00FF;
    }

    void ZMenu3DCam::AttachGeomToCamParent(ZGEOM* geom)
    {
        ZASSERT(!m_pGeom);
        if (!geom) return;
        m_pGeom = geom;
        m_pCamera->BaseGeom()->ParentGroup()->AttachGeom(geom, true);
        m_pCamera->ActivateCam();
        geom->BaseGeom()->GetRootMat(m_DefaultMat);
    }

    void ZMenu3DCam::DetachGeom(ZGROUP* destination)
    {
        if (!m_pGeom) return;
        ZMat3x3 identity;
        identity.Reset();
        m_pGeom->SetMat(identity);
        destination->AttachGeom(m_pGeom, true);
        m_pCamera->DeactivateCam();
        m_pGeom->SetMat(m_DefaultMat);
        m_pGeom = nullptr;
    }
}

namespace Hitman
{
    void ZGUITool::CenterGeom(Glacier::ZGEOM* geom)
    {
        Glacier::ZVector3 center;
        Glacier::ZVector3 size;
        GetCenSize(geom, center, size);
        geom->SetPos(center * -1.0f);
    }

    void ZGUITool::FitInFrustum(Glacier::ZVector3& position, const Glacier::ZVector3& halfSize,
        Glacier::ZCAMERA* camera, const Glacier::ZVector2& viewportSize, float scale, bool rotate)
    {
        const float tangent = static_cast<float>(std::tan(static_cast<double>(camera->GetFOV()) * 0.0087266462));
        float width = halfSize.x;
        float depth = halfSize.z;
        if (rotate)
        {
            depth = halfSize.x >= halfSize.z ? halfSize.z : halfSize.x;
            width = halfSize.x <= halfSize.z ? halfSize.z : halfSize.x;
        }
        float distance = width / tangent + depth;
        const float projectedHeight = viewportSize.x / viewportSize.y * halfSize.y;
        const double vertical = static_cast<double>(projectedHeight) /
            (static_cast<double>(Glacier::g_pSysInterface->WindowFirst->PixelAspectXY()) * tangent) +
            (rotate ? width : depth);
        if (vertical > distance) distance = static_cast<float>(vertical);
        Glacier::ZVector3 cameraPosition;
        camera->GetPos(cameraPosition);
        Glacier::ZMat3x3 transform;
        camera->BaseGeom()->GetRootMat(transform);
        Glacier::ZVector3 direction{0.0f, 0.0f, 1.0f};
        Glacier::TransformRootVector(direction, transform);
        position = direction * (distance * scale) + cameraPosition;
    }
}
