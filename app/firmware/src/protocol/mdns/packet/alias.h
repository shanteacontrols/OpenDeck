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

namespace opendeck::firmware::protocol::mdns::alias
{
    /** @brief Shared hostname, including the local domain. */
    constexpr inline std::string_view HOSTNAME = "opendeck.local";

    /** @brief DNS header (12 bytes), opendeck.local question (20 bytes) and proposed IPv4 record (16 bytes). */
    constexpr inline size_t PROBE_SIZE = 48;

    /** @brief DNS header (12 bytes), full hostname (16 bytes) and IPv4 record fields (14 bytes). */
    constexpr inline size_t ANNOUNCEMENT_SIZE = 42;

    /** @brief Complete mDNS probe ready for transmission. */
    using Probe = std::array<uint8_t, PROBE_SIZE>;

    /** @brief Complete multicast address announcement or withdrawal. */
    using Announcement = std::array<uint8_t, ANNOUNCEMENT_SIZE>;

    /**
     * @brief Builds an ownership probe for `opendeck.local` without sending it.
     *
     * @param local This board's IPv4 address in network byte order.
     *
     * @return mDNS question containing the proposed address in its authority section.
     */
    Probe make_probe(std::array<uint8_t, 4> local);

    /**
     * @brief Builds an authoritative IPv4 answer for `opendeck.local`.
     *
     * @param local This board's IPv4 address in network byte order.
     * @param ttl Lifetime in seconds, or zero to withdraw the address.
     *
     * @return Multicast answer asking clients to replace any old address.
     */
    Announcement make_announcement(std::array<uint8_t, 4> local, uint32_t ttl);

    /**
     * @brief Checks whether a client is looking up the shared hostname.
     *
     * @param packet Raw mDNS datagram.
     *
     * @return `true` for an A, AAAA or ANY question about `opendeck.local` outside a probe.
     */
    bool is_lookup(std::span<const uint8_t> packet);

    /**
     * @brief Compares a competing probe with this board's proposal for `opendeck.local`.
     *
     * @param packet Raw mDNS datagram received while probing.
     * @param local This board's proposed IPv4 address in network byte order.
     *
     * @return `true` if the other proposal wins and this board should wait before retrying.
     */
    bool should_defer(std::span<const uint8_t> packet, std::array<uint8_t, 4> local);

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
