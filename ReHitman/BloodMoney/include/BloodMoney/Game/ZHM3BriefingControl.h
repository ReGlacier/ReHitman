#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ReGlacier.h>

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
        bool HintExists(int hintId);
        int8_t GetNumberOfTargetObjectives(int level);
        void HideInitialObjectives();
        void ChangeObjectiveText(int objectiveId, const char* text);
        void ClearChangedObjectiveText(int objectiveId);
        const char* GetChangedObjectiveText(int objectiveId);
        void ChangeObjectivePath(int objectiveId, const char* path);
        void ClearChangedObjectivePath(int objectiveId);
        const char* GetChangedObjectivePath(int objectiveId);
        void PlaySpeech(bool bRegisterSpeechAsSpoken);
        void StopSpeech();
        void Update();
        const char* GetBriefingSpeechText(int8_t speechId);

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

    RE_VERIFY_SIZE(ZHM3BriefingControl, 0x74);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_aszChangedObjectiveTexts, 0x04);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_aszChangedObjectivePaths, 0x1C);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_aiSoundRefs, 0x34);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_iSpeaking, 0x64);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_iCurrentSpeechIdx, 0x65);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_iCurrentHint, 0x66);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_fCurrentLength, 0x68);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_fStartTime, 0x6C);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_bSpoken, 0x70);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_lObjectiveHiddenFlags, 0x71);
    RE_VERIFY_OFFSET(ZHM3BriefingControl, m_lObjectiveCompletedFlags, 0x72);
}