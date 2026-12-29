/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/mdns/instance/impl/deps.h"
#include "common/src/protocols/mdns/hwa/hw/hwa_hw.h"

namespace opendeck::firmware::protocol::mdns
{
    /** @brief Shared Zephyr mDNS hooks plus firmware-only DNS-SD queries. */
    class HwaHw : public opendeck::common::protocols::mdns::HwaHw, public Hwa
    {
        public:
        using opendeck::common::protocols::mdns::HwaHw::HwaHw;

        /**
         * @brief Opens the multicast socket and sends the DNS-SD query.
         *
         * @return `true` if the query was sent and the receiver is ready.
         */
        bool query() override;

        /**
         * @brief Reads one mDNS datagram without blocking.
         *
         * @param buffer Destination for one datagram.
         *
         * @return Bytes copied, or zero if no usable reply was read.
         */
        size_t receive(std::span<uint8_t> buffer) override;

        /**
         * @brief Closes the discovery socket if open.
         */
        void close() override;

        private:
        int _socket = -1;
    };
}    // namespace opendeck::firmware::protocol::mdns
