/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "tests/shared/helpers/dfu_upload.h"
#include "tests/shared/helpers/dfu_stream.h"
#include "tests/shared/helpers/misc.h"
#include "common/src/dfu/dfu_stream_parser/shared/common.h"
#include "common/src/dfu/upload/shared/common.h"
#include "firmware/src/protocol/websockets/builder/builder.h"
#include "firmware/src/signaling/signaling.h"

#include "zlibs/utils/midi/midi.h"
#include "zlibs/utils/misc/mutex.h"

#include <zephyr/kernel.h>

#include <array>
#include <span>
#include <vector>

using namespace opendeck;
using namespace opendeck::firmware;

namespace
{
    constexpr int      CLIENT_SOCKET         = 7;
    constexpr uint32_t ACTIVE_CLIENT_SESSION = 1;
    constexpr uint32_t STALE_CLIENT_SESSION  = 0;

    class ConfigRequestCollector
    {
        public:
        /** @brief Subscribes to configuration requests from WebSocket clients. */
        ConfigRequestCollector()
        {
            signaling::subscribe<signaling::ConfigRequestSignal>(
                [this](const signaling::ConfigRequestSignal& signal)
                {
                    const zlibs::utils::misc::LockGuard lock(_mutex);
                    const auto                          data = signal.data();

                    _transports.push_back(signal.transport);
                    _session_ids.push_back(signal.session_id);
                    _frames.emplace_back(data.begin(), data.end());
                });
        }

        /**
         * @brief Counts received configuration requests.
         *
         * @return Number of recorded requests.
         */
        size_t count() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _frames.size();
        }

        /**
         * @brief Copies the payload of a recorded configuration request.
         *
         * @param index Zero-based position in the collection.
         *
         * @return Request bytes at the selected position.
         */
        std::vector<uint8_t> frame(size_t index) const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _frames.at(index);
        }

        /**
         * @brief Identifies the source of a recorded request.
         *
         * @param index Zero-based position in the collection.
         *
         * @return Transport used for the selected request.
         */
        signaling::ConfigTransport transport(size_t index) const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _transports.at(index);
        }

        /**
         * @brief Identifies the session that sent a recorded request.
         *
         * @param index Zero-based position in the collection.
         *
         * @return Session identifier of the selected request.
         */
        uint32_t session_id(size_t index) const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _session_ids.at(index);
        }

        private:
        mutable zlibs::utils::misc::Mutex       _mutex;
        std::vector<signaling::ConfigTransport> _transports  = {};
        std::vector<uint32_t>                   _session_ids = {};
        std::vector<std::vector<uint8_t>>       _frames      = {};
    };

    class SystemEventCollector
    {
        public:
        /** @brief Subscribes to firmware system events. */
        SystemEventCollector()
        {
            signaling::subscribe<signaling::SystemSignal>(
                [this](const signaling::SystemSignal& signal)
                {
                    const zlibs::utils::misc::LockGuard lock(_mutex);

                    _events.push_back(signal.system_event);
                });
        }

        /**
         * @brief Counts recorded system events.
         *
         * @return Number of events received.
         */
        size_t count() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _events.size();
        }

        /**
         * @brief Retrieves a recorded system event.
         *
         * @param index Zero-based position in the collection.
         *
         * @return Event at the selected position.
         */
        signaling::SystemEvent event(size_t index) const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _events.at(index);
        }

        private:
        mutable zlibs::utils::misc::Mutex   _mutex;
        std::vector<signaling::SystemEvent> _events = {};
    };

    class ConfigDisconnectCollector
    {
        public:
        /** @brief Subscribes to configuration session disconnects. */
        ConfigDisconnectCollector()
        {
            signaling::subscribe<signaling::ConfigDisconnectSignal>(
                [this](const signaling::ConfigDisconnectSignal& signal)
                {
                    const zlibs::utils::misc::LockGuard lock(_mutex);

                    _transports.push_back(signal.transport);
                    _session_ids.push_back(signal.session_id);
                });
        }

        /**
         * @brief Counts recorded disconnects.
         *
         * @return Number of disconnect notifications received.
         */
        size_t count() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _session_ids.size();
        }

        /**
         * @brief Identifies the transport associated with a disconnect.
         *
         * @param index Zero-based position in the collection.
         *
         * @return Transport of the selected session.
         */
        signaling::ConfigTransport transport(size_t index) const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _transports.at(index);
        }

        /**
         * @brief Identifies the disconnected session.
         *
         * @param index Zero-based position in the collection.
         *
         * @return Session identifier of the selected disconnect.
         */
        uint32_t session_id(size_t index) const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _session_ids.at(index);
        }

        private:
        mutable zlibs::utils::misc::Mutex       _mutex;
        std::vector<signaling::ConfigTransport> _transports  = {};
        std::vector<uint32_t>                   _session_ids = {};
    };

    class WebSocketsProtocolTest : public ::testing::Test
    {
        protected:
        void TearDown() override
        {
            websockets.deinit();
            signaling::clear_registry();
        }

        bool wait_for_sent_frames(size_t count) const
        {
            return tests::wait_until([this, count]
                                     {
                                         return hwa.sent_frame_count() >= count;
                                     },
                                     200,
                                     1);
        }

        bool wait_for_config_requests(const ConfigRequestCollector& collector, size_t count) const
        {
            return tests::wait_until([&collector, count]
                                     {
                                         return collector.count() >= count;
                                     },
                                     200,
                                     1);
        }

        bool wait_for_system_events(const SystemEventCollector& collector, size_t count) const
        {
            return tests::wait_until([&collector, count]
                                     {
                                         return collector.count() >= count;
                                     },
                                     200,
                                     1);
        }

        bool wait_for_config_disconnects(const ConfigDisconnectCollector& collector, size_t count) const
        {
            return tests::wait_until([&collector, count]
                                     {
                                         return collector.count() >= count;
                                     },
                                     200,
                                     1);
        }

        static std::vector<midi_ump> make_sysex_response_packets(std::span<const uint8_t> payload)
        {
            std::vector<midi_ump> packets = {};

            const bool written = zlibs::utils::midi::write_sysex7_payload_as_ump_packets(
                zlibs::utils::midi::DEFAULT_RX_GROUP,
                payload,
                [&packets](const midi_ump& generated)
                {
                    packets.push_back(generated);

                    return true;
                });

            EXPECT_TRUE(written);

            return packets;
        }

        static midi_ump make_sysex_response_packet(std::span<const uint8_t> payload)
        {
            const auto packets = make_sysex_response_packets(payload);

            EXPECT_FALSE(packets.empty());

            return packets.empty() ? midi_ump{} : packets.back();
        }

        firmware::protocol::websockets::Builder     builder;
        firmware::protocol::websockets::HwaTest&    hwa        = builder.hwa();
        firmware::protocol::websockets::WebSockets& websockets = builder.instance();
    };
}    // namespace

