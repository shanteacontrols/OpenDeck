/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <array>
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

    /**
     * @brief Checks whether a reply advertises another device's IPv4 address for `opendeck.local`.
     *
     * @param packet Raw mDNS datagram.
     * @param local This board's IPv4 address in network byte order.
     *
     * @return `true` if the reply contains a live A record for the alias with a different address.
     */
    bool has_other_owner(std::span<const uint8_t> packet, std::array<uint8_t, 4> local);
}    // namespace opendeck::firmware::protocol::mdns::alias
