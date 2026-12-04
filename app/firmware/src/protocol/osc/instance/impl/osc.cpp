/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/osc/instance/impl/osc.h"
#include "firmware/src/protocol/osc/packet/packet.h"
#include "firmware/src/protocol/osc/shared/paths.h"
#include "firmware/src/io/outputs/shared/common.h"
#include "firmware/src/util/configurable/configurable.h"
#include "firmware/src/util/conversion/conversion.h"

#include <zlibs/utils/misc/bit.h>
#include <zlibs/utils/misc/version.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/byteorder.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <optional>

using namespace opendeck::firmware::protocol::osc;
using namespace opendeck::firmware;

namespace zmisc = zlibs::utils::misc;

namespace
{
    LOG_MODULE_REGISTER(osc, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    constexpr size_t   IPV4_OCTET_COUNT                = 4;
    constexpr int      OSC_SEND_FLAGS                  = ZSOCK_MSG_DONTWAIT;
    constexpr uint32_t DESTINATION_SEND_RETRY_DELAY_MS = 30000;
    constexpr size_t   TX_QUEUE_HIGH_WATERMARK         = TX_QUEUE_SIZE / 2;

    struct DestinationSettings
    {
        std::array<Setting, IPV4_OCTET_COUNT> octets = {};
        Setting                               port   = {};
    };

    constexpr std::array<DestinationSettings, DESTINATION_COUNT> DESTINATION_SETTINGS = {
        DestinationSettings{
            .octets = {
                Setting::Dest1Ipv4Octet0,
                Setting::Dest1Ipv4Octet1,
                Setting::Dest1Ipv4Octet2,
                Setting::Dest1Ipv4Octet3,
            },
            .port = Setting::Dest1Port,
        },
        DestinationSettings{
            .octets = {
                Setting::Dest2Ipv4Octet0,
                Setting::Dest2Ipv4Octet1,
                Setting::Dest2Ipv4Octet2,
                Setting::Dest2Ipv4Octet3,
            },
            .port = Setting::Dest2Port,
        },
        DestinationSettings{
            .octets = {
                Setting::Dest3Ipv4Octet0,
                Setting::Dest3Ipv4Octet1,
                Setting::Dest3Ipv4Octet2,
                Setting::Dest3Ipv4Octet3,
            },
            .port = Setting::Dest3Port,
        },
        DestinationSettings{
            .octets = {
                Setting::Dest4Ipv4Octet0,
                Setting::Dest4Ipv4Octet1,
                Setting::Dest4Ipv4Octet2,
                Setting::Dest4Ipv4Octet3,
            },
            .port = Setting::Dest4Port,
        },
    };

    constexpr uint32_t ipv4_octet_shift(size_t octet_index)
    {
        return static_cast<uint32_t>(((IPV4_OCTET_COUNT - 1) - octet_index) * zlibs::utils::misc::BYTE_BIT_COUNT);
    }

    constexpr bool retry_active(uint32_t retry_at_ms, uint32_t now_ms)
    {
        return static_cast<int32_t>(retry_at_ms - now_ms) > 0;
    }

    /**
     * @brief Builds the OSC device information packet used by discovery.
     *
     * @param packet Packet buffer to fill.
     * @param listen_port OSC listen port reported by the device.
     * @param network_name mDNS name advertised for this device.
     * @param ip_address Current IPv4 address text.
     *
     * @return Number of encoded bytes, or empty if the packet does not fit.
     */
    std::optional<size_t> make_device_info_packet(PacketBuffer&    packet,
                                                  uint16_t         listen_port,
                                                  std::string_view network_name,
                                                  std::string_view ip_address)
    {
        static constexpr auto VERSION = zmisc::Version<OPENDECK_SW_VERSION_MAJOR,
                                                       OPENDECK_SW_VERSION_MINOR,
                                                       OPENDECK_SW_VERSION_REVISION>::STRING;

        return make_packet(packet,
                           paths::DEVICE_INFO.c_str(),
                           OscString{ "opendeck" },
                           OscString{ OPENDECK_TARGET },
                           OscString{ static_cast<std::string_view>(VERSION) },
                           OscInt32{ static_cast<int32_t>(listen_port) },
                           OscString{ network_name },
                           OscString{ ip_address });
    }

}    // namespace

template<typename Signal>
bool Osc::enqueue(const Signal& event)
{
    if (!_initialized || protocol::Base::is_frozen() || (event.direction != signaling::SignalDirection::Out))
    {
        return true;
    }

    const auto now = k_uptime_get_32();

    if (!has_sendable_destination(now))
    {
        return true;
    }

    PacketBuffer packet = {};
    const auto   size   = make_packet(packet, event);

    if (!size)
    {
        return true;
    }

    return enqueue_packet(packet, *size);
}

bool Osc::enqueue_packet(const PacketBuffer& packet, size_t size)
{
    TxEvent queued = {
        .packet   = packet,
        .size     = size,
        .control  = false,
        .shutdown = false,
    };

    {
        const zmisc::LockGuard lock(_queue_lock);

        if (_queue.size() >= TX_QUEUE_HIGH_WATERMARK)
        {
            LOG_WRN_ONCE("OSC sender is busy; dropping events");
            return true;
        }

        static_cast<void>(_queue.insert(queued));
    }

    k_sem_give(&_send_wakeup);

    return true;
}

Osc::Osc(Hwa& hwa, Database& database)
    : _hwa(hwa)
    , _database(database)
    , _read_thread(
          [this]()
          {
              read_loop();
          },
          [this]()
          {
              _shutdown    = true;
              _initialized = false;
              close_listen_socket();
              k_sem_give(&_read_wakeup);
          })
    , _send_thread(
          [this]()
          {
              send_loop();
          },
          [this]()
          {
              TxEvent event  = {};
              event.control  = true;
              event.shutdown = true;

              {
                  const zmisc::LockGuard lock(_queue_lock);
                  _queue.reset();
                  _queue.insert(event);
              }

              k_sem_give(&_send_wakeup);
          })
{
    _database.register_layout_init_provider(
        database::Config::Section::Global::OscSettings,
        [](size_t index) -> std::optional<uint32_t>
        {
            for (const auto& destination : DESTINATION_SETTINGS)
            {
                if (index == static_cast<size_t>(destination.port))
                {
                    return DEFAULT_DEST_PORT;
                }
            }

            if (index == static_cast<size_t>(Setting::ListenPort))
            {
                return DEFAULT_LISTEN_PORT;
            }

            return {};
        });

    k_sem_init(&_send_wakeup, 0, 1);
    k_sem_init(&_read_wakeup, 0, 1);

    signaling::subscribe<signaling::OscIoSignal>(
        [this](const signaling::OscIoSignal& event)
        {
            [[maybe_unused]] const auto ret = enqueue(event);
        });

    signaling::subscribe<signaling::OscStripSignal>(
        [this](const signaling::OscStripSignal& event)
        {
            [[maybe_unused]] const auto ret = enqueue(event);
        });

    signaling::subscribe<signaling::OscSensorSignal>(
        [this](const signaling::OscSensorSignal& event)
        {
            [[maybe_unused]] const auto ret = enqueue(event);
        });

    signaling::subscribe<signaling::NetworkIdentitySignal>(
        [this](const signaling::NetworkIdentitySignal& identity)
        {
            _network_identity          = identity;
            _network_identity_received = true;

            const auto network_name = _network_identity.name();
            const auto ip_address   = _network_identity.ipv4_address();

            if (ip_address.empty())
            {
                LOG_WRN("OSC network identity has no address: %.*s",
                        static_cast<int>(network_name.size()),
                        network_name.data());
            }
            else
            {
                LOG_INF("OSC network identity: %.*s %.*s",
                        static_cast<int>(network_name.size()),
                        network_name.data(),
                        static_cast<int>(ip_address.size()),
                        ip_address.data());
            }

            if (_initialized && has_network_identity())
            {
                [[maybe_unused]] const auto ret = send_discovery_announcement();
            }
        });

    ConfigHandler.register_config(
        sys::Config::Block::Global,
        // read
        [this](uint8_t section, size_t index, uint16_t& value)
        {
            return sys_config_get(static_cast<sys::Config::Section::Global>(section), index, value);
        },

        // write
        [this](uint8_t section, size_t index, uint16_t value)
        {
            return sys_config_set(static_cast<sys::Config::Section::Global>(section), index, value);
        });
}

bool Osc::init()
{
    if (_initialized)
    {
        return true;
    }

    LOG_INF("Init OSC");

    refresh_destinations();

    _shutdown    = false;
    _initialized = true;
    k_sem_give(&_read_wakeup);
    _read_thread.run();
    _send_thread.run();

    if (has_network_identity())
    {
        send_discovery_announcement();
    }

    return true;
}

bool Osc::deinit()
{
    _initialized = false;
    close_listen_socket();

    TxEvent event = {};
    event.control = true;

    {
        const zmisc::LockGuard lock(_queue_lock);
        _queue.reset();
        _queue.insert(event);
    }

    k_sem_give(&_send_wakeup);

    return true;
}

bool Osc::has_network_identity() const
{
    return _network_identity_received.load() &&
           !_network_identity.name().empty() &&
           !_network_identity.ipv4_address().empty();
}

void Osc::read_loop()
{
    while (true)
    {
        if (_shutdown)
        {
            return;
        }

        if (!_initialized)
        {
            k_sem_take(&_read_wakeup, K_FOREVER);
            continue;
        }

        int listen_sock = _listen_sock.load();

        if (listen_sock < 0)
        {
            listen_sock = open_listen_socket();

            if (listen_sock < 0)
            {
                k_sem_take(&_read_wakeup, K_MSEC(LISTEN_SOCKET_RETRY_DELAY_MS));
                continue;
            }

            _listen_sock = listen_sock;
        }

        const bool received = receive_packet(listen_sock);

        if (!received && _shutdown)
        {
            return;
        }

        if (!received && _initialized)
        {
            close_listen_socket();
        }
    }
}

void Osc::send_loop()
{
    int send_sock = -1;

    while (true)
    {
        k_sem_take(&_send_wakeup, K_FOREVER);

        while (true)
        {
            std::optional<TxEvent> queued = {};

            {
                const zmisc::LockGuard lock(_queue_lock);
                queued = _queue.remove();
            }

            if (!queued.has_value())
            {
                break;
            }

            const auto event = queued.value();

            if (event.control)
            {
                if (send_sock >= 0)
                {
                    _hwa.close(send_sock);
                    send_sock = -1;
                }

                if (event.shutdown)
                {
                    return;
                }

                continue;
            }

            if (!_initialized)
            {
                continue;
            }

            if (!has_network_identity())
            {
                LOG_WRN_ONCE("Dropping outbound OSC packets until mDNS publishes network identity");
                continue;
            }

            if (send_sock < 0)
            {
                send_sock = open_send_socket();
            }

            if ((send_sock >= 0) && !send_event(event, send_sock))
            {
                _hwa.close(send_sock);
                send_sock = -1;
            }
        }
    }
}

bool Osc::send_event(const TxEvent& event, int sock)
{
    if (event.size == 0)
    {
        LOG_ERR("Failed to send empty OSC packet");
        return false;
    }

    return send_packet(std::span<const uint8_t>(event.packet.data(), event.size), sock);
}

bool Osc::send_discovery_response(const sockaddr_in& sender, int sock)
{
    if (!has_network_identity())
    {
        return false;
    }

    const uint32_t listen_port = _database.read(database::Config::Section::Global::OscSettings, Setting::ListenPort);

    PacketBuffer packet = {};
    const auto   size   = make_device_info_packet(packet,
                                                  static_cast<uint16_t>(listen_port),
                                                  _network_identity.name(),
                                                  _network_identity.ipv4_address());

    if (!size)
    {
        LOG_ERR("Failed to build OSC discovery response");
        return false;
    }

    bool sent_any = false;

    for (size_t i = 0; i < DESTINATION_COUNT; i++)
    {
        const auto destination_config = destination(i);

        if (!destination_config.has_value())
        {
            continue;
        }

        sockaddr_in dest = sender;
        dest.sin_port    = destination_config->endpoint.sin_port;

        if (!send_packet_to(std::span<const uint8_t>(packet.data(), *size), dest, sock))
        {
            return false;
        }

        sent_any = true;
    }

    if (!sent_any)
    {
        LOG_WRN_ONCE("OSC destination is not configured");
        return false;
    }

    return true;
}

bool Osc::send_discovery_announcement()
{
    const uint32_t listen_port = _database.read(database::Config::Section::Global::OscSettings, Setting::ListenPort);

    if (!has_network_identity())
    {
        return false;
    }

    const int sock = open_send_socket();

    if (sock < 0)
    {
        return false;
    }

    PacketBuffer packet = {};
    const auto   size   = make_device_info_packet(packet,
                                                  static_cast<uint16_t>(listen_port),
                                                  _network_identity.name(),
                                                  _network_identity.ipv4_address());

    if (!size)
    {
        LOG_ERR("Failed to build OSC discovery announcement");
        _hwa.close(sock);
        return false;
    }

    const bool sent = send_packet(std::span<const uint8_t>(packet.data(), *size), sock);

    _hwa.close(sock);

    return sent;
}

bool Osc::send_packet(std::span<const uint8_t> packet, int sock)
{
    const auto now        = k_uptime_get_32();
    bool       send_tried = false;
    bool       sent_any   = false;

    for (size_t i = 0; i < _destinations.size(); i++)
    {
        sockaddr_in endpoint = {};

        {
            const zmisc::LockGuard lock(_destination_lock);

            if (!_destinations.at(i).has_value())
            {
                continue;
            }

            if (retry_active(_destinations.at(i)->retry_at_ms, now))
            {
                continue;
            }

            endpoint = _destinations.at(i)->endpoint;
        }

        send_tried             = true;
        const bool send_result = send_packet_to(packet, endpoint, sock);

        {
            const zmisc::LockGuard lock(_destination_lock);

            if (_destinations.at(i).has_value())
            {
                _destinations.at(i)->retry_at_ms = send_result ? 0 : now + DESTINATION_SEND_RETRY_DELAY_MS;
            }
        }

        if (!send_result)
        {
            continue;
        }

        sent_any = true;
    }

    if (send_tried && !sent_any)
    {
        LOG_WRN("OSC destination send failed; retrying in %u seconds",
                DESTINATION_SEND_RETRY_DELAY_MS / 1000);
    }

    return true;
}

bool Osc::send_packet_to(std::span<const uint8_t> packet, const sockaddr_in& dest, int sock)
{
    const auto                 sent       = _hwa.send(sock,
                                                      packet.data(),
                                                      packet.size(),
                                                      OSC_SEND_FLAGS,
                                                      reinterpret_cast<const sockaddr*>(&dest),
                                                      sizeof(dest));
    [[maybe_unused]] const int send_errno = errno;

    if (sent < 0)
    {
        LOG_WRN("Failed to send OSC packet: %d", send_errno);
        return false;
    }

    signaling::publish(signaling::TrafficSignal{
        .transport = signaling::TrafficTransport::Network,
        .direction = signaling::SignalDirection::Out,
    });

    return true;
}

void Osc::refresh_destinations()
{
    std::array<std::optional<Destination>, DESTINATION_COUNT> destinations = {};

    for (size_t i = 0; i < destinations.size(); i++)
    {
        destinations.at(i) = read_destination_config(i);
    }

    const zmisc::LockGuard lock(_destination_lock);
    _destinations = destinations;
}

bool Osc::has_sendable_destination(uint32_t now)
{
    const zmisc::LockGuard lock(_destination_lock);

    for (const auto& destination : _destinations)
    {
        if (destination.has_value() && !retry_active(destination->retry_at_ms, now))
        {
            return true;
        }
    }

    return false;
}

std::optional<Osc::Destination> Osc::read_destination_config(size_t index) const
{
    if (index >= DESTINATION_SETTINGS.size())
    {
        return {};
    }

    const auto& destination_settings = DESTINATION_SETTINGS.at(index);
    const auto  port                 = _database.read(database::Config::Section::Global::OscSettings, destination_settings.port);

    std::array<uint32_t, IPV4_OCTET_COUNT> octets = {};

    for (size_t i = 0; i < octets.size(); i++)
    {
        octets.at(i) = _database.read(database::Config::Section::Global::OscSettings, destination_settings.octets.at(i));
    }

    uint32_t ipv4 = 0;

    for (size_t i = 0; i < octets.size(); i++)
    {
        ipv4 |= octets.at(i) << ipv4_octet_shift(i);
    }

    if (ipv4 == 0)
    {
        return {};
    }

    Destination destination              = {};
    destination.endpoint.sin_family      = AF_INET;
    destination.endpoint.sin_port        = sys_cpu_to_be16(static_cast<uint16_t>(port));
    destination.endpoint.sin_addr.s_addr = sys_cpu_to_be32(ipv4);

    return destination;
}

std::optional<Osc::Destination> Osc::destination(size_t index)
{
    const zmisc::LockGuard lock(_destination_lock);

    if (index >= _destinations.size())
    {
        return {};
    }

    return _destinations.at(index);
}

int Osc::open_send_socket()
{
    const int sock = _hwa.open_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (sock < 0)
    {
        LOG_ERR("Failed to create OSC send socket: %d", errno);
        return -1;
    }

    return sock;
}

int Osc::open_listen_socket()
{
    const uint32_t port = _database.read(database::Config::Section::Global::OscSettings, Setting::ListenPort);

    sockaddr_in local = {};

    local.sin_family      = AF_INET;
    local.sin_port        = sys_cpu_to_be16(static_cast<uint16_t>(port));
    local.sin_addr.s_addr = 0;

    const int sock = _hwa.open_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (sock < 0)
    {
        LOG_ERR("Failed to create OSC listen socket: %d", errno);
        return -1;
    }

    if (_hwa.bind(sock, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) < 0)
    {
        LOG_ERR("Failed to bind OSC listen socket on port %d: %d",
                port,
                errno);
        _hwa.close(sock);
        return -1;
    }

    LOG_INF("Listening for OSC UDP on port %d", port);

    return sock;
}

bool Osc::receive_packet(int listen_sock)
{
    PacketBuffer packet     = {};
    sockaddr_in  sender     = {};
    socklen_t    sender_len = sizeof(sender);

    const auto received = _hwa.receive(listen_sock,
                                       packet.data(),
                                       packet.size(),
                                       0,
                                       reinterpret_cast<sockaddr*>(&sender),
                                       &sender_len);

    if (received < 0)
    {
        if (!_initialized || (_listen_sock.load() != listen_sock))
        {
            return false;
        }

        LOG_ERR("Failed to receive OSC packet: %d", errno);
        return false;
    }

    if (!sender_allowed(sender))
    {
        LOG_WRN_ONCE("Ignoring OSC packet from sender outside configured destination IP");
        return true;
    }

    const auto payload = std::span<const uint8_t>(packet.data(), static_cast<size_t>(received));

    const auto message = parse_message(payload);

    if (!message)
    {
        LOG_WRN_ONCE("Ignoring malformed OSC packet");
        return true;
    }

    if (message->address() == paths::DISCOVERY.c_str())
    {
        if (!message->empty())
        {
            LOG_WRN_ONCE("Ignoring malformed OSC discovery packet");
            return true;
        }

        signaling::publish(signaling::TrafficSignal{
            .transport = signaling::TrafficTransport::Network,
            .direction = signaling::SignalDirection::In,
        });

        send_discovery_response(sender, listen_sock);
        return true;
    }

    if (message->address() == paths::REFRESH_REQ.c_str())
    {
        if (!message->empty())
        {
            LOG_WRN_ONCE("Ignoring malformed OSC refresh packet");
            return true;
        }

        signaling::publish(signaling::SystemSignal{
            .system_event = signaling::SystemEvent::OscRefreshReq,
        });

        signaling::publish(signaling::TrafficSignal{
            .transport = signaling::TrafficTransport::Network,
            .direction = signaling::SignalDirection::In,
        });

        return true;
    }

    if (handle_message(*message))
    {
        signaling::publish(signaling::TrafficSignal{
            .transport = signaling::TrafficTransport::Network,
            .direction = signaling::SignalDirection::In,
        });
    }

    return true;
}

bool Osc::sender_allowed(const sockaddr_in& sender)
{
    const bool restricted = _database.read(database::Config::Section::Global::OscSettings,
                                           Setting::RestrictIncomingToDestIp) != 0;

    if (!restricted)
    {
        return true;
    }

    for (size_t i = 0; i < DESTINATION_COUNT; i++)
    {
        const auto destination_config = destination(i);

        if (!destination_config.has_value())
        {
            continue;
        }

        if (sender.sin_addr.s_addr == destination_config->endpoint.sin_addr.s_addr)
        {
            return true;
        }
    }

    return false;
}

void Osc::close_listen_socket()
{
    const int listen_sock = _listen_sock.exchange(-1);

    if (listen_sock >= 0)
    {
        _hwa.close(listen_sock);
    }
}

void Osc::reset_send_state()
{
    const zmisc::LockGuard lock(_queue_lock);
    _queue.reset();
}

bool Osc::handle_message(const OscMessageView& message)
{
    if (const auto basic_output_index = paths::parse_indexed(message.address(), paths::BASIC_OUTPUT.c_str()))
    {
        const auto value = message.arg<OscInt32>(0);

        if (!value)
        {
            LOG_WRN_ONCE("Ignoring malformed OSC packet");
            return false;
        }

        signaling::publish(signaling::OscIoSignal{
            .source          = signaling::IoEventSource::BasicOutput,
            .component_index = *basic_output_index,
            .int32_value     = value,
            .direction       = signaling::SignalDirection::In,
        });

        return true;
    }

    if (const auto strip_index = paths::parse_indexed(message.address(), paths::STRIP.c_str()))
    {
        if (message.type_tags() != ",iiii")
        {
            LOG_WRN_ONCE("Ignoring malformed OSC strip command");
            return false;
        }

        const auto argument = [&message](size_t position, uint8_t maximum)
        {
            return static_cast<uint8_t>(std::clamp<int32_t>(*message.arg<OscInt32>(position), 0, maximum));
        };

        signaling::publish(signaling::OscStripSignal{
            .index      = *strip_index,
            .red        = argument(0, UINT8_MAX),
            .green      = argument(1, UINT8_MAX),
            .blue       = argument(2, UINT8_MAX),
            .brightness = argument(3, io::outputs::OUTPUT_LEVEL_MAX),
            .direction  = signaling::SignalDirection::In,
        });

        return true;
    }

    LOG_WRN_ONCE("Ignoring unsupported OSC address");

    return false;
}

std::optional<uint8_t> Osc::sys_config_get(sys::Config::Section::Global section, size_t index, uint16_t& value)
{
    if (section != sys::Config::Section::Global::OscSettings)
    {
        return {};
    }

    uint32_t read_value = 0;

    auto result = _database.read(util::Conversion::sys_2_db_section(section), index, read_value)
                      ? sys::Config::Status::Ack
                      : sys::Config::Status::ErrorRead;

    value = read_value;
    return result;
}

std::optional<uint8_t> Osc::sys_config_set(sys::Config::Section::Global section, size_t index, uint16_t value)
{
    if (section != sys::Config::Section::Global::OscSettings)
    {
        return {};
    }

    auto setting             = static_cast<Setting>(index);
    bool destination_changed = false;

    switch (setting)
    {
    case Setting::RestrictIncomingToDestIp:
    {
        if (value > 1)
        {
            return sys::Config::Status::ErrorNewValue;
        }
    }
    break;

    case Setting::Dest1Ipv4Octet0:
    case Setting::Dest1Ipv4Octet1:
    case Setting::Dest1Ipv4Octet2:
    case Setting::Dest1Ipv4Octet3:
    case Setting::Dest2Ipv4Octet0:
    case Setting::Dest2Ipv4Octet1:
    case Setting::Dest2Ipv4Octet2:
    case Setting::Dest2Ipv4Octet3:
    case Setting::Dest3Ipv4Octet0:
    case Setting::Dest3Ipv4Octet1:
    case Setting::Dest3Ipv4Octet2:
    case Setting::Dest3Ipv4Octet3:
    case Setting::Dest4Ipv4Octet0:
    case Setting::Dest4Ipv4Octet1:
    case Setting::Dest4Ipv4Octet2:
    case Setting::Dest4Ipv4Octet3:
    {
        if (value > IPV4_OCTET_MAX)
        {
            return sys::Config::Status::ErrorNewValue;
        }

        destination_changed = true;
    }
    break;

    case Setting::Dest1Port:
    case Setting::Dest2Port:
    case Setting::Dest3Port:
    case Setting::Dest4Port:
    {
        if ((value == 0) || (value > UDP_PORT_MAX))
        {
            return sys::Config::Status::ErrorNewValue;
        }

        destination_changed = true;
    }
    break;

    case Setting::ListenPort:
    {
        if ((value == 0) || (value > UDP_PORT_MAX))
        {
            return sys::Config::Status::ErrorNewValue;
        }
    }
    break;

    default:
        return sys::Config::Status::ErrorIndex;
    }

    const auto result = _database.update(util::Conversion::sys_2_db_section(section), index, value)
                            ? sys::Config::Status::Ack
                            : sys::Config::Status::ErrorWrite;

    if (result != sys::Config::Status::Ack)
    {
        return result;
    }

    if ((setting == Setting::ListenPort) && _initialized)
    {
        close_listen_socket();
    }

    if (destination_changed)
    {
        refresh_destinations();
        reset_send_state();
    }

    return result;
}
