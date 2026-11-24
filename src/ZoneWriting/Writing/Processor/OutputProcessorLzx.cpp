#include "OutputProcessorLzx.h"

#include "Writing/WritingException.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <queue>
#include <stdexcept>
#include <vector>

// LZX encoder for the XMem frame format read by thirdparty/lzx (lzx_init_xmem)
// and by the Xbox 360 XMemDecompress. Each 32 KiB frame is one LZX block, so
// every frame starts a fresh bitstream at a block boundary; matches never run
// past the frame but may reach back through the whole window. Tree lengths,
// repeated offsets and the window persist across frames, as in the decoder.

namespace
{
    constexpr unsigned NUM_CHARS = 256;
    constexpr unsigned MIN_MATCH = 2;
    constexpr unsigned MAX_MATCH = 257;
    constexpr unsigned NUM_PRIMARY_LENGTHS = 7;
    constexpr unsigned NUM_SECONDARY_LENGTHS = 249;
    constexpr unsigned PRETREE_SYMBOLS = 20;
    constexpr unsigned MAX_MAIN_SYMBOLS = NUM_CHARS + 50 * 8;

    constexpr std::array<uint8_t, 51> EXTRA_BITS{0,  0,  0,  0,  1,  1,  2,  2,  3,  3,  4,  4,  5,  5,  6,  6,  7,  7,  8,  8,  9,  9,  10, 10, 11, 11,
                                                 12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17};
    constexpr std::array<uint32_t, 51> POSITION_BASE{
        0,      1,      2,      3,      4,      6,      8,      12,     16,      24,      32,      48,      64,      96,      128,     192,     256,
        384,    512,    768,    1024,   1536,   2048,   3072,   4096,   6144,    8192,    12288,   16384,   24576,   32768,   49152,   65536,   98304,
        131072, 196608, 262144, 393216, 524288, 655360, 786432, 917504, 1048576, 1179648, 1310720, 1441792, 1572864, 1703936, 1835008, 1966080, 2097152};

    // Bits are packed MSB-first into 16-bit little-endian words.
    class BitWriter
    {
    public:
        void Write(const uint32_t value, const unsigned count)
        {
            for (auto shift = count; shift > 0; --shift)
            {
                m_word = static_cast<uint16_t>((m_word << 1) | ((value >> (shift - 1)) & 1u));
                if (++m_bits == 16)
                    FlushWord();
            }
        }

        // Pads to a 16-bit boundary.
        std::vector<uint8_t> Finish()
        {
            if (m_bits)
            {
                m_word = static_cast<uint16_t>(m_word << (16 - m_bits));
                FlushWord();
            }
            return std::move(m_bytes);
        }

    private:
        void FlushWord()
        {
            m_bytes.push_back(static_cast<uint8_t>(m_word));
            m_bytes.push_back(static_cast<uint8_t>(m_word >> 8));
            m_word = 0;
            m_bits = 0;
        }

        std::vector<uint8_t> m_bytes;
        uint16_t m_word = 0;
        unsigned m_bits = 0;
    };

