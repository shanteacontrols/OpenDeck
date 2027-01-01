/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/osc/shared/packet.h"
#include "firmware/src/signaling/signaling.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>

namespace opendeck::firmware::protocol::osc::internal
{
    /**
     * @brief Writes OSC packet fields into a fixed packet buffer.
     */
    class PacketWriter
    {
        public:
        /**
         * @brief Creates a writer which appends OSC data into the provided packet buffer.
         *
         * @param buffer Writable storage for the OSC packet.
         */
        explicit PacketWriter(std::span<uint8_t> buffer);

        /**
         * @brief Appends the OSC address.
         *
         * @param value OSC address pattern to encode.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_address(std::string_view value);

        /**
         * @brief Appends the OSC address with a numeric component index suffix.
         *
         * @param address Address prefix and numeric component index.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_address(OscIndexedAddress address);

        /**
         * @brief Appends the OSC type-tag string.
         *
         * @param value OSC type tag string.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_type_tags(std::string_view value);

        /**
         * @brief Appends one typed OSC argument.
         *
         * @param arg Typed OSC argument to encode.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        template<typename Arg>
        bool add_arg(const Arg& arg)
        {
            if constexpr (std::is_same_v<Arg, OscInt32>)
            {
                return add_int32(arg.value);
            }

            if constexpr (std::is_same_v<Arg, OscString>)
            {
                return add_string(arg.value);
            }

            if constexpr (std::is_same_v<Arg, OscFloat32>)
            {
                return add_float32(arg.value);
            }

            static_assert(std::is_same_v<Arg, OscInt32> ||
                              std::is_same_v<Arg, OscString> ||
                              std::is_same_v<Arg, OscFloat32>,
                          "Unsupported OSC argument type");

            return false;
        }

        /**
         * @brief Returns the number of packet bytes written so far.
         *
         * @return Number of bytes written to the packet buffer.
         */
        size_t size() const;

        private:
        /**
         * @brief Appends a null-terminated OSC string and pads it to a 4-byte boundary.
         *
         * @param value String to encode with a terminator and padding.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_string(std::string_view value);

        /**
         * @brief Appends raw bytes without OSC string padding.
         *
         * @param value Raw bytes to append.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_bytes(std::string_view value);

        /**
         * @brief Appends a raw byte without OSC string padding.
         *
         * @param value Byte to append.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_byte(uint8_t value);

        /**
         * @brief Appends a decimal number without OSC string padding.
         *
         * @param value Index to render as decimal digits.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_decimal(size_t value);

        /**
         * @brief Pads the packet to the next OSC 4-byte boundary.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool pad();

        /**
         * @brief Appends one big-endian 32-bit integer OSC argument.
         *
         * @param value Signed 32-bit argument.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_int32(int32_t value);

        /**
         * @brief Appends one big-endian 32-bit floating-point OSC argument.
         *
         * @param value Floating-point argument.
         *
         * @return `true` if the encoded data fits in the remaining packet space.
         */
        bool add_float32(float value);

        std::span<uint8_t> _buffer;
        size_t             _offset = 0;
    };

    /**
     * @brief Builds one OSC packet using the provided address representation.
     *
     * @param packet Packet buffer to fill.
     * @param address OSC address string or indexed address descriptor.
     * @param args OSC arguments to append.
     *
     * @return Number of bytes written, or empty if encoding does not fit.
     */
    template<typename Address, typename... Args>
    std::optional<size_t> make_packet_impl(PacketBuffer& packet, Address address, const Args&... args)
    {
        packet.fill(0);

        PacketWriter writer(packet);

        if (!writer.add_address(address))
        {
            return {};
        }

        std::array<char, sizeof...(Args) + 2> type_tags = {
            ',',
            Args::TYPE_TAG...,
            '\0',
        };

        if (!writer.add_type_tags(std::string_view(type_tags.data(), type_tags.size() - 1)))
        {
            return {};
        }

        if (!(writer.add_arg(args) && ...))
        {
            return {};
        }

        return writer.size();
    }
}    // namespace opendeck::firmware::protocol::osc::internal
