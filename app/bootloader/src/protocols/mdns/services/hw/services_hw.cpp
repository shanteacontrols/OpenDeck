/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bootloader/src/protocols/mdns/services/hw/services_hw.h"

#include "bootloader/src/protocols/mdns/instance/impl/common.h"
#include "common/src/protocols/mdns/shared/common.h"
#include "common/src/protocols/websockets/shared/common.h"

#include <zephyr/net/dns_sd.h>
#include <zephyr/net/hostname.h>

using namespace opendeck::bootloader::protocols::mdns;

namespace
{
    char     dfu_instance[NET_HOSTNAME_SIZE] = CONFIG_NET_HOSTNAME;
    uint16_t dfu_port                        = 0;

    // The label views span entire null-terminated string literals.
    // NOLINTBEGIN(bugprone-suspicious-stringview-data-usage)
    DNS_SD_REGISTER_SERVICE(opendeck_dfu,
                            dfu_instance,
                            DFU_SERVICE.data(),
                            opendeck::common::protocols::mdns::TCP_PROTOCOL.data(),
                            opendeck::common::protocols::mdns::LOCAL_DOMAIN.data(),
                            DFU_TXT,
                            &dfu_port);
    // NOLINTEND(bugprone-suspicious-stringview-data-usage)
}    // namespace

opendeck::common::protocols::mdns::Service ServicesHw::dfu()
{
    return {
        .instance     = dfu_instance,
        .port         = dfu_port,
        .service_port = opendeck::common::protocols::websockets::DEFAULT_PORT,
    };
}
