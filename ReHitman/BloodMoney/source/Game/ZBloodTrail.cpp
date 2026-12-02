#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    ZBloodTrail::ZBloodTrail(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom)
        , m_bIsRegistered(false)
    {
    }

    ZBloodTrail::~ZBloodTrail() = default;

    const Glacier::RTP::ZPropertyInfo& ZBloodTrail::GetProperties() const
    {
        return Info;
    }

    uint32_t ZBloodTrail::GetObjectId() const
    {
        return m_Id;
    }

    void ZBloodTrail::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZBloodTrail::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    void ZBloodTrail::ClassInit()
    {
    }

    void ZBloodTrail::ClassInit2()
    {
        auto* parent = BaseGeom()->Parent();
        if (!parent->Active())
            parent->MakeActive();
        MakeActive();
    }

    void ZBloodTrail::PostClassInit2()
    {
        if (!m_bIsRegistered)
        {
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pTrailControl->RegisterItem(this);
            m_bIsRegistered = true;
        }
    }

    void ZBloodTrail::CopyData(const Glacier::ZGEOM* source)
    {
        Glacier::ZGEOM::CopyData(source);
    }

    ZTrailControl::ZTrailControl()
        : m_ElementCount(0)
        , m_currentTrail(-1)
        , m_currentElement(0)
        , m_currentReadTrail(0)
        , m_currentReadElement(0)
    {
        for (int trail = 0; trail < 5; ++trail)
        {
            for (int element = 0; element < 5; ++element)
            {
                m_pTrails[trail][element] = nullptr;
                m_bActiveElements[trail][element] = false;
                m_bDecalIndex[trail][element] = 0;
            }
            m_bActiveTrails[trail] = false;
        }
    }

    ZTrailControl::~ZTrailControl() = default;

    void ZTrailControl::RegisterItem(ZBloodTrail* item)
    {
        const int count = static_cast<int8_t>(m_ElementCount);
        const int trail = count / 5;
        const int element = count % 5;
        if (trail < 5 && element < 5)
        {
            ZASSERT(element >= 0);
            ZASSERT(trail >= 0);
            ZASSERT(!m_pTrails[trail][element]);
            m_pTrails[trail][element] = item;
            ++m_ElementCount;
        }
    }

    int ZTrailControl::GetElementByPointer(ZBloodTrail* item)
    {
        for (int trail = 0; trail < 5; ++trail)
        {
            for (int element = 0; element < 5; ++element)
            {
                if (m_pTrails[trail][element] == item)
                {
                    m_currentReadTrail = trail;
                    m_currentReadElement = element;
                    return element;
                }
            }
        }
        return -1;
    }

    int ZTrailControl::GetTrailByPointer(ZBloodTrail* item)
    {
        int result = -1;
        for (int trail = 0; trail < 5; ++trail)
        {
            for (int element = 0; element < 5; ++element)
            {
                if (m_pTrails[trail][element] == item)
                {
                    result = trail;
                    break;
                }
            }
        }
        return result;
    }

    ZBloodTrail* ZTrailControl::GetNextElementInTrail()
    {
        ++m_currentReadElement;
        if (m_currentReadElement < 5 && m_bActiveElements[m_currentReadTrail][m_currentReadElement])
            return m_pTrails[m_currentReadTrail][m_currentReadElement];
        return nullptr;
    }

    void ZTrailControl::NextTrail()
    {
        if (++m_currentTrail >= 5)
            m_currentTrail = 0;
        m_currentElement = 0;
        for (int element = 0; element < 5; ++element)
            DeactivateElement(m_currentTrail, element);
    }

    bool ZTrailControl::NextElement()
    {
        if (m_currentElement >= 5)
            return false;
        ++m_currentElement;
        return true;
    }

    void ZTrailControl::DeactivateElement(int trail, int element)
    {
        m_bActiveElements[trail][element] = false;
        auto* item = m_pTrails[trail][element];
        auto* checkVisible = Glacier::ZCheckVisible::m_pCheckVisible;
        const auto seeableId = checkVisible->FindSeeableID(item);
        if (seeableId != 0xFF)
            checkVisible->RemoveSeeable(seeableId);
        item->MakeInactive();
    }

    void ZTrailControl::DeactivateTrail(ZBloodTrail* item)
    {
        const int trail = GetTrailByPointer(item);
        if (trail != -1)
            DeactivateTrail(trail);
    }

    void ZTrailControl::DeactivateTrail(int trail)
    {
        m_bActiveTrails[trail] = false;
        for (int element = 0; element < 5; ++element)
            DeactivateElement(trail, element);
    }

    namespace cBloodTrailProperties
    {
        // PC 0x808420..0x80845C: encoded offsets are relative to ZSerializableBase (+4).
        static Glacier::RTP::ZDataProperty<bool> IsRegistered
        {
            .m_Node = {
                .m_Next = nullptr,
                .m_Name = nullptr,
                .m_Filter = 2
            },
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZBloodTrail, m_bIsRegistered)
        };

        static Glacier::RTP::ZDataProperty<int> ElementNr
        {
            .m_Node = {
                .m_Next = IsRegistered,
                .m_Name = nullptr,
                .m_Filter = 2
            },
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZBloodTrail, m_iElementNr)
        };

        static Glacier::RTP::ZDataProperty<int> TrailIndex
        {
            .m_Node = {
                .m_Next = ElementNr,
                .m_Name = nullptr,
                .m_Filter = 2
            },
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZBloodTrail, m_iTrailIndex)
        };
    }

    STATIC_CLASS_VAR_IMPL(ZBloodTrail, const char*, FactoryName, 0x78CFC4, "ZBloodTrail");
    STATIC_CLASS_VAR_IMPL(ZBloodTrail, Glacier::RTP::ZPropertyInfo, Info, 0x80845C,
        (Glacier::RTP::ZPropertyInfo{cBloodTrailProperties::TrailIndex, &Glacier::ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZBloodTrail, 0x9B0750, 0x9B0754);
    REGISTER_GLACIER_GEOM_CLASS(ZBloodTrail, ZSTDOBJ, 0x200456u, 0x9B07A0);
}
