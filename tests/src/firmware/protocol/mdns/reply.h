/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <zephyr/net/dns_resolve.h>

#include <cstdint>
#include <vector>

namespace mdns_test
{
    /**
     * @brief Builds a DNS question for the shared device hostname.
     *
     * @param type DNS record type to request.
     *
     * @return Encoded mDNS query.
     */
    inline std::vector<uint8_t> lookup(uint8_t type = DNS_QUERY_TYPE_A)
    {
        // clang-format off
        return {
            0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
            8, 'o','p','e','n','d','e','c','k', 5, 'l','o','c','a','l', 0,
            0, type, 0, 1,
        };
        // clang-format on
    }

    /**
     * @brief Builds a short-lived IPv4 announcement for the shared hostname.
     *
     * @return Encoded mDNS announcement.
     */
    inline std::vector<uint8_t> announcement()
    {
        // One A record for opendeck.local with a three-second lifetime.
        // clang-format off
        return {
            0, 0, 0x84, 0, 0, 0, 0, 1, 0, 0, 0, 0,
            8, 'o','p','e','n','d','e','c','k', 5, 'l','o','c','a','l', 0,
            0, DNS_QUERY_TYPE_A, 0x80, 1, 0, 0, 0, 3, 0, 4, 192, 168, 1, 2,
        };
        // clang-format on
    }

    // One question at offset 12. Records share its service and local suffixes.
    /**
     * @brief Builds a test mDNS reply for a configurable peer.
     *
     * @param host Character identifying the simulated host.
     * @param address Final octet of the simulated IPv4 address.
     * @param ttl Record lifetime in seconds, or zero to withdraw it.
     *
     * @return Encoded response datagram.
     */
    inline std::vector<uint8_t> response(uint8_t host = 'a', uint8_t address = 2, uint8_t ttl = 10)
    {
        // clang-format off
        return {
            0, 0, 0x84, 0, 0, 1, 0, 1, 0, 0, 0, 3,
            9, '_','o','p','e','n','d','e','c','k', 4, '_','t','c','p', 5, 'l','o','c','a','l', 0, 0, 12, 0, 1,
            // PTR to instance at byte 50.
            0xc0, 12, 0, 12, 0, 1, 0, 0, 0, 60, 0, 4, 1, 'X', 0xc0, 12,
            // A comes before SRV and is referenced by its target.
            1, host, 0xc0, 27, 0, 1, 0x80, 1, 0, 0, 0, ttl, 0, 4, 192, 168, 1, address,
            0xc0, 50, 0, 16, 0, 1, 0, 0, 0, 60, 0, 13, 12, 'p','a','t','h','=','/','c','o','n','f','i','g',
            0xc0, 50, 0, 33, 0, 1, 0, 0, 0, 60, 0, 8, 0, 0, 0, 0, 0, 80, 0xc0, 54
        };
        // clang-format on
    }
}    // namespace mdns_test
