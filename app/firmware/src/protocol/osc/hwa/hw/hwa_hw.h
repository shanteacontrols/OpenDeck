/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/osc/instance/impl/deps.h"

namespace opendeck::firmware::protocol::osc
{
    /**
     * @brief Zephyr socket backend used by OSC on hardware targets.
     */
    class HwaHw : public Hwa
    {
        public:
        /**
         * @brief Opens a socket for OSC traffic.
         *
         * @param family Socket address family.
         * @param type Socket type.
         * @param proto Socket protocol number.
         *
         * @return Socket descriptor or a negative error result.
         */
        int open_socket(int family, int type, int proto) override
        {
            return zsock_socket(family, type, proto);
        }

        /**
         * @brief Assigns a local address to the OSC socket.
         *
         * @param sock Socket descriptor.
         * @param addr Local socket address.
         * @param addr_len Length of the local address in bytes.
         *
         * @return Zero on success or a negative error result.
         */
        int bind(int sock, const sockaddr* addr, socklen_t addr_len) override
        {
            return zsock_bind(sock, addr, addr_len);
        }

        /**
         * @brief Sends one OSC datagram to the destination.
         *
         * @param sock Socket descriptor.
         * @param buffer Bytes to send in the datagram.
         * @param len Number of bytes to transmit.
         * @param flags Socket operation flags.
         * @param dest Destination socket address.
         * @param addrlen Size of the destination address in bytes.
         *
         * @return Number of bytes sent or a negative error result.
         */
        ssize_t send(int             sock,
                     const void*     buffer,
                     size_t          len,
                     int             flags,
                     const sockaddr* dest,
                     socklen_t       addrlen) override
        {
            return zsock_sendto(sock, buffer, len, flags, dest, addrlen);
        }

        /**
         * @brief Receives one datagram and records its source address.
         *
         * @param sock Socket descriptor.
         * @param buffer Buffer for the received data.
         * @param size Capacity of the receive buffer in bytes.
         * @param flags Socket operation flags.
         * @param sender Receives the source socket address.
         * @param sender_len Receives the source address length in bytes.
         *
         * @return Number of bytes received or a negative error result.
         */
        ssize_t receive(int        sock,
                        void*      buffer,
                        size_t     size,
                        int        flags,
                        sockaddr*  sender,
                        socklen_t* sender_len) override
        {
            return zsock_recvfrom(sock, buffer, size, flags, sender, sender_len);
        }

        /**
         * @brief Closes the OSC socket.
         *
         * @param sock Socket descriptor.
         *
         * @return Zero on success or a negative error result.
         */
        int close(int sock) override
        {
            return zsock_close(sock);
        }
    };
}    // namespace opendeck::firmware::protocol::osc
