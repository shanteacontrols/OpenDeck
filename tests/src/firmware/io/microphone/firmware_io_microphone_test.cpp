/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/hwa/hw/hwa_hw.h"
#include "firmware/src/io/microphone/hwa/stub/hwa_stub.h"
#include "firmware/src/io/microphone/hwa/test/hwa_test.h"

#include <zephyr/audio/dmic.h>
#include <cerrno>

using namespace opendeck::firmware::io::microphone;

namespace
{
    constexpr size_t   BLOCK_BYTES     = 640;
    constexpr int16_t  FIRST_SAMPLE    = -123;
    constexpr int      READ_COUNT      = 10;
    constexpr uint16_t READ_TIMEOUT_MS = 25;

    /**
     * @brief Injects driver errors while allocating real blocks from the reader's slab.
     *
     * Recording the returned pointer lets tests verify that read() exposes the
     * same storage and releases it before requesting another block.
     */
    struct FakeDmic
    {
        k_mem_slab* slab;
        void*       block;
        int         configure_error;
        int         trigger_error;
        int         read_error;
        int32_t     timeout;
        bool        short_block;
    };

    FakeDmic fake = {};

    int configure(const device*, dmic_cfg* cfg)
    {
        EXPECT_EQ(cfg->channel.req_num_chan, 1);
        EXPECT_EQ(cfg->channel.req_num_streams, 1);
        EXPECT_EQ(cfg->streams->pcm_width, 16);
        EXPECT_EQ(cfg->streams->pcm_rate, 16000);
        EXPECT_EQ(cfg->streams->block_size, BLOCK_BYTES);

        fake.slab = cfg->streams->mem_slab;

        return fake.configure_error;
    }

    int trigger(const device*, enum dmic_trigger)
    {
        return fake.trigger_error;
    }

    int read_pcm(const device*, uint8_t stream, void** buffer, size_t* size, int32_t timeout)
    {
        EXPECT_EQ(stream, 0);
        EXPECT_EQ(k_mem_slab_num_used_get(fake.slab), 0);

        fake.timeout = timeout;

        if (fake.read_error)
        {
            return fake.read_error;
        }

        *size   = fake.short_block ? BLOCK_BYTES - 1 : BLOCK_BYTES;
        int ret = k_mem_slab_alloc(fake.slab, buffer, K_NO_WAIT);

        if (!ret)
        {
            fake.block = *buffer;

            static_cast<int16_t*>(*buffer)[0] = FIRST_SAMPLE;
        }

        return ret;
    }

    DEVICE_API(dmic, mock_api) = { configure, trigger, read_pcm };
}    // namespace

DEVICE_DT_DEFINE(DT_NODELABEL(mock_mic), nullptr, nullptr, nullptr, nullptr, POST_KERNEL, 80, &mock_api);

namespace
{
    class MicrophoneTest : public testing::Test
    {
        protected:
        HwaHw _mic;

        void SetUp() override
        {
            fake = {};
        }
    };

    TEST(Microphone, DestructionReleasesBorrowedBlock)
    {
        fake = {};

        {
            HwaHw mic;
            ASSERT_TRUE(mic.init());
            ASSERT_TRUE(mic.start());
            ASSERT_EQ(mic.read(30).status, Hwa::ReadStatus::Ok);
        }

        EXPECT_EQ(k_mem_slab_num_used_get(fake.slab), 0);
    }

    TEST_F(MicrophoneTest, LifecycleAndRetries)
    {
        EXPECT_FALSE(_mic.start());
        EXPECT_EQ(_mic.read(1).status, Hwa::ReadStatus::Error);

        fake.configure_error = -EINVAL;

        EXPECT_FALSE(_mic.init());

        fake.configure_error = 0;

        ASSERT_TRUE(_mic.init());
        EXPECT_EQ(_mic.sample_rate(), 16000);

        fake.trigger_error = -EIO;

        EXPECT_FALSE(_mic.start());

        fake.trigger_error = 0;

        ASSERT_TRUE(_mic.start());
        ASSERT_EQ(_mic.read(30).status, Hwa::ReadStatus::Ok);

        fake.trigger_error = -EIO;

        EXPECT_FALSE(_mic.stop());
        EXPECT_EQ(k_mem_slab_num_used_get(fake.slab), 0);

        fake.trigger_error = 0;

        EXPECT_TRUE(_mic.stop());
        EXPECT_EQ(_mic.read(1).status, Hwa::ReadStatus::Error);
        EXPECT_TRUE(_mic.start());
    }

    TEST_F(MicrophoneTest, BorrowsOneBlockUntilNextReadOrStop)
    {
        ASSERT_TRUE(_mic.init());
        ASSERT_TRUE(_mic.start());

        for (int i = 0; i < READ_COUNT; ++i)
        {
            auto result = _mic.read(READ_TIMEOUT_MS);

            ASSERT_EQ(result.status, Hwa::ReadStatus::Ok);
            ASSERT_EQ(result.samples.size(), 320);
            EXPECT_EQ(result.samples.data(), fake.block);
            EXPECT_EQ(result.samples[0], FIRST_SAMPLE);
            EXPECT_EQ(fake.timeout, READ_TIMEOUT_MS);
            EXPECT_EQ(k_mem_slab_num_used_get(fake.slab), 1);
        }

        EXPECT_TRUE(_mic.stop());
        EXPECT_EQ(k_mem_slab_num_used_get(fake.slab), 0);
    }

    TEST_F(MicrophoneTest, TimeoutAndInvalidBlocksDoNotLeak)
    {
        ASSERT_TRUE(_mic.init());
        ASSERT_TRUE(_mic.start());
        ASSERT_EQ(_mic.read(30).status, Hwa::ReadStatus::Ok);

        fake.read_error = -EAGAIN;

        EXPECT_EQ(_mic.read(10).status, Hwa::ReadStatus::Timeout);

        fake.read_error = -EBUSY;

        EXPECT_EQ(_mic.read(0).status, Hwa::ReadStatus::Timeout);

        fake.read_error = -EIO;

        EXPECT_EQ(_mic.read(10).status, Hwa::ReadStatus::Error);

        fake.read_error  = 0;
        fake.short_block = true;

        EXPECT_EQ(_mic.read(10).status, Hwa::ReadStatus::Error);
        EXPECT_EQ(k_mem_slab_num_used_get(fake.slab), 0);
    }
}    // namespace
