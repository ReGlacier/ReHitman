#include <Glacier/Serializer/ZCompressedOutputStream.h>


namespace Glacier
{
    ZCompressedOutputStream::ZCompressedOutputStream(IOutputStream* pStream)
        : m_pStream(pStream)
        , m_Parameters{}
    {
        m_Parameters.next_out = m_Buffer;
        m_Parameters.avail_out = BUFFER_SIZE;
        deflateInit(&m_Parameters, Z_DEFAULT_COMPRESSION);
    }

    ZCompressedOutputStream::~ZCompressedOutputStream()
    {
        Flush(Z_FINISH);
        deflateEnd(&m_Parameters);
    }

    uint32_t ZCompressedOutputStream::Write(const void* pAddr, uint32_t lSize)
    {
        m_Parameters.next_in = reinterpret_cast<Bytef*>(const_cast<void*>(pAddr));
        m_Parameters.avail_in = lSize;
        while (m_Parameters.avail_in != 0)
            Flush(Z_NO_FLUSH);
        return lSize;
    }

    void ZCompressedOutputStream::Flush(int iMode)
    {
        int result;
        do
        {
            result = deflate(&m_Parameters, iMode);
            const uint32_t bytes = BUFFER_SIZE - m_Parameters.avail_out;
            if (bytes != 0)
                m_pStream->Write(m_Buffer, bytes);
            m_Parameters.next_out = m_Buffer;
            m_Parameters.avail_out = BUFFER_SIZE;
        }
        while (iMode == Z_FINISH && result != Z_STREAM_END);
    }
}
