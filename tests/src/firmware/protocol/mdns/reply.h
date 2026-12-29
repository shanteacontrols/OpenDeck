/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>
#include <vector>

namespace mdns_test
{
    // One question at offset 12. Records share its service and local suffixes.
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
