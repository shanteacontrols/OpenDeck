/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"

#include "firmware/src/io/microphone/builder/builder.h"

using namespace opendeck::firmware::io::microphone;

namespace
{
    class MicrophoneCaptureTest : public ::testing::Test
    {
        protected:
        Builder     _builder;
        Microphone& _mic     = _builder.instance();
        HwaTest&    _hwa     = _builder._hwa;
        k_sem       _reading = {};
        k_sem       _release = {};
        k_sem       _stopped = {};
        k_tid_t     _owner   = nullptr;

        void SetUp() override
        {
            k_sem_init(&_reading, 0, 1);
            k_sem_init(&_release, 0, 1);
            k_sem_init(&_stopped, 0, 1);
            EXPECT_CALL(_hwa, sample_rate()).Times(AnyNumber()).WillRepeatedly(Return(16000));
            Microphone::resume();
        }

        void TearDown() override
        {
            k_sem_give(&_release);
            _mic.deinit();
            Microphone::freeze();
        }

        Hwa::ReadResult wait_for_release(uint16_t timeout_ms)
        {
            k_sem_give(&_reading);
            k_sem_take(&_release, K_MSEC(timeout_ms));

            return { Hwa::ReadStatus::Timeout, {} };
        }
    };
}    // namespace

TEST_F(MicrophoneCaptureTest, RejectsBackendFailureBeforeStart)
{
    EXPECT_CALL(_hwa, init()).WillOnce(Return(false));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_CALL(_hwa, read(_)).Times(0);
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, RejectsInvalidSampleRateBeforeStart)
{
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, sample_rate()).WillOnce(Return(0));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, RejectsUnsupportedFrequencyFilterRateBeforeStart)
{
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, sample_rate()).WillOnce(Return(4000));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, RetriesStartFailureOnTheWorker)
{
    InSequence sequence;

    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(false)).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, ShutdownBeforeInitLeavesBackendIdle)
{
    EXPECT_CALL(_hwa, init()).Times(0);
    EXPECT_CALL(_hwa, start()).Times(0);
    _mic.deinit();
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, ReadsBlocksAndTimeoutsOnTheCaptureThread)
{
    static constexpr int16_t SAMPLES[] = { -1, 1 };
    InSequence               sequence;

    EXPECT_CALL(_hwa, init()).WillOnce([caller = k_current_get()]()
                                       {
                                           return caller == k_current_get();
                                       });
    EXPECT_CALL(_hwa, start()).WillOnce([this]()
                                        {
                                            _owner = k_current_get();

                                            return true;
                                        });
    EXPECT_CALL(_hwa, read(Gt(0))).WillOnce(Return(Hwa::ReadResult{ Hwa::ReadStatus::Ok, SAMPLES }));
    EXPECT_CALL(_hwa, read(Gt(0))).WillOnce(Return(Hwa::ReadResult{ Hwa::ReadStatus::Timeout, {} }));
    EXPECT_CALL(_hwa, read(Gt(0))).WillRepeatedly([this](uint16_t timeout_ms)
                                                  {
                                                      EXPECT_EQ(_owner, k_current_get());

                                                      return wait_for_release(timeout_ms);
                                                  });
    EXPECT_CALL(_hwa, stop()).WillOnce([caller = k_current_get()]()
                                       {
                                           EXPECT_EQ(caller, k_current_get());

                                           return true;
                                       });
    ASSERT_TRUE(_mic.init());
    ASSERT_TRUE(_mic.init());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    EXPECT_NE(_owner, k_current_get());
    _mic.deinit();
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, StopsAndRestartsAfterReadFailure)
{
    InSequence sequence;

    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillOnce(Return(Hwa::ReadResult{ Hwa::ReadStatus::Error, {} }));
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, PausesCaptureWhenFrozenAndCanShutdownWhileFrozen)
{
    Microphone::freeze();
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce([this]()
                                       {
                                           k_sem_give(&_stopped);

                                           return true;
                                       })
        .WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    EXPECT_NE(0, k_sem_take(&_reading, K_NO_WAIT));
    Microphone::resume();
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    Microphone::freeze();
    k_sem_give(&_release);
    ASSERT_EQ(0, k_sem_take(&_stopped, K_SECONDS(1)));
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, CanShutdownBeforeFirstResume)
{
    Microphone::freeze();
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_CALL(_hwa, read(_)).Times(0);
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    _mic.deinit();
    EXPECT_FALSE(_mic.init());
}
