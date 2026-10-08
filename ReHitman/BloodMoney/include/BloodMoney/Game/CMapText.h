#pragma once

#include <BloodMoney/Game/CMapIconDraw.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/ZSTL/ZBitfield.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Hitman
{
    enum EIconAlignment : uint32_t
    {
        center = 0,
        left = 1,
        right = 2,
        top = 3,
        bottom = 4,
        left_legend = 5,
    };

    class CMapText : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CMapText, ZGEOM, MapText, 0, 0);

        CMapText();
        ~CMapText() override = default;

        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void Show(bool visible);
        void GetColor(uint32_t& color);
        void SetColor(const uint32_t& color);
        void GetAnimation(Glacier::ZBitfield<EAnimMode>& animation);
        void SetAnimation(const Glacier::ZBitfield<EAnimMode>& animation);
        void GetLocaleId(Glacier::ZRTString& localeId);
        void SetLocaleId(const Glacier::ZRTString& localeId);
        void GetVisible(bool& visible);
        void SetVisible(const bool& visible);
        void GetRotate(bool& rotate);
        void SetRotate(const bool& rotate);
        void GetSize(float& size);
        void SetSize(const float& size);
        void GetAlignment(EIconAlignment& alignment);
        void SetAlignment(const EIconAlignment& alignment);

        SMapText m_TextInstance;
    };

    RE_VERIFY_SIZE(CMapText, 0xC8);
    RE_VERIFY_OFFSET(CMapText, m_TextInstance, 0x30);
}
