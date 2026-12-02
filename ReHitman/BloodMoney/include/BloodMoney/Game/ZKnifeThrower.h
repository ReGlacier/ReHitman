#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/CBaseEvent.h>

namespace Hitman
{
	struct ZKnifeThrower : public Glacier::CBaseEvent<Glacier::ZGEOM>
	{
	public:
		DECLARE_ROUT_CLASS(ZKnifeThrower, ZGEOM, KnifeThrower, 48, 0);

		ZKnifeThrower();
		~ZKnifeThrower() override;
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
		static Glacier::RTP::cNode* PropertyList(); // registration glue; no instance/vtable entry
		void Init() override;
		void FrameUpdate() override;

		// PC 0x5BEAC0. The argument is an item (GetItemTemplate is required).
		static int32_t ActivateRigidBody(Glacier::ZItem* pItem);

		// PC 0x5BEC60
		void InitializeThrow(const Glacier::ZVector3& vTarget);

		Glacier::ZVector3 m_vDirection;
		Glacier::ZREF m_rOwner;
		float m_fMoveAngle;
		float m_fMoveStep;
		Glacier::ZVector3 m_vTarget;
		Glacier::ZVector3 m_vStartPos;

		// Float offset into the local matrix: 6 = X axis, 3 = Y axis.
		uint8_t m_iSpinAxisOffset;
		RE_ADD_PADDING(3);
		Glacier::ZGEOM* m_pCrowd; // scene-owned ZHFlow, serialized as ZGEOM*
	}; // size is 0x68
	RE_VERIFY_SIZE(ZKnifeThrower, 0x68);
	RE_VERIFY_OFFSET(ZKnifeThrower, m_vDirection, 0x30);
	RE_VERIFY_OFFSET(ZKnifeThrower, m_rOwner, 0x3C);
	RE_VERIFY_OFFSET(ZKnifeThrower, m_fMoveAngle, 0x40); // launch angle, radians
	RE_VERIFY_OFFSET(ZKnifeThrower, m_fMoveStep, 0x44); // elapsed ballistic time
	RE_VERIFY_OFFSET(ZKnifeThrower, m_vTarget, 0x48);
	RE_VERIFY_OFFSET(ZKnifeThrower, m_vStartPos, 0x54);
	RE_VERIFY_OFFSET(ZKnifeThrower, m_iSpinAxisOffset, 0x60);
	RE_VERIFY_OFFSET(ZKnifeThrower, m_pCrowd, 0x64);
}