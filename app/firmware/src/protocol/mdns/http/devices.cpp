/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/http/devices.h"

#include <zephyr/net/http/service.h>

#include <cstdio>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    // Zephyr serializes transactions for this resource. Keep the snapshot off
    // the HTTP stack and send one device per chunk without holding the mDNS lock.
    std::array<Peer, Peers::CAPACITY + 1> devices    = {};
    size_t                                count      = 0;
    size_t                                index_next = 0;
    char                                  chunk[sizeof(R"([{"hostname":"","address":"255.255.255.255","port":65535}])") + opendeck::common::protocols::mdns::NETWORK_NAME_SIZE];

    constexpr http_header HEADERS[] = {
        { "Cache-Control", "no-store" },
        { "Access-Control-Allow-Origin", "*" },
    };

    int list_devices(http_client_ctx*, http_transaction_status status, const http_request_ctx*, http_response_ctx* response, void* context)
    {
        if (status != HTTP_SERVER_REQUEST_DATA_FINAL)
        {
            // Complete or aborted. The next request needs a new snapshot.
            index_next = 0;

            return 0;
        }

        if (!index_next)
        {
            response->headers      = HEADERS;
            response->header_count = ARRAY_SIZE(HEADERS);
            auto* discovery        = static_cast<Discovery*>(context);
            count                  = discovery ? discovery->discover(devices) : 0;

            if (!count || count > devices.size())
            {
                response->status      = HTTP_503_SERVICE_UNAVAILABLE;
                response->final_chunk = true;

                return 0;
            }
        }

        const auto& device = devices[index_next];
        const auto& ip     = device.address;

        // Both local and received hostnames are validated DNS labels plus .local.
        const int length = snprintf(chunk, sizeof(chunk), R"(%c{"hostname":"%s","address":"%u.%u.%u.%u","port":%u}%s)", index_next ? ',' : '[', device.hostname.data(), ip[0], ip[1], ip[2], ip[3], device.port, index_next + 1 == count ? "]" : "");

        if (length < 0 || static_cast<size_t>(length) >= sizeof(chunk))
        {
            return -ENOBUFS;
        }

        response->body        = reinterpret_cast<const uint8_t*>(chunk);
        response->body_len    = static_cast<size_t>(length);
        response->final_chunk = ++index_next == count;

        return 0;
    }

    http_resource_detail_dynamic devices_resource_detail = {
        .common = {
            .bitmask_of_supported_http_methods = BIT(HTTP_GET),
            .type                              = HTTP_RESOURCE_TYPE_DYNAMIC,
            .content_type                      = "application/json",
        },
        .cb = list_devices,
    };
}    // namespace

HTTP_RESOURCE_DEFINE(devices_resource, websockets_service, "/devices", &devices_resource_detail);

http::Devices::Devices(Discovery& discovery)
{
    devices_resource_detail.user_data = &discovery;
}

http::Devices::~Devices()
{
    devices_resource_detail.user_data = nullptr;
}
