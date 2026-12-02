#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/Animation/ZRunMatPosAnim.h>
#include <Glacier/Animation/ZKeysDepack.h>
#include <Glacier/ZSTL/CHUNKFILE.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>


namespace Glacier
{
    ZRunMatPosAnim::ZRunMatPosAnim()
        : m_fStTime()
    {
        m_fFPS = 0.0f;
        m_bLoop = false;
        m_pChunkFile = nullptr;
        m_fFrameStart = 0.0f;
        m_fFrameEnd = 0.0f;
    }

    void ZRunMatPosAnim::SetStartTime(const TIMETYPE& sTimeType)
    {
        m_fStTime = sTimeType;
    }

    // PC 0x438560 / PS2 0x14BCF0. Clamps the frame start into the chunk's key range [data[1], data[2]].
    void ZRunMatPosAnim::SetFrameStart(int lFrameStart)
    {
        if (!m_pChunkFile)
        {
            ZASSERT(false); // PC/PS2: ERROR "Tried to used matpos chunk=0"
            return;
        }

        const int* pData = static_cast<const int*>(m_pChunkFile->Data());
        const int lMinKey = pData[1];
        const int lMaxKey = pData[2];
        m_fFrameStart = static_cast<float>(lFrameStart < lMinKey ? lMinKey : (lFrameStart > lMaxKey ? lMaxKey : lFrameStart));
    }

    // PC 0x4385C0 / PS2 0x14BDFC.
    void ZRunMatPosAnim::SetFrameEnd(int lFrameEnd)
    {
        if (!m_pChunkFile)
        {
            ZASSERT(false); // PC/PS2: ERROR "Tried to used matpos chunk=0"
            return;
        }

        const int* pData = static_cast<const int*>(m_pChunkFile->Data());
        const int lMinKey = pData[1];
        const int lMaxKey = pData[2];
        m_fFrameEnd = static_cast<float>(lFrameEnd < lMinKey || lFrameEnd > lMaxKey ? lMaxKey : lFrameEnd);
    }

    void ZRunMatPosAnim::SetChunkFile(CHUNKFILE* pChunkFile)
    {
        m_pChunkFile = pChunkFile;
    }

    // PC 0x438610 / PS2 0x14B4C0. Sets the chunk and the playback parameters.
    void ZRunMatPosAnim::Create(CHUNKFILE* pChunkFile, TIMETYPE startTime, bool bLooped, float fFPS)
    {
        m_pChunkFile = pChunkFile;
        m_fStTime = startTime;
        m_bLoop = bLooped;
        m_fFPS = fFPS;

        SetFrameStart(0);
        SetFrameEnd(-1);
    }

