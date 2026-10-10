#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Serializer/IOutputStream.h>
#include <zlib.h>

namespace Glacier
{
    struct ZCompressedOutputStream : public IOutputStream
    {
        static constexpr uint32_t BUFFER_SIZE = 0x1000;

        explicit ZCompressedOutputStream(IOutputStream* pStream);
        ~ZCompressedOutputStream() override;
        uint32_t Write(const void* pAddr, uint32_t lSize) override;

    private:
        void Flush(int iMode);

        IOutputStream* m_pStream;
        uint8_t m_Buffer[BUFFER_SIZE];
        z_stream m_Parameters;
    };
}
