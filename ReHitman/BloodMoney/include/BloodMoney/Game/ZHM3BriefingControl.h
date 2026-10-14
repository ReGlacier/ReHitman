#pragma once

#include <Glacier/GlacierFWD.h>

namespace Hitman
{
    struct SBriefObjective
    {
        int m_field0;
        int m_field4;
        int m_field8;
        int m_fieldC;
        int m_field10;
        int m_field14;
    }; //size 0x18

    class ZHM3BriefingControl
    {
    public:
        ZHM3BriefingControl();
        ~ZHM3BriefingControl();
        virtual void LoadSave(Glacier::ISerializerStream& stream, bool saving);

    public: //api
        void CompleteObjective(int iObjectiveId, bool bShowOSDNotification);
        void UnCompleteObjective(int objectiveId);
        void HideObjective(int objectiveId);
        void UnHideObjective(int objectiveId);
        bool ObjectiveExists(int objectiveId, bool includeHidden);
        bool ObjectiveExists(int objectiveId, int level, bool includeHidden);
        bool IsObjectiveCompleted(int objectiveId);
        void ChangeObjectiveText(int objectiveId, const char* text);
        void ClearChangedObjectiveText(int objectiveId);
        void ChangeObjectivePath(int objectiveId, const char* path);
        void ClearChangedObjectivePath(int objectiveId);
        void PlaySpeech(bool bRegisterSpeechAsSpoken);
        void StopSpeech();

    public: // members
        char* m_aszChangedObjectiveTexts[6]; //0x0004
        char* m_aszChangedObjectivePaths[6]; //0x001C
        uint32_t m_aiSoundRefs[12]; //0x0034
        int8_t m_iSpeaking; //0x0064
        int8_t m_iCurrentSpeechIdx; //0x0065
        int8_t m_iCurrentHint; //0x0066
        int8_t m_PAD67; //0x0067
        float m_fCurrentLength; //0x0068
        float m_fStartTime; //0x006C
        bool m_bSpoken; //0x0070
        int8_t m_lObjectiveHiddenFlags; //0x0071
        int8_t m_lObjectiveCompletedFlags; //0x0072
        uint8_t m_PAD73; //0x0073
    };

    static_assert(sizeof(ZHM3BriefingControl) == 116, "Bad size of ZHM3BriefingControl");
}