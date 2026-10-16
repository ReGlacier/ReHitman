#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/PF4/PF4.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/ZSTL/ZMath.h>


namespace Glacier
{
	struct ISerializerStream;
}

namespace Glacier::PF4
{
	struct ZPath
	{
		ZPath();
		ZPath(ZDataRef* pDataRef, int iMaxLen);
		void Clear();
		ZDataRef AddVertex(const float* pvPos);
		void AddRef(ZDataRef rRef);
		void GetPosition(int iPathEntryIndex, ZVector3& vPosition) const;
		bool GetNormal(int iPathEntryIndex, ZVector3& vNormal) const;
		float GetDistanceFromStart(int iPathEntryIndex) const;
		bool PositionAtDistance(float distance, ZVector3& position); // PC 0x4D92A0
		int GetAction(int iPos) const;
		bool CutAtDistance(float fDistance);
		void GetEndPosition(ZVector3& vPosition) const;
		void LoadSave(ISerializerStream& stream, bool bSaving);

		ZDataRef* m_pathIdx;
		int m_iMaxSize;
		ZVector3 m_Vertices[4];
		int m_CustomVertices;
		ZInterface* m_PathFinder;
		int m_Size;
		float m_Cost;
	};
	RE_VERIFY_SIZE(ZPath, 0x48);
}
