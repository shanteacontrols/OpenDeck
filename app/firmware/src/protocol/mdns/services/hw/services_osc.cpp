/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/services/hw/services_osc.h"

#include "firmware/src/protocol/mdns/services/hw/common.h"
#include "firmware/src/protocol/osc/shared/common.h"

#include <zephyr/net/dns_sd.h>
#include <zephyr/net/hostname.h>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    char     osc_instance[NET_HOSTNAME_SIZE] = CONFIG_NET_HOSTNAME;
    uint16_t osc_port                        = 0;

    // The label views span entire null-terminated string literals.
    // NOLINTBEGIN(bugprone-suspicious-stringview-data-usage)
    DNS_SD_REGISTER_SERVICE(opendeck_osc,
                            osc_instance,
                            opendeck::firmware::protocol::mdns::OSC_SERVICE.data(),
                            opendeck::common::protocols::mdns::UDP_PROTOCOL.data(),
                            opendeck::common::protocols::mdns::LOCAL_DOMAIN.data(),
                            opendeck::firmware::protocol::mdns::OSC_TXT,
                            &osc_port);
    // NOLINTEND(bugprone-suspicious-stringview-data-usage)
}    // namespace

OscService::OscService()
{
    ServicesHw::register_service(this);
}

opendeck::common::protocols::mdns::Service OscService::service()
{
    return {
        .instance     = osc_instance,
        .port         = osc_port,
        .service_port = opendeck::firmware::protocol::osc::DEFAULT_LISTEN_PORT,
    };
}