    // Length-limited, always complete canonical Huffman code lengths. A tree with
    // one used symbol gets a partner, and an unused tree stays all zero; the
    // decoder rejects any other incomplete table.
    std::vector<uint8_t> BuildLengths(const std::vector<uint32_t>& freq, const unsigned maxLength)
    {
        const auto count = freq.size();
        std::vector<uint8_t> lengths(count, 0);
        std::vector<size_t> used;
        for (size_t i = 0; i < count; ++i)
            if (freq[i])
                used.push_back(i);
        if (used.empty())
            return lengths;
        if (used.size() == 1)
        {
            lengths[used[0]] = 1;
            lengths[used[0] == 0 ? 1 : 0] = 1;
            return lengths;
        }

        struct Node
        {
            uint64_t weight;
            int left, right;
        };

        std::vector<Node> nodes;
        using Entry = std::pair<uint64_t, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<>> heap;
        for (const auto symbol : used)
        {
            nodes.push_back({freq[symbol], -1, static_cast<int>(symbol)});
            heap.emplace(freq[symbol], static_cast<int>(nodes.size() - 1));
        }
        while (heap.size() > 1)
        {
            const auto a = heap.top();
            heap.pop();
            const auto b = heap.top();
            heap.pop();
            nodes.push_back({a.first + b.first, a.second, b.second});
            heap.emplace(a.first + b.first, static_cast<int>(nodes.size() - 1));
        }
        std::vector<std::pair<int, unsigned>> stack{
            {heap.top().second, 0u}
        };
        while (!stack.empty())
        {
            const auto [index, depth] = stack.back();
            stack.pop_back();
            const auto& node = nodes[index];
            if (node.left < 0)
                lengths[node.right] = static_cast<uint8_t>(std::min(std::max(depth, 1u), maxLength));
            else
            {
                stack.emplace_back(node.left, depth + 1);
                stack.emplace_back(node.right, depth + 1);
            }
        }

        // Restore the Kraft equality after clamping: lengthen codes while the sum
        // is too large, then shorten codes while there is room.
        const uint64_t full = uint64_t{1} << maxLength;
        const auto kraft = [&]
        {
            uint64_t sum = 0;
            for (const auto symbol : used)
                sum += uint64_t{1} << (maxLength - lengths[symbol]);
            return sum;
        };
        auto sum = kraft();
        while (sum > full)
        {
            size_t pick = count;
            for (const auto symbol : used)
                if (lengths[symbol] < maxLength && (pick == count || lengths[symbol] > lengths[pick]))
                    pick = symbol;
            sum -= uint64_t{1} << (maxLength - lengths[pick] - 1);
            ++lengths[pick];
        }
        while (sum < full)
        {
            size_t pick = count;
            for (const auto symbol : used)
                if (lengths[symbol] > 1 && sum + (uint64_t{1} << (maxLength - lengths[symbol])) <= full && (pick == count || freq[symbol] > freq[pick]))
                    pick = symbol;
            if (pick == count)
                break;
            sum += uint64_t{1} << (maxLength - lengths[pick]);
            --lengths[pick];
        }
        assert(sum == full);
        return lengths;
    }

    std::vector<uint16_t> CanonicalCodes(const std::vector<uint8_t>& lengths)
    {
        std::vector<uint16_t> codes(lengths.size(), 0);
        uint32_t code = 0;
        for (unsigned length = 1; length <= 16; ++length)
        {
            for (size_t symbol = 0; symbol < lengths.size(); ++symbol)
                if (lengths[symbol] == length)
                    codes[symbol] = static_cast<uint16_t>(code++);
            code <<= 1;
        }
        return codes;
    }

    struct Token
    {
        uint16_t mainSymbol;
        int16_t lengthSymbol; // -1 when unused
        uint8_t extraCount;
        uint32_t extraValue;
    };
} // namespace

class LzxFrameEncoder
{
public:
    explicit LzxFrameEncoder(const unsigned windowBits)
        : m_window_size(size_t{1} << windowBits),
          m_main_elements(NUM_CHARS
                          + 8u
                                * (windowBits == 20   ? 42u
                                   : windowBits == 21 ? 50u
                                                      : windowBits * 2u)),
          m_head(HASH_SIZE, -1),
          m_prev(m_window_size, -1),
          m_main_lengths(MAX_MAIN_SYMBOLS, 0),
          m_length_lengths(NUM_SECONDARY_LENGTHS, 0)
    {
    }

    std::vector<uint8_t> EncodeFrame(const uint8_t* data, const size_t length)
    {
        AppendHistory(data, length);
        auto verbatim = EncodeVerbatim(length);
        if (verbatim.size() < length)
        {
            m_first = false;
            return verbatim;
        }
        // Not smaller than the data: emit a stored block, as XMemCompress does. The block carries the repeated offsets
        // as the attempted compression left them (the decoder takes them from the block); trees are untouched.
        m_main_lengths = m_saved_main_lengths;
        m_length_lengths = m_saved_length_lengths;
        auto stored = EncodeStored(data, length);
        m_first = false;
        return stored;
    }

private:
    static constexpr size_t HASH_BITS = 16;
    static constexpr size_t HASH_SIZE = size_t{1} << HASH_BITS;
    static constexpr unsigned MAX_CHAIN = 48;

    void AppendHistory(const uint8_t* data, const size_t length)
    {
        // Keep at least one window of history before the frame.
        if (m_history.size() > 2 * m_window_size)
        {
            const auto drop = m_history.size() - m_window_size;
            m_history.erase(m_history.begin(), m_history.begin() + static_cast<std::ptrdiff_t>(drop));
            m_base += drop;
        }
        m_frame_start = m_base + m_history.size();
        m_history.insert(m_history.end(), data, data + length);
    }

