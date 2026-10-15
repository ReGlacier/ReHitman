#include <BloodMoney/Game/Actions/ZHitmanActionUseKeyCard.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x609FC0 initializes only the action id, hitman pointer and callback counter.
    ZHitmanActionUseKeyCard::ZHitmanActionUseKeyCard(uint32_t id, ZHitman3* hitman)
        : ZHitmanAction(id), m_nCallback(0)
    {
        m_pHitman = hitman;
    }

    const char* ZHitmanActionUseKeyCard::Name() const { return "ZHitmanActionUseKeyCard"; }

    // PC 0x60A010. Preserve the special Z-axis hand offset and its negative-side position.
    bool ZHitmanActionUseKeyCard::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        if (!m_pReader) return false;
        Glacier::ZVector3 hitmanPosition, readerPosition, center, size;
        Glacier::ZMat3x3 readerMatrix;
        m_pHitman->GetRootPoint(hitmanPosition);
        m_pReader->GetRootTM(readerMatrix, readerPosition);
        m_pReader->GetCen(center);
        m_pReader->GetRootPoint(center);
        m_pReader->GetSize(size);
        int axis = size.y < size.x ? 1 : 0;
        if (size.z < (axis == 1 ? size.y : size.x)) axis = 2;
        if (axis == 0) position = {40.0f, 0.0f, 0.0f};
        else if (axis == 1) position = {0.0f, 40.0f, 0.0f};
        else position = {0.0f, 0.0f, 40.0f};
        m_pReader->GetRootPoint(position);
        Glacier::ZVector3 adjusted = position;
        if (axis == 2)
        {
            adjusted = {5.0f, 0.0f, -40.0f};
            m_pReader->GetRootPoint(adjusted);
        }
        auto towardHitman = hitmanPosition - center;
        auto towardPosition = position - center;
        towardHitman.y = 0.0f;
        towardPosition.y = 0.0f;
        Glacier::vnorm(towardHitman);
        Glacier::vnorm(towardPosition);
        const double dot = static_cast<double>(towardPosition.z) * towardHitman.z +
            static_cast<double>(towardPosition.x) * towardHitman.x + static_cast<double>(towardHitman.y) * towardPosition.y;
        if (dot < 0.0)
        {
            if (axis == 0) position = {-40.0f, 0.0f, 0.0f};
            else if (axis == 1) position = {0.0f, -40.0f, 0.0f};
            else position = {0.0f, 0.0f, -40.0f};
            m_pReader->GetRootPoint(position);
            adjusted = position;
            if (axis == 2)
            {
                adjusted = {-5.0f, 0.0f, -40.0f};
                m_pReader->GetRootPoint(adjusted);
            }
        }
        auto direction = center - position;
        direction.y = 0.0f;
        Glacier::vnorm(direction);
        direction.x = -direction.x;
        direction.y = -direction.y;
        direction.z = -direction.z;
        position = adjusted;
        position.y = hitmanPosition.y;
        matrix.ZAxis() = direction;
        matrix.YAxis() = {0.0f, 1.0f, 0.0f};
        Glacier::vcross(matrix.XAxis(), matrix.YAxis(), direction);
        return true;
    }

    // PC 0x611490: already-held cards begin at meta value 1 and skip two callbacks.
    bool ZHitmanActionUseKeyCard::Execute()
    {
        ZASSERT(m_pHitman);
        ZASSERT(m_pItem);
        ZASSERT(m_pReader);
        if (m_pHitman->GetRHandItem() == m_pItem)
        {
            ZASSERT(m_pHitman);
            int firstFrame = Glacier::Animation::instance->GetFrameFromMetaValue(
                m_pAnimation->m_MetaDataOffset, 1, nullptr);
            if (firstFrame == -1) firstFrame = 16;
            m_pBoneAnim = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, static_cast<float>(firstFrame), 45.0f, 1.0f);
            m_nCallback += 2;
        }
        else
            m_pBoneAnim = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f, 45.0f, 1.0f);
        Glacier::ZMat3x3 matrix;
        matrix.Reset();
        Glacier::ZVector3 position;
        if (CalculateDestination(matrix, position))
            m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f);
        if (!m_nCallback)
        {
            AddCallBack(0, 1);
            AddCallBack(1, 1);
        }
        AddCallBack(5, 1);
        AddCallBack(2, 1);
        m_pHitman->DisableControls(false);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        m_fUpperBodyFrame = 0.0f;
        return true;
    }

    // PC 0x60A410: all four recognized callback counters return true.
    bool ZHitmanActionUseKeyCard::CallBack()
    {
        switch (m_nCallback)
        {
        case 0:
        {
            auto* left = m_pHitman->GetLHandItem();
            auto* right = m_pHitman->GetRHandItem();
            if (right)
            {
                m_pHitman->AttachRHandItem(0);
                right->SetState(Glacier::IS_HIDE, nullptr);
            }
            if (left == m_pItem) m_pHitman->AttachLHandItem(0);
            m_pHitman->AttachRHandItem(m_pItem->GetRef());
            m_pItem->SetState(Glacier::eIS_NORMAL, nullptr);
            ++m_nCallback;
            return true;
        }
        case 1:
            m_nCallback = 2;
            return true;
        case 2:
        {
            auto* engine = Glacier::g_pSysInterface->m_pEngineData;
            const auto player = m_pHitman->GetRef();
            const bool valid = m_bValid;
            const auto message = engine->RegisterZMsg(valid ? "ValidKCUsed" : "InvalidKCUsed", 0, __FILE__, __LINE__);
            m_pReader->SendCommand(message, reinterpret_cast<void*>(static_cast<uintptr_t>(player)), nullptr);
            if (valid)
                if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
                    level->OnOpenedDoorWithKeycard(m_pReader);
            ++m_nCallback;
            return true;
        }
        case 3:
            m_pHitman->AttachRHandItem(0);
            m_pItem->SetState(Glacier::IS_HIDE, nullptr);
            ++m_nCallback;
            return true;
        default:
            return false;
        }
    }

    // PC 0x60A5A0 / 0x5FD480: use the first header from GetCurrentUBAnim.
    bool ZHitmanActionUseKeyCard::Update()
    {
        Glacier::Animation::Header* headers[2] = {nullptr, nullptr};
        uint32_t mode = 0;
        float blend = 0.0f;
        m_pHitman->GetCurrentUBAnim(headers, &mode, &blend);
        if (auto* header = headers[0])
        {
            double frame = Glacier::g_pSysInterface->DeltaFrameTime /
                (static_cast<double>(header->m_Frames - 1) * Glacier::Animation::Header::TIME_SCALE) + m_fUpperBodyFrame;
            m_fUpperBodyFrame = static_cast<float>(frame);
            if (!(frame < 1.0)) frame = 1.0;
            m_fUpperBodyFrame = static_cast<float>(frame);
            m_pHitman->SetBoneFrameBlend(header, m_fUpperBodyFrame,
                header->m_BlendFrames * Glacier::Animation::Header::TIME_SCALE, false, 0x100);
        }
        return true;
    }

    // PC 0x609FF0.
    void ZHitmanActionUseKeyCard::Terminate()
    {
        m_pHitman->EnableControls();
        m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave();
        if (m_pHitman->GetLHandWeapon() && !m_pHitman->GetRHandItem() && m_pHitman->bSwapBack)
        {
            ZASSERT(m_pHitman->m_pActionDispatcher);
            if (!m_pHitman->CheckActionQueueForId(11)) m_pHitman->AddAction(11, 0);
        }
        m_pHitman->bSwapBack = false;
    }

    bool ZHitmanActionUseKeyCard::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        return animation == m_pBoneAnim;
    }
}
