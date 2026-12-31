/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <zephyr/devicetree.h>

#include <array>
#include <cstddef>

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief Resolves logical output indices against the physical driver order.
     */
    class Remap
    {
        public:
        /**
         * @brief Maps one logical output index to the physical output index.
         *
         * @param logical Logical output index.
         *
         * @return Physical output index.
         */
        static constexpr size_t physical(size_t logical)
        {
#if CONFIG_PROJECT_TARGET_BASIC_OUTPUT_HAS_REMAP
            return INDEX_REMAP[logical];
#else
            return logical;
#endif
        }

        /**
         * @brief Maps one physical output index back to its logical index.
         *
         * @param physical Physical output index.
         *
         * @return Logical output index when remapped, otherwise the original index.
         */
        static constexpr size_t logical(size_t physical)
        {
#if CONFIG_PROJECT_TARGET_BASIC_OUTPUT_HAS_REMAP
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
#if CONFIG_PROJECT_TARGET_BASIC_OUTPUT_HAS_REMAP
#define OPENDECK_OUTPUT_REMAP_ENTRY(index, _) DT_PROP_BY_IDX(DT_NODELABEL(opendeck_outputs), index_remap, index)

        inline static constexpr std::array<size_t, CONFIG_PROJECT_TARGET_BASIC_OUTPUT_LOGICAL_COUNT> INDEX_REMAP = {
            LISTIFY(CONFIG_PROJECT_TARGET_BASIC_OUTPUT_LOGICAL_COUNT, OPENDECK_OUTPUT_REMAP_ENTRY, (, ))
        };
#undef OPENDECK_OUTPUT_REMAP_ENTRY
#endif
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
