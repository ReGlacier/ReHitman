#include <BloodMoney/Game/UI/Elements/ZStatCareerEarningTable.h>

#include <cstdlib>

namespace Hitman
{
    ZStatCareerEarningTable::ZStatCareerEarningTable()
        : m_iSortColumn(0)
    {
    }

    void ZStatCareerEarningTable::GetColumnTitle(int iColumn, Glacier::zstring& rText)
    {
        switch (iColumn)
        {
        case 0: rText = Glacier::zstring("Rank"); break;
        case 1: rText = Glacier::zstring("Earnings"); break;
        case 2: rText = Glacier::zstring("GamerTag"); break;
        default: rText = Glacier::zstring("Unknown"); break;
        }
    }

    void ZStatCareerEarningTable::Begin()
    {
        if (m_Entries.empty())
        {
            const char* names[] = {
                "Peter Marino", "Morten Larsen", "Henrik Edwards", "Peter A.", "Micky Mouse"
            };
            for (const char* name : names)
            {
                SEarningEntry entry;
                entry.m_sGamerTag = name;
                entry.m_iRank = static_cast<uint32_t>(std::rand() % 100);
                entry.m_iEarnings = static_cast<uint32_t>(std::rand());
                // PC stamps this on every row before sorting; initialize before copying, too.
                entry.m_iSortColumn = m_iSortColumn;
                m_Entries.push_back(entry);
            }
            m_Player.m_sGamerTag = "Lars Piester";
            m_Player.m_iRank = static_cast<uint32_t>(std::rand() % 100);
            m_Player.m_iEarnings = static_cast<uint32_t>(std::rand());
        }

        for (auto& entry : m_Entries)
            entry.m_iSortColumn = m_iSortColumn;

        if (!m_Entries.empty())
        {
            stlp::sort(m_Entries.begin(), m_Entries.end(), [](const SEarningEntry& lhs, const SEarningEntry& rhs)
            {
                switch (lhs.m_iSortColumn)
                {
                case 0: return lhs.m_iRank < rhs.m_iRank;
                case 1: return lhs.m_iEarnings < rhs.m_iEarnings;
                case 2: return lhs.m_sGamerTag < rhs.m_sGamerTag;
                default: return false;
                }
            });
        }
    }

    void ZStatCareerEarningTable::End()
    {
    }

    void ZStatCareerEarningTable::GetCellText(int iRow, int iColumn, Glacier::zstring& rText)
    {
        const auto& entry = m_Entries[iRow];
        switch (iColumn)
        {
        case 0:
            rText.format("%d", static_cast<int32_t>(entry.m_iRank));
            break;
        case 1:
            rText.format("$%d", static_cast<int32_t>(entry.m_iEarnings));
            break;
        case 2:
            rText = Glacier::zstring(entry.m_sGamerTag.data(), static_cast<uint32_t>(entry.m_sGamerTag.size()));
            break;
        default:
            break;
        }

    }

    void ZStatCareerEarningTable::SelectRow(int iColumn)
    {
        m_iSortColumn = iColumn;
    }

    void ZStatCareerEarningTable::Setup()
    {
    }

    void ZStatCareerEarningTable::GetSize(int& iNumOfRows, int& iNumOfColumns)
    {
        iNumOfRows = 5;
        iNumOfColumns = 3;
    }
}
