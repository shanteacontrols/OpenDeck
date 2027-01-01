/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/dfu/dfu_stream_parser/shared/common.h"

#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

namespace opendeck::tests::dfu_stream_parser
{
    /**
     * @brief Appends a 32-bit field to the simulated firmware stream.
     *
     * @param data Destination stream.
     * @param value Field value to append.
     */
    inline void append_u32(std::vector<uint8_t>& data, const uint32_t value)
    {
        constexpr uint32_t BYTE_MASK      = 0xFF;
        constexpr uint8_t  BITS_PER_OCTET = 8;

        for (size_t i = 0; i < sizeof(value); i++)
        {
            data.push_back((value >> (i * BITS_PER_OCTET)) & BYTE_MASK);
        }
    }

    /**
     * @brief Builds a firmware update stream for parser tests.
     *
     * @param payload Firmware bytes to include.
     * @param target_uid Device identifier encoded in the update header.
     * @param format_version Format version stored in the update header.
     * @param end_command Marker placed after the encoded payload.
     *
     * @return Encoded stream containing the supplied payload.
     */
    inline std::vector<uint8_t> make_stream(std::span<const uint8_t> payload,
                                            const uint32_t           target_uid     = OPENDECK_TARGET_UID,
                                            const uint32_t           format_version = opendeck::common::dfu::dfu_stream_parser::FORMAT_VERSION,
                                            const uint32_t           end_command    = opendeck::common::dfu::dfu_stream_parser::END_COMMAND)
    {
        std::vector<uint8_t> stream;

        append_u32(stream, opendeck::common::dfu::dfu_stream_parser::START_COMMAND);
        append_u32(stream, format_version);
        append_u32(stream, target_uid);
        append_u32(stream, payload.size());
        stream.insert(stream.end(), payload.begin(), payload.end());
        append_u32(stream, end_command);

        return stream;
    }

    /**
     * @brief Builds a firmware update stream for parser tests.
     *
     * @param payload Firmware bytes to include.
     * @param target_uid Device identifier encoded in the update header.
     * @param format_version Format version stored in the update header.
     * @param end_command Marker placed after the encoded payload.
     *
     * @return Encoded stream containing the supplied payload.
     */
    inline std::vector<uint8_t> make_stream(std::initializer_list<uint8_t> payload,
                                            const uint32_t                 target_uid     = OPENDECK_TARGET_UID,
                                            const uint32_t                 format_version = opendeck::common::dfu::dfu_stream_parser::FORMAT_VERSION,
                                            const uint32_t                 end_command    = opendeck::common::dfu::dfu_stream_parser::END_COMMAND)
    {
        return make_stream(std::span<const uint8_t>(payload.begin(), payload.size()), target_uid, format_version, end_command);
    }
}    // namespace opendeck::tests::dfu_stream_parser
