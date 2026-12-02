#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZSaveGameCountTextBlock : public Glacier::ZTextBlock
    {
    public:
        ZSaveGameCountTextBlock();
        void Update(bool bForce) override;
        void SetText() override;

    private:
        int GetSaveGameCount() const;

    public:
        int m_iLastSaveGameCount; // +0x80
    };

    RE_VERIFY_SIZE(ZSaveGameCountTextBlock, 0x84);
    RE_VERIFY_OFFSET(ZSaveGameCountTextBlock, m_iLastSaveGameCount, 0x80);
}