    [[nodiscard]] uint8_t At(const int64_t position) const
    {
        return m_history[static_cast<size_t>(position - static_cast<int64_t>(m_base))];
    }

    [[nodiscard]] size_t Hash(const int64_t position) const
    {
        const auto i = static_cast<size_t>(position - static_cast<int64_t>(m_base));
        const uint32_t v = (uint32_t{m_history[i]} << 16) | (uint32_t{m_history[i + 1]} << 8) | m_history[i + 2];
        return (v * 2654435761u) >> (32 - HASH_BITS);
    }

    void Insert(const int64_t position, const int64_t end)
    {
        if (position + 2 >= end)
            return;
        const auto h = Hash(position);
        m_prev[static_cast<size_t>(position) & (m_window_size - 1)] = m_head[h];
        m_head[h] = position;
    }

    [[nodiscard]] unsigned MatchLength(const int64_t position, const int64_t source, const unsigned limit) const
    {
        unsigned length = 0;
        while (length < limit && At(source + length) == At(position + length))
            ++length;
        return length;
    }

    struct Match
    {
        unsigned length = 0;
        uint32_t offset = 0;
    };

    [[nodiscard]] Match FindMatch(const int64_t position, const int64_t end) const
    {
        Match best;
        const auto limit = static_cast<unsigned>(std::min<int64_t>(MAX_MATCH, end - position));
        if (limit < MIN_MATCH)
            return best;
        const auto oldest = std::max<int64_t>(static_cast<int64_t>(m_base), position - static_cast<int64_t>(m_window_size - 3));
        for (const auto offset : m_r)
        {
            const auto source = position - static_cast<int64_t>(offset);
            if (source < oldest)
                continue;
            const auto length = MatchLength(position, source, limit);
            if (length >= MIN_MATCH && length > best.length)
                best = {length, offset};
        }
        if (limit < 3)
            return best;
        auto candidate = m_head[Hash(position)];
        for (unsigned chain = 0; candidate >= oldest && candidate < position && chain < MAX_CHAIN; ++chain)
        {
            const auto length = MatchLength(position, candidate, limit);
            // A repeated offset is cheaper, so a new offset must be strictly longer.
            if (length >= 3 && length > best.length)
            {
                best = {length, static_cast<uint32_t>(position - candidate)};
                if (length == limit)
                    break;
            }
            const auto next = m_prev[static_cast<size_t>(candidate) & (m_window_size - 1)];
            if (next >= candidate)
                break;
            candidate = next;
        }
        return best;
    }

    Token MakeMatchToken(const Match& match)
    {
        unsigned slot;
        uint8_t extraCount = 0;
        uint32_t extraValue = 0;
        if (match.offset == m_r[0])
            slot = 0;
        else if (match.offset == m_r[1])
        {
            slot = 1;
            std::swap(m_r[0], m_r[1]);
        }
        else if (match.offset == m_r[2])
        {
            slot = 2;
            std::swap(m_r[0], m_r[2]);
        }
        else
        {
            const auto formatted = match.offset + 2u;
            slot = 3;
            while (slot + 1 < POSITION_BASE.size() && POSITION_BASE[slot + 1] <= formatted)
                ++slot;
            extraCount = EXTRA_BITS[slot];
            extraValue = formatted - POSITION_BASE[slot];
            m_r[2] = m_r[1];
            m_r[1] = m_r[0];
            m_r[0] = match.offset;
        }
        const auto lengthCode = match.length - MIN_MATCH;
        const auto header = std::min(lengthCode, NUM_PRIMARY_LENGTHS);
        Token token{};
        token.mainSymbol = static_cast<uint16_t>(NUM_CHARS + (slot << 3) + header);
        token.lengthSymbol = static_cast<int16_t>(lengthCode >= NUM_PRIMARY_LENGTHS ? lengthCode - NUM_PRIMARY_LENGTHS : -1);
        token.extraCount = extraCount;
        token.extraValue = extraValue;
        return token;
    }

