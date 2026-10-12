#include <Glacier/Geom/ZProjectMarks.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    // PC 0x4F4E80. True when enough time has passed since the last seeable decal and
    // stamps the current frame time.
    bool ZProjectMarks::IsTimeForSeeableDecal()
    {
        const TIMETYPE secs = g_pSysInterface->FrameTime;
        if (static_cast<int>(secs - m_ttLastSeeableDecal) < static_cast<int>(m_fTimeBetweenVisibleMarks * 1024.0f))
            return false;
        m_ttLastSeeableDecal = secs;
        return true;
    }

    // PC sub_4F4EC0. Ring-buffer allocator for the next mark slot: pops the remove-prim
    // stack first, otherwise hands out the next active index and, once the buffer is
    // full, recycles the oldest active mark through the virtual RemoveMark.
    uint32_t ZProjectMarks::AddActive()
    {
        ZASSERT(m_lMaxNrMarks != 0);
        if (m_lNrRemove != 0)
        {
            const uint32_t lIndex = m_pRemovePrims[0];
            const uint32_t lNewNrRemove = m_lNrRemove - 1;
            m_lNrRemove = lNewNrRemove;
            m_pRemovePrims[0] = m_pRemovePrims[lNewNrRemove];
            return lIndex;
        }

        uint32_t lIndex = m_lNrActive;
        if (lIndex == m_lMaxNrMarks - 1)
        {
            const uint32_t lRead = m_lReadCount;
            const uint32_t lRecycled = m_pActivePrims[lRead];
            m_lReadCount = lRead + 1;
            RemoveMark(lRecycled);
            m_lReadCount &= m_lMaxNrMarks - 1;
            return lRecycled;
        }
        m_lNrActive = lIndex + 1;
        return lIndex;
    }

    // PC 0x4F57F0.
    uint32_t ZProjectMarks::CreateMark(const COLI* pColi, uint32_t lPrim,
        float f0, float f1, const float* s0, float f2)
    {
        if (m_lMaxNrMarks == 0)
            return static_cast<uint32_t>(-1);
        const uint32_t lHandle = IDraw::Instance()->AddMark(
            pColi->cp.Get(), pColi->ln.Get(), m_lArrayIndex, lPrim,
            f0, f1, s0, m_bStoreUV, f2);
        if (lHandle == 0)
            return static_cast<uint32_t>(-1);

        const uint32_t lMark = AddActive();
        ZASSERT(static_cast<int32_t>(lMark) >= 0);
        m_pActivePrims[m_lWriteCount] = static_cast<uint8_t>(lMark);
        ++m_lWriteCount;
        m_pStartFrame[lMark] = 0;
        m_lWriteCount &= m_lMaxNrMarks - 1;
        m_pProjectMarksIds[lMark] = lHandle;
        return lMark;
    }
}
