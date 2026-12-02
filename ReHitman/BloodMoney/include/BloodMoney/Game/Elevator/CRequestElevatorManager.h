#pragma once

#include <Glacier/RTP/Base.h>
#include <Glacier/Serializer/ZStructureBase.h>

#include <Glacier/ZREF.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Hitman
{
    struct sRequest : Glacier::ZStructureBase
    {
        STATIC_CLASS_VAR(sRequest, Glacier::RTP::ZPropertyInfo, Info);
        STATIC_CLASS_VAR(sRequest, const char*, FactoryName);

        sRequest();

        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const;

        bool operator==(const sRequest& other) const;

        Glacier::ZREF rRequester;
        Glacier::ZREF rTargetFloor;
        int32_t nDirection;
    };
    RE_VERIFY_SIZE(sRequest, 0xC);

    class CRequestElevatorManager : public Glacier::RTP::cBase
    {
    public:
        STATIC_CLASS_VAR(CRequestElevatorManager, Glacier::RTP::ZPropertyInfo, Info);
        STATIC_CLASS_VAR(CRequestElevatorManager, const char*, FactoryName);

        CRequestElevatorManager();
        ~CRequestElevatorManager() override = default;

        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

        void PlaceActorRequest(Glacier::ZREF rActor, Glacier::ZREF rTargetFloor);
        bool RemoveActorRequest(Glacier::ZREF rActor);
        void RemoveHitmanRequest();
        void PlaceHitmanRequest(Glacier::ZREF rTargetFloor);
        bool GetNextActorRequest(sRequest& request);
        bool GetHitmanRequest(sRequest& request);
        void SetElevatorHouse(Glacier::ZREF rElevatorHouse);
        bool IsHitmanRequestPresent() const;
        bool IsActorRequestPresent() const;

    private:
        int DecideDirection(Glacier::ZREF rRequester) const;

    public:
        Glacier::ZStackArray<50, sRequest> m_RequestArray; // +0x004
        sRequest m_sHitmanRequest;                         // +0x260
        Glacier::ZREF m_rElevatorHouse;                    // +0x26C
    };

    RE_VERIFY_SIZE(CRequestElevatorManager, 0x270);
    RE_VERIFY_OFFSET(CRequestElevatorManager, m_RequestArray, 0x004);
    RE_VERIFY_OFFSET(CRequestElevatorManager, m_sHitmanRequest, 0x260);
    RE_VERIFY_OFFSET(CRequestElevatorManager, m_rElevatorHouse, 0x26C);
}