    std::vector<Token> Tokenize(const size_t length)
    {
        std::vector<Token> tokens;
        const auto start = static_cast<int64_t>(m_frame_start);
        const auto end = start + static_cast<int64_t>(length);
        auto position = start;
        while (position < end)
        {
            auto match = FindMatch(position, end);
            if (match.length >= MIN_MATCH && match.length < MAX_MATCH && position + 1 < end)
            {
                // One-step lazy evaluation: prefer a literal if the next position matches longer.
                Insert(position, end);
                const auto next = FindMatch(position + 1, end);
                if (next.length > match.length + 1)
                {
                    tokens.push_back({At(position), -1, 0, 0});
                    ++position;
                    match = next;
                }
                else
                {
                    tokens.push_back(MakeMatchToken(match));
                    for (unsigned i = 1; i < match.length; ++i)
                        Insert(position + i, end);
                    position += match.length;
                    continue;
                }
            }
            if (match.length >= MIN_MATCH)
            {
                tokens.push_back(MakeMatchToken(match));
                for (unsigned i = 0; i < match.length; ++i)
                    Insert(position + i, end);
                position += match.length;
            }
            else
            {
                tokens.push_back({At(position), -1, 0, 0});
                Insert(position, end);
                ++position;
            }
        }
        return tokens;
    }

    // Writes lens[first, last) as pretree-coded deltas against the previous block.
    static void WriteLengths(BitWriter& bits, std::vector<uint8_t>& previous, const std::vector<uint8_t>& lengths, const size_t first, const size_t last)
    {
        struct Code
        {
            uint8_t symbol;
            uint8_t extraBits;
            uint8_t extra;
        };

        std::vector<Code> codes;
        for (auto x = first; x < last;)
        {
            if (lengths[x] == 0)
            {
                auto run = size_t{1};
                while (x + run < last && lengths[x + run] == 0)
                    ++run;
                if (run >= 20)
                {
                    const auto take = std::min<size_t>(run, 51);
                    codes.push_back({18, 5, static_cast<uint8_t>(take - 20)});
                    x += take;
                    continue;
                }
                if (run >= 4)
                {
                    codes.push_back({17, 4, static_cast<uint8_t>(run - 4)});
                    x += run;
                    continue;
                }
            }
            codes.push_back({static_cast<uint8_t>((previous[x] + 17 - lengths[x]) % 17), 0, 0});
            ++x;
        }
        std::vector<uint32_t> freq(PRETREE_SYMBOLS, 0);
        for (const auto& code : codes)
            ++freq[code.symbol];
        const auto preLengths = BuildLengths(freq, 15);
        const auto preCodes = CanonicalCodes(preLengths);
        for (unsigned i = 0; i < PRETREE_SYMBOLS; ++i)
            bits.Write(preLengths[i], 4);
        for (const auto& code : codes)
        {
            bits.Write(preCodes[code.symbol], preLengths[code.symbol]);
            if (code.extraBits)
                bits.Write(code.extra, code.extraBits);
        }
        std::copy(lengths.begin() + static_cast<std::ptrdiff_t>(first),
                  lengths.begin() + static_cast<std::ptrdiff_t>(last),
                  previous.begin() + static_cast<std::ptrdiff_t>(first));
    }

    std::vector<uint8_t> EncodeVerbatim(const size_t length)
    {
        m_saved_main_lengths = m_main_lengths;
        m_saved_length_lengths = m_length_lengths;
        const auto tokens = Tokenize(length);

        std::vector<uint32_t> mainFreq(m_main_elements, 0), lengthFreq(NUM_SECONDARY_LENGTHS, 0);
        for (const auto& token : tokens)
        {
            ++mainFreq[token.mainSymbol];
            if (token.lengthSymbol >= 0)
                ++lengthFreq[token.lengthSymbol];
        }
        auto mainLengths = BuildLengths(mainFreq, 16);
        mainLengths.resize(MAX_MAIN_SYMBOLS, 0);
        const auto lengthLengths = BuildLengths(lengthFreq, 16);
        const auto mainCodes = CanonicalCodes(mainLengths);
        const auto lengthCodes = CanonicalCodes(lengthLengths);

        BitWriter bits;
        if (m_first)
            bits.Write(0, 1); // no Intel E8 translation
        bits.Write(1, 3);     // verbatim block
        bits.Write(static_cast<uint32_t>(length >> 8), 16);
        bits.Write(static_cast<uint32_t>(length & 0xFF), 8);
        WriteLengths(bits, m_main_lengths, mainLengths, 0, NUM_CHARS);
        WriteLengths(bits, m_main_lengths, mainLengths, NUM_CHARS, m_main_elements);
        WriteLengths(bits, m_length_lengths, lengthLengths, 0, NUM_SECONDARY_LENGTHS);
        for (const auto& token : tokens)
        {
            bits.Write(mainCodes[token.mainSymbol], mainLengths[token.mainSymbol]);
            if (token.lengthSymbol >= 0)
                bits.Write(lengthCodes[token.lengthSymbol], lengthLengths[token.lengthSymbol]);
            if (token.extraCount)
                bits.Write(token.extraValue, token.extraCount);
        }
        return bits.Finish();
    }

