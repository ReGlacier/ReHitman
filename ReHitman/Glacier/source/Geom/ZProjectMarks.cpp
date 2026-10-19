#include <Glacier/Geom/ZProjectMarks.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <bit>
#include <limits>

namespace Glacier
{
    // PC 0x4F4D80. Pointer-backed arrays are supplied by each concrete mark class.
    ZProjectMarks::ZProjectMarks(const char* name, ZBaseGeom* baseGeom)
        : ZSTDOBJ(name, baseGeom)
        , m_lMaxPersistentMarks(0)
        , m_lMaxNrMarks(0)
        , m_lMaxNrMarksTypes(0)
        , m_lFrameCount(0)
        , m_fFade(8.0f)
        , m_fRemove(10.0f)
        , m_lNrRemove(0)
        , m_lNrActive(0)
        , m_lWriteCount(0)
        , m_lReadCount(0)
        , m_lArrayIndex(0xFFFFFFFFu)
        , m_bStoreUV(false)
        , m_ttLastSeeableDecal(0)
    {
    }

    ZProjectMarks::~ZProjectMarks() = default;

    const RTP::ZPropertyInfo& ZProjectMarks::GetProperties() const { return ZSTDOBJ::Info; }
    uint32_t ZProjectMarks::GetObjectId() const { return ZSTDOBJ::GetObjectId(); }
    void ZProjectMarks::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        ZSTDOBJ::GetObjectIdAndMask(id, mask);
    }
    ZGEOMCLASSINFO* ZProjectMarks::GetOldClassInfo() const { return ZSTDOBJ::GetOldClassInfo(); }

    // PC 0x4F4DF0 / 0x4F5D20.
    void ZProjectMarks::ClassInit()
    {
        EnableClassCall(16);
        ZSTDOBJ::ClassInit();
    }
    void ZProjectMarks::ClassFrameUpdate() { UpdateActiveMarks(); }

    // Native slots 118/119 are nullsub_4/nullsub_7.
    void ZProjectMarks::SaveCleanup(bool) {}
    void ZProjectMarks::CallBack(ZDecalCallBack*, uint32_t) {}
    void ZProjectMarks::RunMark(int) {}

    // PC 0x4F4E10 / 0x4F4E40.
    void ZProjectMarks::FadeMark(uint32_t mark, float fade)
    {
        IDraw::Instance()->ModifyMark(m_pProjectMarksIds[mark], fade);
    }
    void ZProjectMarks::RemoveMark(uint32_t mark)
    {
        ZASSERT(m_pProjectMarksIds[mark] != 0);
        IDraw::Instance()->RemoveMark(m_pProjectMarksIds[mark]);
        m_pProjectMarksIds[mark] = 0;
    }

    // PC 0x4F5890. Persistent marks still run, but do not enter the fade/remove range.
    void ZProjectMarks::UpdateActiveMarks()
    {
        const uint32_t write = m_lWriteCount;
        const uint32_t read = m_lReadCount;
        int32_t count = static_cast<int32_t>(write - read);
        if (count < 0)
            count += m_lMaxNrMarks;
        const uint32_t persistentBegin = count > static_cast<int32_t>(m_lMaxPersistentMarks)
            ? (write - m_lMaxPersistentMarks) & (m_lMaxNrMarks - 1) : read;

        const auto frameAt = [](int32_t time)
        {
            return static_cast<int32_t>((61440LL * time) >> 10) >> 10;
        };
        const int32_t now = g_pSysInterface->FrameTime.secs;
        m_lFrameCount = frameAt(now);
        const int32_t removeBefore = frameAt(now - static_cast<int32_t>(m_fRemove * 1024.0f));
        while (m_lReadCount != m_lWriteCount && m_lReadCount != persistentBegin)
        {
            const uint32_t mark = m_pActivePrims[m_lReadCount];
            if (m_pStartFrame[mark] == 0)
                m_pStartFrame[mark] = m_lFrameCount;
            if (m_pStartFrame[mark] > removeBefore)
                break;
            ZASSERT(m_lNrRemove < m_lMaxNrMarks);
            m_pRemovePrims[m_lNrRemove++] = mark;
            RemoveMark(mark);
            m_lReadCount = (m_lReadCount + 1) & (m_lMaxNrMarks - 1);
        }

        const int32_t fadeBefore = frameAt(now - static_cast<int32_t>(m_fFade * 1024.0f));
        const int32_t fadeFrames = removeBefore - fadeBefore;
        uint32_t cursor = m_lReadCount;
        while (cursor != m_lWriteCount && cursor != persistentBegin)
        {
            const uint32_t mark = m_pActivePrims[cursor];
            cursor = (cursor + 1) & (m_lMaxNrMarks - 1);
            RunMark(mark);
            if (m_pStartFrame[mark] == 0)
                m_pStartFrame[mark] = m_lFrameCount;
            if (m_pStartFrame[mark] <= fadeBefore)
                FadeMark(mark, static_cast<float>(m_pStartFrame[mark] - fadeBefore) *
                    (1.0f / static_cast<float>(fadeFrames)));
        }
        while (cursor != m_lWriteCount)
        {
            RunMark(m_pActivePrims[cursor]);
            cursor = (cursor + 1) & (m_lMaxNrMarks - 1);
        }
    }

    // PC 0x4F4E80. True when enough time has passed since the last seeable decal and
    // stamps the current frame time.
    bool ZProjectMarks::IsTimeForSeeableDecal()
    {
        const TIMETYPE secs = g_pSysInterface->FrameTime;
        // PC 0x4F4E80 compares the low dword of __ftol2's signed 64-bit result.
        const double ticks = static_cast<double>(m_fTimeBetweenVisibleMarks) * TIMETYPE::kTicksPerSecond;
        constexpr int64_t integerIndefinite = (std::numeric_limits<int64_t>::min)();
        constexpr double minInt64 = static_cast<double>(integerIndefinite);
        constexpr double maxInt64Exclusive = -minInt64;
        // x87 FISTP yields integer-indefinite on NaN/overflow; +2^63 is outside int64_t.
        int64_t truncated = integerIndefinite;
        if (ticks >= minInt64 && ticks < maxInt64Exclusive)
            truncated = static_cast<int64_t>(ticks);
        const int32_t interval = std::bit_cast<int32_t>(static_cast<uint32_t>(truncated));
        const int32_t elapsed = std::bit_cast<int32_t>(
            static_cast<uint32_t>(secs.secs) - static_cast<uint32_t>(m_ttLastSeeableDecal.secs));
        if (elapsed < interval)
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
