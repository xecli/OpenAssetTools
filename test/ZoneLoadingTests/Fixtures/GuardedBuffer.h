#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace test_fixture
{
    // Holds bytes that end exactly at an inaccessible page, so reading past the end faults.
    class GuardedBuffer
    {
    public:
        explicit GuardedBuffer(const std::vector<uint8_t>& bytes)
        {
            const auto pageSize = PageSize();
            const auto dataPages = (bytes.size() + pageSize - 1u) / pageSize;
            m_size = (dataPages + 1u) * pageSize;
#ifdef _WIN32
            m_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, m_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
            if (!m_base)
                throw std::runtime_error("VirtualAlloc failed");
            DWORD oldProtect;
            if (!VirtualProtect(m_base + dataPages * pageSize, pageSize, PAGE_NOACCESS, &oldProtect))
                throw std::runtime_error("VirtualProtect failed");
#else
            void* base = mmap(nullptr, m_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (base == MAP_FAILED)
                throw std::runtime_error("mmap failed");
            m_base = static_cast<uint8_t*>(base);
            if (mprotect(m_base + dataPages * pageSize, pageSize, PROT_NONE) != 0)
                throw std::runtime_error("mprotect failed");
#endif
            m_data = m_base + dataPages * pageSize - bytes.size();
            if (!bytes.empty())
                std::memcpy(m_data, bytes.data(), bytes.size());
        }

        ~GuardedBuffer()
        {
#ifdef _WIN32
            VirtualFree(m_base, 0, MEM_RELEASE);
#else
            munmap(m_base, m_size);
#endif
        }

        GuardedBuffer(const GuardedBuffer& other) = delete;
        GuardedBuffer(GuardedBuffer&& other) noexcept = delete;
        GuardedBuffer& operator=(const GuardedBuffer& other) = delete;
        GuardedBuffer& operator=(GuardedBuffer&& other) noexcept = delete;

        [[nodiscard]] const uint8_t* Data() const
        {
            return m_data;
        }

    private:
        static size_t PageSize()
        {
#ifdef _WIN32
            SYSTEM_INFO info;
            GetSystemInfo(&info);
            return info.dwPageSize;
#else
            return static_cast<size_t>(sysconf(_SC_PAGESIZE));
#endif
        }

        uint8_t* m_base = nullptr;
        uint8_t* m_data = nullptr;
        size_t m_size = 0u;
    };
} // namespace test_fixture