TEST_F(WebSocketsProtocolTest, StartsAndStopsServerThroughHwa)
{
    ASSERT_TRUE(websockets.init());
    ASSERT_TRUE(websockets.deinit());
    EXPECT_TRUE(hwa.server_stopped());
}

TEST(WebSocketsProtocol, DestructorStopsActiveServer)
{
    signaling::clear_registry();

    firmware::protocol::websockets::HwaTest hwa;

    {
        firmware::protocol::websockets::WebSockets websockets(hwa);

        ASSERT_TRUE(websockets.init());
        ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);
    }

    EXPECT_TRUE(hwa.server_stopped());

    const auto closed_sockets = hwa.closed_sockets();

    ASSERT_EQ(closed_sockets.size(), 1U);
    EXPECT_EQ(closed_sockets.front(), CLIENT_SOCKET);

    signaling::clear_registry();
}

TEST_F(WebSocketsProtocolTest, InitFailsWhenServerCannotStart)
{
    ConfigRequestCollector collector;

    hwa.set_start_result(-EIO);

    ASSERT_FALSE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    constexpr std::array<uint8_t, 7> request = {
        0xF0U,
        0x00U,
        0x53U,
        0x43U,
        0x00U,
        0x01U,
        0xF7U,
    };

    hwa.push_frame(request);
    EXPECT_FALSE(wait_for_config_requests(collector, 1));
}

TEST_F(WebSocketsProtocolTest, PublishesBinarySysExFramesAsConfigRequests)
{
    ConfigRequestCollector collector;

    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    constexpr std::array<uint8_t, 7> request = {
        0xF0U,
        0x00U,
        0x53U,
        0x43U,
        0x00U,
        0x01U,
        0xF7U,
    };

    hwa.push_frame(request);

    ASSERT_TRUE(wait_for_config_requests(collector, 1));
    EXPECT_EQ(collector.transport(0), signaling::ConfigTransport::WebSockets);
    EXPECT_EQ(collector.session_id(0), ACTIVE_CLIENT_SESSION);
    EXPECT_EQ(collector.frame(0), std::vector<uint8_t>(request.begin(), request.end()));
}

TEST_F(WebSocketsProtocolTest, IgnoresNonBinaryFrames)
{
    ConfigRequestCollector collector;

    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    constexpr std::array<uint8_t, 2> request = {
        0xF0U,
        0xF7U,
    };

    hwa.push_frame(request, common::protocols::websockets::FrameInfo{
                                .binary    = false,
                                .close     = false,
                                .remaining = 0,
                            });

    k_msleep(20);
    EXPECT_EQ(collector.count(), 0);
}

TEST_F(WebSocketsProtocolTest, ReplacesActiveClient)
{
    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET + 1), 0);

    const auto closed_sockets = hwa.closed_sockets();

    ASSERT_EQ(closed_sockets.size(), 1U);
    EXPECT_EQ(closed_sockets.front(), CLIENT_SOCKET);
}

