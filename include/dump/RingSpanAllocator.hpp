#pragma once

#include <cstddef>

namespace nxextract::dump {

class RingSpanAllocator {
  public:
    void reset(size_t capacity) {
        m_capacity = capacity;
        m_writePos = 0;
        m_readPos = 0;
        m_ringEnd = capacity;
        m_usedBytes = 0;
    }

    bool tryReserve(size_t allocSize, size_t* outOffset) {
        if (allocSize == 0 || allocSize > m_capacity) return false;
        if (m_usedBytes + allocSize > m_capacity) return false;

        if (m_usedBytes == 0) {
            m_writePos = allocSize;
            m_readPos = 0;
            m_ringEnd = m_capacity;
            m_usedBytes = allocSize;
            if (outOffset) *outOffset = 0;
            return true;
        }

        if (m_writePos > m_readPos) {
            if (m_capacity - m_writePos >= allocSize) {
                if (outOffset) *outOffset = m_writePos;
                m_writePos += allocSize;
                m_usedBytes += allocSize;
                return true;
            }
            if (m_readPos >= allocSize) {
                m_ringEnd = m_writePos;
                if (outOffset) *outOffset = 0;
                m_writePos = allocSize;
                m_usedBytes += allocSize;
                return true;
            }
            return false;
        }

        if (m_readPos - m_writePos >= allocSize) {
            if (outOffset) *outOffset = m_writePos;
            m_writePos += allocSize;
            m_usedBytes += allocSize;
            return true;
        }

        return false;
    }

    void release(size_t offset, size_t allocSize) {
        if (allocSize == 0) return;

        if (offset == 0 && m_readPos != 0) {
            m_readPos = 0;
            m_ringEnd = m_capacity;
        }

        m_readPos = offset + allocSize;
        m_usedBytes = (m_usedBytes >= allocSize) ? (m_usedBytes - allocSize) : 0;

        if (m_usedBytes == 0) {
            m_readPos = 0;
            m_writePos = 0;
            m_ringEnd = m_capacity;
        } else if (m_readPos >= m_ringEnd) {
            m_readPos = 0;
            m_ringEnd = m_capacity;
        }
    }

    size_t capacity() const { return m_capacity; }
    size_t usedBytes() const { return m_usedBytes; }

  private:
    size_t m_capacity = 0;
    size_t m_writePos = 0;
    size_t m_readPos = 0;
    size_t m_ringEnd = 0;
    size_t m_usedBytes = 0;
};

}
