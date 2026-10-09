#include <Glacier/Animation/ZRunParamAnim.h>

#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZSTL/CHUNKFILE.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

#include <cmath>

namespace Glacier
{
    ZRunParamAnim::ZRunParamAnim()
        : m_lStartFrameNo(0),
          m_lEndFrameNo(0),
          m_fFps(0.0f),
          m_bLoop(false),
          m_fFrameNr(0.0f)
    {
    }

    // PC 0x4388D0.
    ZRunParamAnim::~ZRunParamAnim()
    {
        for (SParamAnim* pAnim : m_rtParamTab.As<SParamAnim*>())
            ZUniMemory::Free(pAnim);
    }

    // PC 0x438980.
    bool ZRunParamAnim::Create(CHUNKFILE* pChunkFile, bool bLoop, float fFps)
    {
        m_bLoop = bLoop;
        m_fFps = fFps;
        CreateAnims(pChunkFile);
        return true;
    }

    // PC 0x438CF0.
    void ZRunParamAnim::CreateAnims(CHUNKFILE* pChunkFile)
    {
        ZASSERT(pChunkFile);
        const int32_t* pData = static_cast<const int32_t*>(pChunkFile->Data());
        m_lStartFrameNo = pData[0];
        m_lEndFrameNo = pData[1];
        CreateAnim(pChunkFile, 0x100001u);
        CreateAnim(pChunkFile, 0x100002u);
    }

    // PC 0x438B20.
    void ZRunParamAnim::CreateAnim(CHUNKFILE* pChunkFile, uint32_t childKind)
    {
        CHUNKFILE* pChild = pChunkFile->FindChild(static_cast<int32_t>(childKind));
        if (!pChild || childKind < 0x100001u || childKind > 0x100002u)
            return;

        const int32_t keyCount = pChild->CountData();
        if (keyCount <= 1)
            return;

        auto* pAnim = static_cast<SParamAnimFloat*>(ZUniMemory::Allocate(sizeof(SParamAnimFloat)));
        pAnim->m_lKeySize = sizeof(SFloatKey);
        pAnim->m_lId = static_cast<int32_t>(childKind);
        pAnim->m_pFirstKey = static_cast<SKey*>(pChild->Data());
        pAnim->m_pLastKey = reinterpret_cast<SKey*>(
            reinterpret_cast<uint8_t*>(pAnim->m_pFirstKey) + pAnim->m_lKeySize * (keyCount - 1));
        pAnim->m_pZero = pAnim->m_pFirstKey;
        pAnim->m_pOne = pAnim->m_pFirstKey;
        pAnim->fValue = 0.0f;
        m_rtParamTab.Add(reinterpret_cast<uint32_t>(pAnim));
    }

    // PC 0x438A20.
    void ZRunParamAnim::GetKeys(SParamAnim* pAnim)
    {
        pAnim->m_pOne = pAnim->m_pFirstKey;
        while (pAnim->m_pOne != pAnim->m_pLastKey
            && static_cast<float>(pAnim->m_pOne->lFrameNo) < m_fFrameNr)
        {
            pAnim->m_pOne = reinterpret_cast<SKey*>(
                reinterpret_cast<uint8_t*>(pAnim->m_pOne) + pAnim->m_lKeySize);
        }

        pAnim->m_pZero = reinterpret_cast<SKey*>(
            reinterpret_cast<uint8_t*>(pAnim->m_pOne) - pAnim->m_lKeySize);
    }

    // PC 0x438BD0.
    float ZRunParamAnim::Run(TIMETYPE time)
    {
        if (m_lEndFrameNo == 0)
            return -1.0f;

        const float frame = static_cast<float>(time.secs) * (m_fFps / 1024.0f);
        if (!m_bLoop && frame > static_cast<float>(m_lEndFrameNo))
            return -1.0f;

        m_fFrameNr = std::fmod(frame, static_cast<float>(m_lEndFrameNo));
        for (SParamAnim* pAnim : m_rtParamTab.As<SParamAnim*>())
        {
            GetKeys(pAnim);
            if (pAnim->m_lId < 0x100001 || pAnim->m_lId > 0x100002)
                continue;

            auto* pZero = static_cast<SFloatKey*>(pAnim->m_pZero);
            auto* pOne = static_cast<SFloatKey*>(pAnim->m_pOne);
            const float range = static_cast<float>(pOne->lFrameNo - pZero->lFrameNo);
            auto* pFloatAnim = static_cast<SParamAnimFloat*>(pAnim);
            pFloatAnim->fValue = range == 0.0f
                ? pOne->fVal
                : ((m_fFrameNr - static_cast<float>(pZero->lFrameNo)) / range)
                    * (pOne->fVal - pZero->fVal) + pZero->fVal;
        }

        return m_fFrameNr;
    }

    // PC 0x4389B0.
    bool ZRunParamAnim::Key(int32_t id, float& value)
    {
        for (SParamAnim* pAnim : m_rtParamTab.As<SParamAnim*>())
        {
            if (pAnim->m_lId == id)
            {
                value = static_cast<SParamAnimFloat*>(pAnim)->fValue;
                return true;
            }
        }
        return false;
    }

    // PC 0x438D50.
    bool ZRunParamAnim::LoadSave(ISerializerStream& stream, bool bSaving, CHUNKFILE* pChunkFile)
    {
        stream.Exchange("m_lStartFrameNo", m_lStartFrameNo);
        stream.Exchange("m_lEndFrameNo", m_lEndFrameNo);
        stream.Exchange("m_fFps", m_fFps);
        stream.Exchange("m_bLoop", m_bLoop);
        stream.Exchange("m_fFrameNr", m_fFrameNr);

        if (!bSaving)
        {
            ZASSERT(pChunkFile);
            return Create(pChunkFile, m_bLoop, m_fFps);
        }
        return true;
    }

    float ZRunParamAnim::Length() const
    {
        return m_fFps != 0.0f
            ? static_cast<float>(m_lEndFrameNo - m_lStartFrameNo) / m_fFps
            : 0.0f;
    }
}
