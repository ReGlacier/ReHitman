#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <BloodMoney/Game/UI/CMenuWindow.h>


namespace Glacier
{
   	class ZFRAME;
	class ZCHAROBJ;
	class ZDebugInt;

	extern int32_t g_iPlayerGodMode;
	extern ZDebugInt g_lInvisible;
}

namespace Hitman
{
	enum ECheatType
	{
		ct_btoggle = 0,
		ct_ftoggle = 1,
		ct_fvalue = 2,
		ct_fivalue = 3,
		ct_oneshot = 4,
		ct_console = 5, // PS2 only ; Maybe in Hitman Contracts still in use?
		ct_ivalue = 6,
		ct_uvartoggle = 7,
		ct_timemult = 8,
	};

	class ZCheatMenu : public CMenuWindow
	{
	public:
		//types
		struct SCheat
		{
			ECheatType eCheatType;
			const char* szDisplayName;
			union
			{
				const char* szCommand;
				float* pFloat;
				bool* pBool;
				int32_t* pInt;
				void* pUvarInt;
				void        (__cdecl* pFn)();
				uint32_t    _Dummy;
			};
		};
		RE_VERIFY_SIZE(SCheat, 0xC);

		DECLARE_ROUT_CLASS(ZCheatMenu);

		ZCheatMenu();
		~ZCheatMenu() override;
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
		EEventPriority GetEventPriority() override;
		void Init() override;
		void FrameUpdate() override;
		int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
		bool OnKeyDown(uint32_t key) override;
		bool OnKeyPress(uint32_t key) override;
		bool OnWindowOpen(uint32_t window, bool push) override;
		bool OnWindowClose(uint32_t window, bool pop) override;

		void Initialize();
		void LoadInit();
		void Execute(int index, int direction);
		void Draw(Glacier::ZDrawBuffer* buffer, Glacier::ZCameraSpace* camera,
			const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& position);

		// data (total size 0x78, base size 0x44)
		Glacier::ZCHAROBJ* m_pText;
		Glacier::ZFRAME* m_pFrame1;
		Glacier::ZFRAME* m_pFrame2;
		int32_t m_iSelected;
		Glacier::ZMSGID m_msgOpen;
		int32_t m_iExitCountdown;
		Glacier::REFTAB m_rtCommands;
	};
	RE_VERIFY_SIZE(ZCheatMenu, 0x78);
	RE_VERIFY_OFFSET(ZCheatMenu, m_pText, 0x44);
	RE_VERIFY_OFFSET(ZCheatMenu, m_pFrame1, 0x48);
	RE_VERIFY_OFFSET(ZCheatMenu, m_pFrame2, 0x4C);
	RE_VERIFY_OFFSET(ZCheatMenu, m_iSelected, 0x50);
	RE_VERIFY_OFFSET(ZCheatMenu, m_msgOpen, 0x54);
	RE_VERIFY_OFFSET(ZCheatMenu, m_iExitCountdown, 0x58);
	RE_VERIFY_OFFSET(ZCheatMenu, m_rtCommands, 0x5C);

	extern int32_t g_lShowOsd;
	extern int32_t g_lShowEnemyVision;
}
