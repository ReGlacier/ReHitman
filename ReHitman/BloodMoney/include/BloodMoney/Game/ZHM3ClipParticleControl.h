#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Geom/ZAllocMany.h>
#include <cstdint>

namespace Hitman
{
	class ZHM3ItemWeapon;

	class ZHM3ClipParticleControl : public Glacier::ZAllocMany
	{
	public:
		DECLARE_GEOM_CLASS(ZHM3ClipParticleControl, 0x10044Eu);

		ZHM3ClipParticleControl(const char* name, Glacier::ZBaseGeom* baseGeom);
		~ZHM3ClipParticleControl() override;
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
		uint32_t GetObjectId() const override;
		void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
		Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
		void ClassInit() override;

		// PC 0x64CED0. Actor owners must be in view and within 2000 units of the player.
		// Velocity uses pos + speed*scale (1.3 for a six-shooter, 5.0 otherwise).
		void SpawnClipAtMatPosSpeed(const Glacier::ZMat3x3& mat, const Glacier::ZVector3& pos,
			const Glacier::ZVector3& speed, ZHM3ItemWeapon* pWeapon, bool bSixShooter);

		uint32_t m_iClipNr;
	};
	RE_VERIFY_SIZE(ZHM3ClipParticleControl, 0x6C);
	RE_VERIFY_OFFSET(ZHM3ClipParticleControl, m_iClipNr, 0x68);
}
