/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace opendeck::firmware::protocol::mdns::internal
{
    /** @brief DNS-SD service name used to size the longest OpenDeck instance name. */
    constexpr inline std::string_view SERVICE = "_opendeck._tcp.local";

    /** @brief Size of the DNS header in bytes. */
    constexpr inline size_t HEADER = 12;

    /** @brief Size of the type and class fields following each question name. */
    constexpr inline size_t QUESTION_FIELDS_SIZE = 4;

    /** @brief Ignore the unicast-response bit in questions and the cache-flush bit in records. */
    constexpr inline uint16_t CLASS_MASK = 0x7fff;

    /** @brief DNS flag distinguishing an answer from a question. */
    constexpr inline uint16_t RESPONSE = 0x8000;

    /** @brief DNS flags checked to reject unsupported opcodes, truncated packets and errors. */
    constexpr inline uint16_t OPCODE_TRUNCATION_RCODE = 0x7a0f;

    /** @brief Read-only view of a single mDNS datagram. */
    using Packet = std::span<const uint8_t>;

    /** @brief Decoded DNS name with room for one instance label followed by the service name. */
    struct Name
    {
        static constexpr size_t MAX_LABEL_SIZE = 63;

        std::array<char, MAX_LABEL_SIZE + 1 + SERVICE.size()> data   = {};
        size_t                                                length = 0;

        /** @brief Returns the decoded name until the next read. */
        std::string_view view() const
        {
            return { data.data(), length };
        }

        /**
         * @brief Decodes a DNS name and folds ASCII letters to lowercase.
         *
         * @param packet Datagram containing the name and any compression targets.
         * @param pos On success, advances past the encoded name in the original stream.
         *
         * @return `true` if the complete name fits and all labels are valid.
         */
        bool read(Packet packet, size_t& pos)
        {
            constexpr size_t  MAX_NAME_STEPS = 32;
            constexpr uint8_t POINTER_MASK   = 0xc0;
            constexpr uint8_t OFFSET_MASK    = 0x3f;

            length        = 0;
            size_t cursor = pos;
            bool   jumped = false;
            // Each compression pointer must reference an earlier name, never itself.
            size_t limit = pos;
            for (size_t steps = 0; steps < MAX_NAME_STEPS && cursor < packet.size(); ++steps)
            {
                const auto n = packet[cursor++];
                if ((n & POINTER_MASK) == POINTER_MASK)
                {
                    if (cursor >= packet.size())
                    {
                        return false;
                    }
                    const size_t offset = ((n & OFFSET_MASK) << 8) | packet[cursor++];
                    if (offset < HEADER || offset >= limit)
                    {
                        return false;
                    }
                    // A pointer replaces the rest of the name. The caller resumes just
                    // after this first pointer while cursor follows the shared suffix.
                    if (!jumped)
                    {
                        pos = cursor;
                    }
                    jumped = true;
                    limit = cursor = offset;
                    continue;
                }
                if (!n)
                {
                    if (!jumped)
                    {
                        pos = cursor;
                    }
                    return true;
                }
                if (n > MAX_LABEL_SIZE || cursor + n > packet.size() || length + (length != 0) + n > data.size())
                {
                    return false;
                }
                if (length)
                {
                    data[length++] = '.';
                }
                for (size_t i = 0; i < n; ++i)
                {
                    const auto c = packet[cursor++];
                    if (c < ' ' || c > '~' || c == '.')
                    {
                        return false;
                    }
                    data[length++] = static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
                }
            }
            return false;
        }
    };
}    // namespace opendeck::firmware::protocol::mdns::internal
