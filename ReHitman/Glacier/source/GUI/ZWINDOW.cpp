#include <Glacier/Gui/ZWINDOW.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>


namespace Glacier
{
    ZWINDOW::ZWINDOW(const char* psName, ZBaseGeom* pBaseGeom)
        : ZWINGROUP(psName, pBaseGeom)
        , m_rDefaultFocus(0)
    {
    }

    ZWINDOW::~ZWINDOW() = default;

    const RTP::ZPropertyInfo& ZWINDOW::GetProperties() const
    {
        return ZWINDOW::Info;
    }

    uint32_t ZWINDOW::GetObjectId() const
    {
        return ZWINDOW::m_Id;
    }

    void ZWINDOW::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZWINDOW::m_Id;
        mask = ZWINDOW::m_Mask;
    }

    ZGEOMCLASSINFO* ZWINDOW::GetOldClassInfo() const
    {
        return ZWINDOW::m_OldClassInfo;
    }

    void ZWINDOW::ClassInit2()
    {
        // VERIFIED WITH PC AT 0x55B7A0
        ZGEOM::ClassInit2();
        if (GetSystem())
        {
            if (!Parent()->IsDerivedFrom<ZWINGROUP>())
                GetSystem()->AttachGeom(this, true);
            if ((BaseGeom()->Control() & 0x800) == 0)
            {
                if (auto* focus = GetDefaultFocus())
                    GetSystem()->SetFocusedControl(focus);
            }
        }
        else
        {
            ZGEOM::Delete();
        }
    }

    void ZWINDOW::Hide(bool hide)
    {
        // VERIFIED WITH PC AT 0x55B830
        ZGEOM::Hide(hide);
        if (!hide)
        {
            if (auto* focus = GetDefaultFocus())
                GetSystem()->SetFocusedControl(focus);
            return;
        }
        auto* focus = GetSystem()->GetFocusedControl();
        for (ZGEOM* owner = focus; owner; owner = owner->Parent())
        {
            if (owner == this)
            {
                GetSystem()->ReleaseFocusedControl(focus, true);
                return;
            }
        }
    }

    ZWINDOWS* ZWINDOW::GetSystem()
    {
        if (m_rWindows)
            return static_cast<ZWINDOWS*>(ZGEOM::RefToPtr(m_rWindows));

        int windowsRef = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rWindows", &windowsRef);
        return static_cast<ZWINDOWS*>(ZGEOM::RefToPtr(static_cast<ZREF>(windowsRef)));
    }

    bool ZWINDOW::WndMessage(struct ZWMEVENT* event)
    {
        switch (event->Message)
        {
            case ZWM_WINDOWOPEN:
                OnWindowOpen(event->Param1, event->Param2 != 0);
                return true;
            case ZWM_WINDOWCLOSE:
                OnWindowClose(event->Param1, event->Param2 != 0);
                return true;
            default:
                return false;
        }
    }

    void ZWINDOW::OnWindowOpen(uint32_t, bool)
    {
        // VERIFIED WITH PC AT 0x55B720
        Hide(false);
    }

    void ZWINDOW::OnWindowClose(uint32_t, bool)
    {
        // VERIFIED WITH PC AT 0x55B8C0
        auto* focus = GetSystem()->GetFocusedControl();
        for (ZGEOM* owner = focus; owner; owner = owner->Parent())
        {
            if (owner == this)
            {
                GetSystem()->ReleaseFocusedControl(focus, false);
                break;
            }
        }
        Hide(true);
    }

    ZWINGROUP* ZWINDOW::GetDefaultFocus()
    {
        return static_cast<ZWINGROUP*>(ZGEOM::RefToPtr(m_rDefaultFocus));
    }

    void ZWINDOW::SetDefaultFocus(ZWINGROUP* pWinGroup)
    {
        m_rDefaultFocus = pWinGroup->GetRef();
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> Windows
        {
            .m_Node = { .m_Next = nullptr, .m_Name = "m_rWindows", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWINDOW, m_rWindows))
        };

        static RTP::ZDataProperty<ZGEOMREF> DefaultFocus
        {
            .m_Node = { .m_Next = Windows, .m_Name = "m_rDefaultFocus", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWINDOW, m_rDefaultFocus))
        };
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZWINDOW,
        ZWINGROUP,
        0x009A2F18,
        "ZWINDOW",
        0x00780084,
        cProperties::DefaultFocus,
        0x00815858,
        0x009A2EC8,
        0x009A2ECC
    );
#   pragma endregion
}
