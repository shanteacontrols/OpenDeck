/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <zephyr/sys/byteorder.h>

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

    /** @brief TYPE, CLASS, TTL and RDLENGTH following the owner name. */
    constexpr inline size_t RECORD_FIELDS_SIZE = 10;

    /** @brief Offset of RDLENGTH within the fixed record fields. */
    constexpr inline size_t RECORD_LENGTH_OFFSET = 8;

    /** @brief Internet class (IN) used by both questions and resource records. */
    constexpr inline uint16_t INTERNET_CLASS = 1;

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
        /** @brief Maximum byte length of a single DNS label. */
        static constexpr size_t MAX_LABEL_SIZE = 63;

        std::array<char, MAX_LABEL_SIZE + 1 + SERVICE.size()> data   = {};
        size_t                                                length = 0;

        /**
         * @brief Returns the decoded name until the next read.
         *
         * @return View into the current decoded name buffer.
         */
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

    /**
     * @brief Tracks a DNS record by byte offset so we can decode names on demand.
     *
     * The owner is the name this record describes. For an A record mapping
     * deck-a.local to 192.168.1.10, owner points to the encoded hostname and
     * [data, end) spans the four IPv4 address bytes in the same packet.
     */
    struct Record
    {
        size_t   owner;
        size_t   data;
        size_t   end;
        uint16_t type;
        uint32_t ttl;

        /**
         * @brief Reads one resource record and locates its value in the packet.
         *
         * @param packet Raw mDNS datagram.
         * @param name Reusable buffer for the name this record describes.
         * @param pos On success, advances from the record's name to the next record.
         *
         * @return `true` if the name, fixed fields and value fit in the packet.
         */
        bool read(Packet packet, Name& name, size_t& pos)
        {
            owner = pos;

            if (!name.read(packet, pos) || pos + RECORD_FIELDS_SIZE > packet.size())
            {
                return false;
            }

            // After the owner come TYPE, CLASS, TTL and RDLENGTH, followed by the value.
            // Mark non-Internet records with type zero so callers skip them.
            type = (sys_get_be16(&packet[pos + 2]) & CLASS_MASK) == INTERNET_CLASS ? sys_get_be16(&packet[pos]) : 0;
            ttl  = sys_get_be32(&packet[pos + 4]);
            data = pos + RECORD_FIELDS_SIZE;
            end  = data + sys_get_be16(&packet[pos + RECORD_LENGTH_OFFSET]);

            if (end > packet.size())
            {
                return false;
            }

            pos = end;

            return true;
        }

        /**
         * @brief Checks whether this record describes the expected name.
         *
         * @param packet Raw mDNS datagram.
         * @param expected Expected record owner name.
         *
         * @return `true` if the record owner matches the expected name.
         */
        bool matches(Packet packet, std::string_view expected) const
        {
            Name name;
            auto pos = owner;

            return name.read(packet, pos) && name.view() == expected;
        }

        /**
         * @brief Reads the name stored in the record's value, skipping the numeric fields for SRV.
         *
         * @param packet Raw mDNS datagram.
         * @param name Receives the decoded target name.
         * @param skip Number of leading bytes to skip in the record data.
         *
         * @return `true` if the target name was decoded successfully.
         */
        bool target(Packet packet, Name& name, size_t skip = 0) const
        {
            auto pos = data + skip;

            return pos < end && name.read(packet, pos) && pos == end;
        }
    };
}    // namespace opendeck::firmware::protocol::mdns::internal
