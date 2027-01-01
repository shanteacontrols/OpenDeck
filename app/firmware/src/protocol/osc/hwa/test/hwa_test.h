/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/osc/instance/impl/deps.h"

#include "zlibs/utils/misc/mutex.h"

#include <zephyr/kernel.h>

#include <algorithm>
#include <deque>
#include <span>
#include <vector>

namespace opendeck::firmware::protocol::osc
{
    /**
     * @brief In-memory socket backend used by OSC tests.
     */
    class HwaTest : public Hwa
    {
        public:
        /** @brief Initializes the wakeup semaphore for simulated receives. */
        HwaTest()
        {
            k_sem_init(&_receive_wakeup, 0, 1);
        }

        struct SentPacket
        {
            int                  sock = -1;
            std::vector<uint8_t> data = {};
            sockaddr_in          dest = {};
        };

        struct SendAttempt
        {
            int         sock   = -1;
            size_t      size   = 0;
            int         flags  = 0;
            sockaddr_in dest   = {};
            bool        result = false;
        };

        struct ReceivedPacket
        {
            std::vector<uint8_t> data   = {};
            sockaddr_in          sender = {};
        };

        /**
         * @brief Allocates a simulated socket.
         *
         * @param family Socket address family.
         * @param type Socket type.
         * @param proto Socket protocol number.
         *
         * @return Next test descriptor or -1 on failure.
         */
        int open_socket([[maybe_unused]] int family, [[maybe_unused]] int type, [[maybe_unused]] int proto) override
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            if (!_socket_result)
            {
                return -1;
            }

            return _next_sock++;
        }

        /**
         * @brief Records a simulated bind request.
         *
         * @param sock Socket descriptor.
         * @param addr Local socket address.
         * @param addr_len Length of the local address in bytes.
         *
         * @return Zero on success or -1 on failure.
         */
        int bind(int sock, const sockaddr* addr, socklen_t addr_len) override
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            _bound_sock = sock;

            if ((addr != nullptr) && (addr_len == sizeof(sockaddr_in)))
            {
                _bound_addr = *reinterpret_cast<const sockaddr_in*>(addr);
            }