TEST_F(WebSocketsProtocolTest, SendsConfigResponsesAsSysExBytes)
{
    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    constexpr std::array<uint8_t, 4> payload = {
        0x00U,
        0x53U,
        0x43U,
        0x01U,
    };

    signaling::publish(signaling::ConfigResponseSignal{
        .transport  = signaling::ConfigTransport::WebSockets,
        .packet     = make_sysex_response_packet(payload),
        .session_id = ACTIVE_CLIENT_SESSION,
    });

    ASSERT_TRUE(wait_for_sent_frames(1));

    const auto sent = hwa.sent_frames();

    ASSERT_EQ(sent.size(), 1U);

    const std::vector<uint8_t> expected = {
        0xF0U,
        0x00U,
        0x53U,
        0x43U,
        0x01U,
        0xF7U,
    };

    EXPECT_EQ(sent.front().socket, CLIENT_SOCKET);
    EXPECT_EQ(sent.front().data, expected);
}

TEST_F(WebSocketsProtocolTest, FirmwareUploadRequestsBootloaderRebootThroughSystem)
{
    SystemEventCollector collector;

    constexpr std::array<uint8_t, 4> payload = {
        0xF0U,
        0x00U,
        0x53U,
        0xF7U,
    };

    const auto dfu = tests::dfu_stream_parser::make_stream(payload);

    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    hwa.push_frame(tests::dfu_upload::command_frame(common::dfu::upload::Command::Begin));
    hwa.push_frame(tests::dfu_upload::command_frame(common::dfu::upload::Command::Chunk, dfu));
    hwa.push_frame(tests::dfu_upload::command_frame(common::dfu::upload::Command::Finish));

    ASSERT_TRUE(wait_for_sent_frames(3));
    ASSERT_TRUE(wait_for_system_events(collector, 1));
    EXPECT_EQ(collector.event(0), signaling::SystemEvent::BootloaderRebootReq);
}

TEST_F(WebSocketsProtocolTest, FirmwareUploadBeginClosesActiveConfigSession)
{
    ConfigDisconnectCollector collector;

    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    hwa.push_frame(tests::dfu_upload::command_frame(common::dfu::upload::Command::Begin));

    ASSERT_TRUE(wait_for_sent_frames(1));
    ASSERT_TRUE(wait_for_config_disconnects(collector, 1));
    EXPECT_EQ(collector.transport(0), signaling::ConfigTransport::WebSockets);
    EXPECT_EQ(collector.session_id(0), ACTIVE_CLIENT_SESSION);
}

TEST_F(WebSocketsProtocolTest, DropsConfigResponsesFromStaleClientSession)
{
    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    constexpr std::array<uint8_t, 4> payload = {
        0x00U,
        0x53U,
        0x43U,
        0x01U,
    };

    ASSERT_TRUE(signaling::publish(signaling::ConfigResponseSignal{
        .transport  = signaling::ConfigTransport::WebSockets,
        .packet     = make_sysex_response_packet(payload),
        .session_id = STALE_CLIENT_SESSION,
    }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_EQ(hwa.sent_frame_count(), 0U);
}

TEST_F(WebSocketsProtocolTest, StaleConfigResponseDoesNotClearActivePartialResponse)
{
    ASSERT_TRUE(websockets.init());
    ASSERT_EQ(websockets.accept_client(CLIENT_SOCKET), 0);

    constexpr std::array<uint8_t, 10> active_payload = {
        0x00U,
        0x53U,
        0x43U,
        0x01U,
        0x02U,
        0x03U,
        0x04U,
        0x05U,
        0x06U,
        0x07U,
    };
    constexpr std::array<uint8_t, 4> stale_payload = {
        0x00U,
        0x53U,
        0x43U,
        0x09U,
    };

    const auto active_packets = make_sysex_response_packets(active_payload);

    ASSERT_GE(active_packets.size(), 2U);
    ASSERT_TRUE(signaling::publish(signaling::ConfigResponseSignal{
        .transport  = signaling::ConfigTransport::WebSockets,
        .packet     = active_packets.front(),
        .session_id = ACTIVE_CLIENT_SESSION,
    }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_EQ(hwa.sent_frame_count(), 0U);
    ASSERT_TRUE(signaling::publish(signaling::ConfigResponseSignal{
        .transport  = signaling::ConfigTransport::WebSockets,
        .packet     = make_sysex_response_packet(stale_payload),
        .session_id = STALE_CLIENT_SESSION,
    }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_EQ(hwa.sent_frame_count(), 0U);

    for (auto it = active_packets.begin() + 1; it != active_packets.end(); ++it)
    {
        ASSERT_TRUE(signaling::publish(signaling::ConfigResponseSignal{
            .transport  = signaling::ConfigTransport::WebSockets,
            .packet     = *it,
            .session_id = ACTIVE_CLIENT_SESSION,
        }));
    }

    ASSERT_TRUE(wait_for_sent_frames(1));

    const auto sent = hwa.sent_frames();

    ASSERT_EQ(sent.size(), 1U);

    std::vector<uint8_t> expected = { 0xF0U };

    expected.insert(expected.end(), active_payload.begin(), active_payload.end());
    expected.push_back(0xF7U);

    EXPECT_EQ(sent.front().socket, CLIENT_SOCKET);
    EXPECT_EQ(sent.front().data, expected);
}