    std::vector<uint8_t> EncodeStored(const uint8_t* data, const size_t length)
    {
        BitWriter bits;
        if (m_first)
            bits.Write(0, 1);
        bits.Write(3, 3);
        bits.Write(static_cast<uint32_t>(length >> 8), 16);
        bits.Write(static_cast<uint32_t>(length & 0xFF), 8);
        auto payload = bits.Finish();
        for (const auto r : m_r)
            for (unsigned i = 0; i < 4; ++i)
                payload.push_back(static_cast<uint8_t>(r >> (8 * i)));
        payload.insert(payload.end(), data, data + length);
        return payload;
    }

    size_t m_window_size;
    unsigned m_main_elements;
    std::vector<uint8_t> m_history;
    size_t m_base = 0;
    size_t m_frame_start = 0;
    std::vector<int64_t> m_head;
    std::vector<int64_t> m_prev;
    std::array<uint32_t, 3> m_r{1, 1, 1};
    std::vector<uint8_t> m_main_lengths, m_length_lengths;
    std::vector<uint8_t> m_saved_main_lengths, m_saved_length_lengths;
    bool m_first = true;
};

OutputProcessorLzx::OutputProcessorLzx(const unsigned windowBits)
{
    if (windowBits < 15 || windowBits > 21)
        throw std::invalid_argument("LZX window bits must be between 15 and 21");
    m_encoder = std::make_unique<LzxFrameEncoder>(windowBits);
}

OutputProcessorLzx::~OutputProcessorLzx() = default;
OutputProcessorLzx::OutputProcessorLzx(OutputProcessorLzx&& other) noexcept = default;
OutputProcessorLzx& OutputProcessorLzx::operator=(OutputProcessorLzx&& other) noexcept = default;

void OutputProcessorLzx::WriteFrame(const uint8_t* data, const size_t length)
{
    assert(length > 0 && length <= FRAME_SIZE);

    const auto payload = m_encoder->EncodeFrame(data, length);
    if (payload.size() > 0xFFFFu)
        throw WritingException("LZX frame payload exceeds 64 KiB");

    if (length < FRAME_SIZE)
    {
        // Short frame: 0xFF marker, then BE output size, BE compressed size
        m_base_stream->Write("\xff", 1);
        uint8_t header[4];
        header[0] = static_cast<uint8_t>(length >> 8u);
        header[1] = static_cast<uint8_t>(length);
        header[2] = static_cast<uint8_t>(payload.size() >> 8u);
        header[3] = static_cast<uint8_t>(payload.size());
        m_base_stream->Write(header, 4);
    }
    else
    {
        uint8_t header[2];
        header[0] = static_cast<uint8_t>(payload.size() >> 8u);
        header[1] = static_cast<uint8_t>(payload.size());
        m_base_stream->Write(header, 2);
    }

    m_base_stream->Write(payload.data(), payload.size());
}

void OutputProcessorLzx::Write(const void* buffer, const size_t length)
{
    assert(buffer != nullptr);

    auto* input = static_cast<const uint8_t*>(buffer);
    size_t remaining = length;

    while (remaining > 0)
    {
        const auto space = FRAME_SIZE - m_pending.size();
        const auto count = std::min(remaining, space);
        m_pending.insert(m_pending.end(), input, input + count);
        input += count;
        remaining -= count;

        if (m_pending.size() >= FRAME_SIZE)
        {
            WriteFrame(m_pending.data(), FRAME_SIZE);
            m_pending.clear();
        }
    }
}

void OutputProcessorLzx::Flush()
{
    if (!m_pending.empty())
    {
        WriteFrame(m_pending.data(), m_pending.size());
        m_pending.clear();
    }

    // XMem stream terminator: five zero bytes
    const uint8_t terminator[5] = {0, 0, 0, 0, 0};
    m_base_stream->Write(terminator, 5);
    m_base_stream->Flush();
}

int64_t OutputProcessorLzx::Pos()
{
    return m_base_stream->Pos();
}
