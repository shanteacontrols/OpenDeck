/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <zephyr/devicetree.h>

#include <array>
#include <cstddef>

namespace opendeck::firmware::io::inputs::digital
{
    /**
     * @brief Resolves logical digital indices to the underlying physical scan order.
     */
    class Remap
    {
        public:
        /**
         * @brief Maps one logical switch/digital input index to the physical index.
         *
         * @param logical Logical digital input index.
         *
         * @return Physical digital input index.
         */
        static constexpr size_t physical(size_t logical)
        {
#if CONFIG_PROJECT_TARGET_SWITCH_HAS_REMAP
            return INDEX_REMAP[logical];
#else
            return logical;
#endif
        }

        /**
         * @brief Maps one physical switch/digital input index back to its logical index.
         *
         * @param physical Physical digital input index.
         *
         * @return Logical digital input index when remapped, otherwise the original index.
         */
        static constexpr size_t logical(size_t physical)
        {
#if CONFIG_PROJECT_TARGET_SWITCH_HAS_REMAP
            for (size_t i = 0; i < INDEX_REMAP.size(); i++)
            {
                if (INDEX_REMAP[i] == physical)
                {
                    return i;
                }
            }
#endif
            return physical;
        }

        private:
#if CONFIG_PROJECT_TARGET_SWITCH_HAS_REMAP
#define OPENDECK_SWITCH_REMAP_ENTRY(index, _) DT_PROP_BY_IDX(DT_NODELABEL(opendeck_switches), index_remap, index)

        inline static constexpr std::array<size_t, CONFIG_PROJECT_TARGET_SWITCH_LOGICAL_COUNT> INDEX_REMAP = {
            LISTIFY(CONFIG_PROJECT_TARGET_SWITCH_LOGICAL_COUNT, OPENDECK_SWITCH_REMAP_ENTRY, (, ))
        };
#undef OPENDECK_SWITCH_REMAP_ENTRY
#endif
    };
}    // namespace opendeck::firmware::io::inputs::digital
