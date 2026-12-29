/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/hwa/hw/hwa_hw.h"

#include "firmware/src/protocol/mdns/services/common.h"
#include "common/src/protocols/mdns/shared/common.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/dns_resolve.h>
#include <zephyr/net/dns_sd.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/byteorder.h>

#include <array>
#include <bit>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    LOG_MODULE_REGISTER(firmware_mdns_hwa, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    using opendeck::common::protocols::mdns::LOCAL_DOMAIN;
    using opendeck::common::protocols::mdns::TCP_PROTOCOL;

    constexpr uint16_t MDNS_PORT     = 5353;
    constexpr uint32_t MDNS_GROUP    = 0xe00000fb;    // 224.0.0.251
    constexpr int      MULTICAST_TTL = 255;

    static_assert(WEBSOCKETS_SERVICE.size() >= DNS_SD_SERVICE_MIN_SIZE && WEBSOCKETS_SERVICE.size() <= DNS_SD_SERVICE_MAX_SIZE);
    static_assert(WEBSOCKETS_SERVICE.front() == DNS_SD_SERVICE_PREFIX);
    static_assert(TCP_PROTOCOL.size() == DNS_SD_PROTO_SIZE);
    static_assert(LOCAL_DOMAIN.size() >= DNS_SD_DOMAIN_MIN_SIZE && LOCAL_DOMAIN.size() <= DNS_SD_DOMAIN_MAX_SIZE);

    constexpr std::array LABELS{ WEBSOCKETS_SERVICE, TCP_PROTOCOL, LOCAL_DOMAIN };

    consteval size_t encoded_name_size()
    {
        size_t size = 1;    // Root label
        for (const auto label : LABELS)
        {
            size += 1 + label.size();
        }
        return size;
    }

    consteval auto make_browse_query()
    {
        constexpr size_t   HEADER_SIZE          = 12;
        constexpr size_t   QUESTION_FIELDS_SIZE = 4;    // QTYPE and QCLASS
        constexpr uint16_t INTERNET_CLASS       = 1;
        constexpr size_t   PACKET_SIZE          = HEADER_SIZE + encoded_name_size() + QUESTION_FIELDS_SIZE;

        std::array<uint8_t, PACKET_SIZE> packet{};
        size_t                           pos        = 0;
        const auto                       append_u16 = [&](uint16_t value)
        {
            for (const auto byte : std::bit_cast<std::array<uint8_t, 2>>(sys_cpu_to_be16(value)))
            {
                packet[pos++] = byte;
            }
        };

        append_u16(0);    // Multicast transaction ID
        append_u16(0);    // Standard query
        append_u16(1);    // Questions
        append_u16(0);    // Answers
        append_u16(0);    // Authority records
        append_u16(0);    // Additional records

        for (const auto label : LABELS)
        {
            packet[pos++] = static_cast<uint8_t>(label.size());
            for (const char c : label)
            {
                packet[pos++] = static_cast<uint8_t>(c);
            }
        }
        packet[pos++] = 0;

        append_u16(DNS_QUERY_TYPE_PTR);
        append_u16(INTERNET_CLASS);
        return packet;
    }

    constexpr auto BROWSE_QUERY = make_browse_query();
}    // namespace

bool HwaHw::query()
{
    // Zephyr's responder joins the group and binds its multicast address.
    // A wildcard bind receives multicast copies alongside the responder.
    close();
    _socket           = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const int   reuse = 1;
    sockaddr_in local{};
    local.sin_family     = AF_INET;
    local.sin_port       = sys_cpu_to_be16(MDNS_PORT);
    auto dest            = local;
    dest.sin_addr.s_addr = sys_cpu_to_be32(MDNS_GROUP);
    if (_socket < 0 ||
        zsock_setsockopt(_socket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0 ||
        zsock_setsockopt(_socket, IPPROTO_IP, IP_MULTICAST_TTL, &MULTICAST_TTL, sizeof(MULTICAST_TTL)) < 0 ||
        zsock_bind(_socket, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) < 0 ||
        zsock_sendto(_socket, BROWSE_QUERY.data(), BROWSE_QUERY.size(), ZSOCK_MSG_DONTWAIT, reinterpret_cast<const sockaddr*>(&dest), sizeof(dest)) < 0)
    {
        LOG_WRN("Peer query failed: %d", errno);
        close();
        return false;
    }
    return true;
}

size_t HwaHw::receive(std::span<uint8_t> buffer)
{
    sockaddr_in source{};
    socklen_t   len   = sizeof(source);
    const auto  bytes = zsock_recvfrom(_socket, buffer.data(), buffer.size(), ZSOCK_MSG_DONTWAIT, reinterpret_cast<sockaddr*>(&source), &len);
    if (bytes <= 0 || static_cast<size_t>(bytes) > buffer.size() || source.sin_port != sys_cpu_to_be16(MDNS_PORT))
    {
        return 0;
    }
    return static_cast<size_t>(bytes);
}

void HwaHw::close()
{
    if (_socket >= 0)
    {
        zsock_close(_socket);
        _socket = -1;
    }
}
