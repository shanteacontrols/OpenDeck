/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/mdns/instance/impl/deps.h"
#include "common/src/protocols/mdns/hwa/hw/hwa_hw.h"

#include <zephyr/net/dns_resolve.h>

namespace opendeck::firmware::protocol::mdns
{
    /** @brief Shared Zephyr mDNS hooks plus firmware-only DNS-SD queries. */
    class HwaHw : public opendeck::common::protocols::mdns::HwaHw, public Hwa
    {
        public:
        using opendeck::common::protocols::mdns::HwaHw::HwaHw;

        /**
         * @brief Stores the reply callback after detaching any previous registration.
         *
         * @param callback Callback to store. Passing an empty callback disables notifications.
         */
        void register_reply_callback(ReplyCallback callback) override;

        /**
         * @brief Shares Zephyr's mDNS listener and sends a DNS-SD query.
         *
         * @return `true` if the query was sent and the receiver is ready.
         */
        bool query() override;

        private:
        ReplyCallback         _reply_callback = {};
        dns_socket_dispatcher _dispatcher     = {};
    };
}    // namespace opendeck::firmware::protocol::mdns
