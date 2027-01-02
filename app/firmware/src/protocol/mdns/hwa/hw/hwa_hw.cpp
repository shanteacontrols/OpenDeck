/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/hwa/hw/hwa_hw.h"

#include "firmware/src/protocol/mdns/packet/alias.h"
#include "firmware/src/protocol/mdns/services/common.h"
#include "common/src/protocols/mdns/shared/common.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/dns_resolve.h>
#include <zephyr/net/dns_sd.h>
#include <zephyr/net/mdns_responder.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/socket.h>
#include <zephyr/net_buf.h>
#include <zephyr/sys/byteorder.h>

#include <array>
#include <bit>
#include <utility>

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

        std::array<uint8_t, PACKET_SIZE> packet     = {};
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

    // Zephyr passes questions to its responder after this callback returns.
    // Read the shared packet without modifying it or keeping a pointer to it.
    int handle_packet(dns_socket_dispatcher* dispatcher, int, net_sockaddr* source, size_t, net_buf* buffer, size_t length)
    {
        constexpr size_t   FLAGS_OFFSET = 2;
        constexpr uint16_t RESPONSE     = 0x8000;

        if (source->sa_family != NET_AF_INET || length < FLAGS_OFFSET + sizeof(uint16_t))
        {
            return 0;
        }

        // Questions may originate from a temporary UDP port.
        // Answers must always originate from UDP port 5353.
        if ((sys_get_be16(&buffer->data[FLAGS_OFFSET]) & RESPONSE) && net_sin(source)->sin_port != sys_cpu_to_be16(MDNS_PORT))
        {
            return 0;
        }

        const auto& callback = *static_cast<Hwa::PacketCallback*>(dispatcher->ctx);

        callback({ buffer->data, length });

        return 0;
    }
}    // namespace

void HwaHw::register_packet_callback(PacketCallback callback)
{
    // Zephyr waits for any in-flight call before we replace the callback.
    if (_dispatcher.paired)
    {
        dns_dispatcher_unregister(&_dispatcher);
    }

    _packet_callback = std::move(callback);

    // A client can ask for opendeck.local before the first peer discovery request.
    if (_packet_callback)
    {
        listen();
    }
}

bool HwaHw::listen()
{
    if (_dispatcher.paired)
    {
        return true;
    }

    // Share the responder's socket on this interface. Without a socket of
    // our own, registration fails if the responder isn't ready yet.
    auto* local                 = net_sin(net_sad(&_dispatcher.local_addr_storage));
    local->sin_family           = NET_AF_INET;
    local->sin_port             = sys_cpu_to_be16(MDNS_PORT);
    _dispatcher.type            = DNS_SOCKET_RESOLVER;
    _dispatcher.sock            = -1;
    _dispatcher.ifindex         = net_if_get_by_iface(net_if_get_default());
    _dispatcher.ctx             = &_packet_callback;
    _dispatcher.cb              = handle_packet;
    _dispatcher.observe_queries = true;

    const int result = dns_dispatcher_register(&_dispatcher);

    if (result < 0)
    {
        LOG_WRN("mDNS listener registration failed: %d", result);
        return false;
    }

    return true;
}

bool HwaHw::query()
{
    return multicast(BROWSE_QUERY);
}

bool HwaHw::probe(Peers::Address local)
{
    return multicast(alias::make_probe(local));
}

bool HwaHw::set_alias(bool enabled)
{
    using opendeck::common::protocols::mdns::HOSTNAME_PREFIX;

    return mdns_responder_set_alias(enabled ? HOSTNAME_PREFIX.data() : nullptr) == 0;
}

void HwaHw::announce_alias(Peers::Address local, uint32_t ttl)
{
    multicast(alias::make_announcement(local, ttl));
}

bool HwaHw::multicast(std::span<const uint8_t> packet)
{
    if (!_packet_callback || !listen())
    {
        return false;
    }

    // Zephyr's responder already listens on port 5353. Close the sending
    // socket immediately so Zephyr needn't duplicate incoming traffic.
    const int fd = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (fd < 0)
    {
        LOG_WRN("mDNS socket creation failed: %d", errno);
        return false;
    }

    const auto* local    = net_sin(net_sad(&_dispatcher.local_addr_storage));
    const int   reuse    = 1;
    auto        dest     = *local;
    dest.sin_addr.s_addr = sys_cpu_to_be32(MDNS_GROUP);

    if (zsock_setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0 ||
        zsock_setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &MULTICAST_TTL, sizeof(MULTICAST_TTL)) < 0 ||
        zsock_bind(fd, net_sad(&_dispatcher.local_addr_storage), sizeof(*local)) < 0 ||
        zsock_sendto(fd, packet.data(), packet.size(), ZSOCK_MSG_DONTWAIT, reinterpret_cast<const sockaddr*>(&dest), sizeof(dest)) < 0)
    {
        LOG_WRN("mDNS multicast failed: %d", errno);
        zsock_close(fd);

        return false;
    }

    zsock_close(fd);

    return true;
}
