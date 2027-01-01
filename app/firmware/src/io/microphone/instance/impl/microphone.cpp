/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/microphone.h"
#include "firmware/src/io/microphone/shared/common.h"
#include "firmware/src/util/thread_sleep.h"

#include <zephyr/logging/log.h>

using namespace opendeck::firmware;
using namespace opendeck::firmware::io::microphone;

namespace
{
    LOG_MODULE_REGISTER(microphone, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT
}    // namespace

Microphone::Microphone(Hwa& hwa, Database& database)
    : _hwa(hwa)
    , _thread([this]()
              {
                  capture();
              })
{
    database.register_layout_init_provider(
        database::Config::Section::Microphone::Setting,
        [](size_t index) -> std::optional<uint32_t>
        {
            switch (static_cast<Setting>(index))
            {
            case Setting::Attack:
                return DEFAULT_ATTACK_MS;

            case Setting::Release:
                return DEFAULT_RELEASE_MS;

            case Setting::DetectionLevel:
                return DEFAULT_DETECTION_LEVEL;

            case Setting::TransientSensitivity:
                return DEFAULT_TRANSIENT_SENSITIVITY;

            case Setting::ReportInterval:
                return DEFAULT_REPORT_INTERVAL_MS;

            default:
                return {};
            }
        });
}

Microphone::~Microphone()
{
    shutdown();
}

bool Microphone::init()
{
    if (_state != State::Idle)
    {
        return _state == State::Running;
    }

    if (!_hwa.init())
    {
        LOG_ERR("Microphone backend initialization failed");
        return false;
    }

    const auto sample_rate = _hwa.sample_rate();

    if (!_amplitude.configure({}, sample_rate))
    {
        LOG_ERR("Microphone amplitude configuration failed");
        return false;
    }

    if (!_frequency.configure(sample_rate))
    {
        LOG_ERR("Microphone frequency configuration failed");
        return false;
    }

    if (!_thread.run())
    {
        return false;
    }

    _state = State::Running;

    return true;
}

void Microphone::deinit()
{
    shutdown();
}

void Microphone::shutdown()
{
    const auto previous = _state.exchange(State::Stopped);

    _thread.destroy();

    if (previous == State::Running && !_hwa.stop())
    {
        LOG_ERR("Microphone stop failed");
    }
}

void Microphone::capture()
{
    bool running = false;

    while (_state != State::Stopped)
    {
        if (is_frozen())
        {
            if (running && !_hwa.stop())
            {
                util::thread_sleep(RETRY_DELAY_MS);
                continue;
            }

            running = false;

            wait_until_running();
            continue;
        }

        if (!running)
        {
            running = _hwa.start();

            if (!running)
            {
                LOG_WRN("Microphone start failed");
                util::thread_sleep(RETRY_DELAY_MS);
                continue;
            }

            _amplitude.reset();
            _frequency.reset();
            _events.reset();
        }

        const auto block = _hwa.read(READ_TIMEOUT_MS);

        if (block.status == Hwa::ReadStatus::Ok)
        {
            const auto amplitude = _amplitude.process(block.samples);

            _frequency.process(block.samples);
            _events.process(amplitude, k_uptime_get());
        }
        else if (block.status == Hwa::ReadStatus::Error)
        {
            LOG_WRN("Microphone read failed");

            running = !_hwa.stop();

            util::thread_sleep(RETRY_DELAY_MS);
        }
    }
}