    // PC 0x4382C0. Returns the normalized key position, or -1.0 when playback ends.
    float ZRunMatPosAnim::Run(TIMETYPE t, float* pMatrix, float* pPos, float fMaxKeyDist)
    {
        (void)fMaxKeyDist;

        if (!m_pChunkFile)
        {
            mreset(pMatrix);
            pPos[0] = 0.0f;
            pPos[1] = 0.0f;
            pPos[2] = 0.0f;
            return 0.0f;
        }

        const bool bReversed = m_fFrameEnd < m_fFrameStart;
        const int* pData = static_cast<const int*>(m_pChunkFile->Data());
        const int lNrFrames = pData[0];
        const uint8_t* pStaticBuffer = g_pEngineData->m_pStaticBuffer;
        const char* pQuatOffsets = reinterpret_cast<const char*>(pStaticBuffer + pData[4]);
        const char* pQuatTimes = reinterpret_cast<const char*>(pStaticBuffer + pData[5]);
        const int16_t* pQuatKeys = reinterpret_cast<const int16_t*>(pStaticBuffer + pData[6]);
        const char* pPosOffsets = reinterpret_cast<const char*>(pStaticBuffer + pData[7]);
        const char* pPosTimes = reinterpret_cast<const char*>(pStaticBuffer + pData[8]);
        const float* pPosKeys = reinterpret_cast<const float*>(pStaticBuffer + pData[9]);

        int lElapsedTicks = t.secs - m_fStTime.secs;
        if (lElapsedTicks < 0)
            lElapsedTicks = 0;

        // PC truncates FPS before multiplying raw TIMETYPE ticks, not afterwards.
        const int lFPS = static_cast<int>(m_fFPS);
        const int lFrameTicks = bReversed
            ? static_cast<int>(static_cast<double>(m_fFrameStart) * 1024.0) - lFPS * lElapsedTicks
            : lFPS * lElapsedTicks - static_cast<int>(static_cast<double>(m_fFrameStart) * -1024.0);
        const double fEndTicks = static_cast<double>(m_fFrameEnd) * 1024.0;
        const bool bEnded = !m_bLoop
            && (bReversed ? lFrameTicks <= fEndTicks : lFrameTicks >= fEndTicks);

        double fFrame = m_fFrameEnd;
        if (!bEnded)
        {
            double fRelativeFrame = 0.0;
            if (m_fFrameEnd != m_fFrameStart)
            {
                const int lRangeTicks = static_cast<int>(static_cast<double>(m_fFrameEnd) - m_fFrameStart) * 1024;
                const int lRelativeTicks = lFrameTicks
                    - static_cast<int>(static_cast<double>(m_fFrameStart) * 1024.0);
                fRelativeFrame = static_cast<double>(lRelativeTicks % lRangeTicks) * 0.0009765625;
            }
            fFrame = fRelativeFrame + m_fFrameStart;
        }

        // Keep the subtraction/division unrounded until the float key-position store.
        float fKeyPos = static_cast<float>((fFrame - pData[1]) / pData[3]);
        if (fKeyPos > static_cast<float>(lNrFrames - 1))
            fKeyPos = static_cast<float>(lNrFrames - 1);

        // Depack the position (V3) and the quaternion (Q4), compose the matrix.
        ZKeysDepack depack;
        float aPos[3];
        float aQuat[4];
        depack.DepackV3(aPos, fKeyPos, lNrFrames, pPosOffsets, pPosTimes, pPosKeys);
        depack.DepackQ4(aQuat, fKeyPos, lNrFrames, pQuatOffsets, pQuatTimes, pQuatKeys);
        quattomat(pMatrix, aQuat);
        pPos[0] = aPos[0];
        pPos[1] = aPos[1];
        pPos[2] = aPos[2];

        if (bEnded)
            return -1.0f;
        return fKeyPos;
    }

    float ZRunMatPosAnim::FPS() const
    {
        return m_fFPS;
    }

    float ZRunMatPosAnim::GetStart() const
    {
        return m_fFrameStart;
    }

    float ZRunMatPosAnim::GetEnd() const
    {
        return m_fFrameEnd;
    }

    float ZRunMatPosAnim::GetAnimEndTime() const
    {
        // VERIFIED WITH PC AT 0x438280
        if (!m_pChunkFile)
            return 0.0f;

        return static_cast<float>(reinterpret_cast<const int*>(m_pChunkFile->Data())[2]);
    }

    void ZRunMatPosAnim::LoadObject(IInputSerializerStream& stream)
    {
        // PC serializes this member directly as PT_Int32. Do not pass TIMETYPE through its
        // generic nested LoadSave path here: that would introduce a second "secs" field.
        stream.Exchange("m_fStTime", m_fStTime.secs);
        stream.Exchange("m_fFPS", m_fFPS);
        stream.Exchange("m_bLoop", m_bLoop);
        stream.Exchange("m_fFrameStart", m_fFrameStart);
        stream.Exchange("m_fFrameEnd", m_fFrameEnd);

        if (m_pChunkFile)
        {
            SetFrameStart(static_cast<int>(m_fFrameStart));
            SetFrameEnd(static_cast<int>(m_fFrameEnd));
        }
    }

    void ZRunMatPosAnim::SaveObject(IOutputSerializerStream& stream)
    {
        // Keep the PC field layout: m_fStTime is one raw fixed-point Int32 field.
        stream.Exchange("m_fStTime", m_fStTime.secs);
        stream.Exchange("m_fFPS", m_fFPS);
        stream.Exchange("m_bLoop", m_bLoop);
        stream.Exchange("m_fFrameStart", m_fFrameStart);
        stream.Exchange("m_fFrameEnd", m_fFrameEnd);
    }
}