            return _bind_result ? 0 : -1;
        }

        /**
         * @brief Records a send attempt and saves successful packets.
         *
         * @param sock Socket descriptor.
         * @param buffer Bytes to send in the datagram.
         * @param size Number of bytes in the transfer.
         * @param flags Socket operation flags.
         * @param dest Destination socket address.
         * @param dest_len Size of the destination address in bytes.
         *
         * @return Number of bytes sent or -1 on failure.
         */
        ssize_t send(int                  sock,
                     const void*          buffer,
                     size_t               size,
                     [[maybe_unused]] int flags,
                     const sockaddr*      dest,
                     socklen_t            dest_len) override
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            if (!_send_result || (buffer == nullptr) || (dest == nullptr) || (dest_len != sizeof(sockaddr_in)))
            {
                if ((dest != nullptr) && (dest_len == sizeof(sockaddr_in)))
                {
                    _send_attempts.push_back({
                        .sock   = sock,
                        .size   = size,
                        .flags  = flags,
                        .dest   = *reinterpret_cast<const sockaddr_in*>(dest),
                        .result = false,
                    });
                }

                return -1;
            }

            auto bytes = std::span<const uint8_t>(static_cast<const uint8_t*>(buffer), size);

            _send_attempts.push_back({
                .sock   = sock,
                .size   = size,
                .flags  = flags,
                .dest   = *reinterpret_cast<const sockaddr_in*>(dest),
                .result = true,
            });

            _sent_packets.push_back({
                .sock = sock,
                .data = std::vector<uint8_t>(bytes.begin(), bytes.end()),
                .dest = *reinterpret_cast<const sockaddr_in*>(dest),
            });

            return static_cast<ssize_t>(size);
        }

        /**
         * @brief Reads a queued datagram and its simulated sender.
         *
         * @param sock Socket descriptor.
         * @param buffer Buffer for the received data.
         * @param size Capacity of the receive buffer in bytes.
         * @param flags Socket operation flags.
         * @param sender Receives the source socket address.
         * @param sender_len Receives the source address length in bytes.
         *
         * @return Number of bytes copied or -1 on failure.
         */
        ssize_t receive(int                  sock,
                        void*                buffer,
                        size_t               size,
                        [[maybe_unused]] int flags,
                        sockaddr*            sender,
                        socklen_t*           sender_len) override
        {
            if ((buffer == nullptr) || (sender == nullptr) || (sender_len == nullptr) || (*sender_len < sizeof(sockaddr_in)))
            {
                return -1;
            }

            while (true)
            {
                {
                    const zlibs::utils::misc::LockGuard lock(_mutex);

                    _received_sock = sock;

                    if (!_recv_result || socket_closed(sock))
                    {
                        return -1;
                    }

                    if (!_received_packets.empty())
                    {
                        auto packet = _received_packets.front();

                        _received_packets.pop_front();

                        const size_t copied = std::min(size, packet.data.size());

                        std::copy(packet.data.begin(), packet.data.begin() + copied, static_cast<uint8_t*>(buffer));

                        *reinterpret_cast<sockaddr_in*>(sender) = packet.sender;
                        *sender_len                             = sizeof(sockaddr_in);

                        return static_cast<ssize_t>(copied);
                    }
                }

                k_sem_take(&_receive_wakeup, K_FOREVER);
            }
        }

        /**
         * @brief Records a socket closure and wakes a waiting receiver.
         *
         * @param sock Socket descriptor.
         *
         * @return Zero after recording the closure.
         */
        int close(int sock) override
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            _closed_socks.push_back(sock);
            k_sem_give(&_receive_wakeup);

            return 0;
        }

        /**
         * @brief Queues an incoming datagram and wakes the receiver.
         *
         * @param data Bytes returned by a simulated receive.
         * @param sender Source address of the datagram.
         */
        void push_received(std::span<const uint8_t> data, const sockaddr_in& sender)
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            _received_packets.push_back({
                .data   = std::vector<uint8_t>(data.begin(), data.end()),
                .sender = sender,
            });

            k_sem_give(&_receive_wakeup);
        }

        /** @brief Clears the history of successfully sent datagrams. */
        void clear_sent_packets()
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            _sent_packets.clear();
        }

        /** @brief Clears the history of attempted sends. */
        void clear_send_attempts()
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            _send_attempts.clear();
        }

        /**
         * @brief Controls whether subsequent socket creation succeeds.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_socket_result(bool result)
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            _socket_result = result;
        }

        /**
         * @brief Controls whether subsequent bind requests succeed.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_bind_result(bool result)
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            _bind_result = result;
        }

        /**
         * @brief Controls whether subsequent datagram sends succeed.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_send_result(bool result)
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            _send_result = result;
        }

        /**
         * @brief Controls whether subsequent datagram receives succeed.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_recv_result(bool result)
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            _recv_result = result;
        }

        /**
         * @brief Copies the successful transmission history.
         *
         * @return Sent datagrams in transmission order.
         */
        std::vector<SentPacket> sent_packets() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _sent_packets;
        }

        /**
         * @brief Copies the send history including failed attempts.
         *
         * @return Recorded attempts in call order.
         */
        std::vector<SendAttempt> send_attempts() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _send_attempts;
        }

        /**
         * @brief Counts successful sends.
         *
         * @return Number of recorded datagrams.
         */
        size_t sent_packet_count() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _sent_packets.size();
        }

        /**
         * @brief Counts attempted sends.
         *
         * @return Number of recorded attempts including failures.
         */
        size_t send_attempt_count() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _send_attempts.size();
        }

        /**
         * @brief Lists sockets closed by the protocol.
         *
         * @return Recorded descriptors in close order.
         */
        std::vector<int> closed_socks() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _closed_socks;
        }

        /**
         * @brief Reports which socket was passed to bind.
         *
         * @return Last recorded bind descriptor.
         */
        int bound_sock() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _bound_sock;
        }

        /**
         * @brief Reports the local address passed to bind.
         *
         * @return Last recorded IPv4 socket address.
         */
        sockaddr_in bound_addr() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _bound_addr;
        }

        /**
         * @brief Reports which socket was passed to receive.
         *
         * @return Last recorded receive descriptor.
         */
        int received_sock() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _received_sock;
        }

        private:
        bool socket_closed(int sock) const
        {
            return std::find(_closed_socks.begin(), _closed_socks.end(), sock) != _closed_socks.end();
        }

        mutable zlibs::utils::misc::Mutex _mutex;
        k_sem                             _receive_wakeup   = {};
        std::deque<ReceivedPacket>        _received_packets = {};
        std::vector<SendAttempt>          _send_attempts    = {};
        std::vector<SentPacket>           _sent_packets     = {};
        std::vector<int>                  _closed_socks     = {};
        sockaddr_in                       _bound_addr       = {};
        int                               _bound_sock       = -1;
        int                               _received_sock    = -1;
        int                               _next_sock        = 1;
        bool                              _socket_result    = true;
        bool                              _bind_result      = true;
        bool                              _send_result      = true;
        bool                              _recv_result      = true;
    };
}    // namespace opendeck::firmware::protocol::osc
