#pragma once
#include <BloodMoney/Game/UI/ZSimpleDisplay.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Glacier { class ZWINPIC; }
namespace Hitman
{
    // PC adds the saved-time word absent from PS2's 0x20C record.
    struct SInfoRecord
    {
        int32_t m_eType;
        char m_pText[512];
        uint32_t m_iSRef;
        int32_t m_eActiveOsdElement;
        float m_fSavedTime;
    };
    RE_VERIFY_SIZE(SInfoRecord, 0x210);
    using SInfoHistory = Glacier::ZStackArrayInsert<30, SInfoRecord, Glacier::TIMETYPE>;
    RE_VERIFY_SIZE(SInfoHistory, 0x3E5C);

    // PC 0x6703B0 allocates 0x3F24; do not import PS2's 0x3EAC offsets.
    class ZInfoDisplay : public ZSimpleDisplay
    {
    public:
        DECLARE_ROUT_CLASS(ZInfoDisplay);

        enum eInfoType : int32_t { INFO, WARNING, HINT };

        ZInfoDisplay();
        ~ZInfoDisplay() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        void Init2() override;
        void FrameUpdate() override;
        bool AllClear() override;
        using ZSimpleDisplay::Draw;
        void Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
            const Glacier::ZMat3x3& transform, const Glacier::ZVector3& position, char drawMode);
        void ShowTickoffMark(bool show, float displayTime);
        void ShowExclamationMark(bool show, float displayTime, bool playSound);
        void AddInfo(const char* message, float displayTime, bool playSound);
        void AddWarning(const char* message, float displayTime, bool playSound);
        void AddHint(const char* message, float displayTime, bool addToQueue,
            int activeOsdElement, bool notify, const char* tutorialId);
        void Add(const char* prefix, const char* message, float displayTime,
            eInfoType type, int activeOsdElement, bool notify, const char* tutorialId);

        const char* m_sInfoStr;
        const char* m_sWarningStr;
        const char* m_sHintStr;
        SInfoHistory m_InfoHistory;
        Glacier::ZWINPIC* m_pSymbol;
        Glacier::ZWINPIC* m_pTickoffMark;
        bool m_bAddToQueue;
        RE_ADD_PADDING(3);
        float m_fTickOffTargetVisibility;
        float m_fTickOffVisibility;
        float m_fTickOffDisplayTime;
        float m_fTickOffShowTime;
        float m_fExclamationTargetVisibility;
        float m_fExclamationVisibility;
        float m_fExclamationDisplayTime;
        float m_fExclamationShowTime;
        bool m_bTickOffFadingIn;
        bool m_bTickOffFadingOut;
        bool m_bExclamationFadingIn;
        bool m_bExclamationFadingOut;
        bool m_bIsShowingText;
        RE_ADD_PADDING(3);
        Glacier::ZREF m_rSymbol;
        Glacier::ZREF m_rTickoffMark;
    };
    RE_VERIFY_SIZE(ZInfoDisplay, 0x3F24);
    RE_VERIFY_OFFSET(ZInfoDisplay, m_fTickOffTargetVisibility, 0x3EF4);
    RE_VERIFY_OFFSET(ZInfoDisplay, m_fTickOffVisibility, 0x3EF8);
    RE_VERIFY_OFFSET(ZInfoDisplay, m_fTickOffDisplayTime, 0x3EFC);
    RE_VERIFY_OFFSET(ZInfoDisplay, m_fTickOffShowTime, 0x3F00);
    RE_VERIFY_OFFSET(ZInfoDisplay, m_bTickOffFadingIn, 0x3F14);
}
