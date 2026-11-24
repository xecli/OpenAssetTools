#pragma once

#include <bit>
#include <cstdint>

namespace IW5Xenon
{
    // Source-file state: the live game resets its count after loading and
    // selects one SoundFile variant. Editors must retain the original flags.
    class FileLanguageContext
    {
    public:
        explicit constexpr FileLanguageContext(const std::uint32_t flags)
            : m_flags(flags)
        {
        }

        [[nodiscard]] constexpr std::uint32_t Flags() const
        {
            return m_flags;
        }

        [[nodiscard]] constexpr unsigned VariantCount() const
        {
            return std::popcount(m_flags & 0x7FFFu);
        }

    private:
        std::uint32_t m_flags;
    };
} // namespace IW5Xenon
