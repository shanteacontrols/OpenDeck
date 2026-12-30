/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>
#include <span>

namespace opendeck::firmware::protocol::mdns::alias
{
    /**
     * @brief Checks whether a client is looking up the shared hostname.
     *
     * @param packet Raw mDNS datagram.
     *
     * @return `true` for an A, AAAA or ANY question about `opendeck.local` outside a probe.
     */
    bool is_lookup(std::span<const uint8_t> packet);
}    // namespace opendeck::firmware::protocol::mdns::alias
