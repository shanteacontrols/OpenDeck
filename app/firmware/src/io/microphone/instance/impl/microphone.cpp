/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/microphone.h"
#include "firmware/src/io/microphone/instance/impl/gain.h"
#include "firmware/src/io/microphone/shared/common.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"
#include "firmware/src/util/conversion/conversion.h"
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
    , _database(database)
    , _thread([this]()
              {
                  capture();
              })
{
    k_sem_init(&_capture_wakeup, 0, 1);

    _database.register_layout_init_provider(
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

    ConfigHandler.register_config(
        sys::Config::Block::Microphone,
        // read
        [this](uint8_t section, size_t index, uint16_t& value)
        {
            return sys_config_get(static_cast<sys::Config::Section::Microphone>(section), index, value);
        },

        // write
        [this](uint8_t section, size_t index, uint16_t value)
        {
            return sys_config_set(static_cast<sys::Config::Section::Microphone>(section), index, value);
        });

    signaling::subscribe<signaling::SystemSignal>(
        [this](const signaling::SystemSignal& signal)
        {
            if (signal.system_event == signaling::SystemEvent::PresetChanged)
            {
                k_sem_give(&_capture_wakeup);
            }
        });

    signaling::subscribe<signaling::ForcedRefreshStart>(
        [this](const signaling::ForcedRefreshStart&)
        {
            // Capture resumes with fresh measurements after the refresh freeze.
            _refresh_requested = true;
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

    k_sem_give(&_capture_wakeup);
    _thread.destroy();

    if (previous == State::Running && !_hwa.stop())
    {
        LOG_ERR("Microphone stop failed");
    }
}

Microphone::DatabaseInfo Microphone::read_database_info() const
{
    constexpr auto SECTION = database::Config::Section::Microphone::Setting;

    return {
        .amplitude_enabled           = _database.read(SECTION, Setting::EnableAmplitude) != 0,
        .frequency_enabled           = _database.read(SECTION, Setting::EnableFrequency) != 0,
        .sound_detection_enabled     = _database.read(SECTION, Setting::EnableSoundDetection) != 0,
        .transient_detection_enabled = _database.read(SECTION, Setting::EnableTransientDetection) != 0,
        .gain_db                     = static_cast<uint16_t>(_database.read(SECTION, Setting::Gain)),
        .report_interval_ms          = static_cast<uint16_t>(_database.read(SECTION, Setting::ReportInterval)),
        .amplitude                   = {
            .attack_ms        = static_cast<uint16_t>(_database.read(SECTION, Setting::Attack)),
            .release_ms       = static_cast<uint16_t>(_database.read(SECTION, Setting::Release)),
            .noise_gate_level = static_cast<uint16_t>(_database.read(SECTION, Setting::NoiseGateLevel)),
        },
        .events = {
            .detection_level       = static_cast<uint16_t>(_database.read(SECTION, Setting::DetectionLevel)),
            .transient_sensitivity = static_cast<uint16_t>(_database.read(SECTION, Setting::TransientSensitivity)),
        },
    };
}

void Microphone::capture()
{
    bool running = false;
    auto preset  = _database.current_preset();

    while (_state != State::Stopped)
    {
        const auto current_preset = _database.current_preset();
        const bool frozen         = is_frozen();
        const auto info           = frozen ? DatabaseInfo{} : read_database_info();

        if (!info.amplitude_enabled && !info.frequency_enabled && !info.sound_detection_enabled && !info.transient_detection_enabled)
        {
            if (running && !_hwa.stop())
            {
                util::thread_sleep(RETRY_DELAY_MS);
                continue;
            }

            running = false;

            if (frozen)
            {
                wait_until_running();
            }
            else
            {
                k_sem_take(&_capture_wakeup, K_FOREVER);
            }

            continue;
        }

        if (!running && !_hwa.start())
        {
            LOG_WRN("Microphone start failed");
            util::thread_sleep(RETRY_DELAY_MS);
            continue;
        }

        if (!running || preset != current_preset)
        {
            _amplitude.reset();
            _frequency.reset();
            _events.reset();

            _refresh_requested = true;
        }

        running = true;
        preset  = current_preset;

        const auto block = _hwa.read(READ_TIMEOUT_MS);

        if (block.status == Hwa::ReadStatus::Ok)
        {
            if (preset == _database.current_preset() && !is_frozen())
            {
                process(block.samples, info);
            }
        }
        else if (block.status == Hwa::ReadStatus::Error)
        {
            LOG_WRN("Microphone read failed");

            running = !_hwa.stop();

            util::thread_sleep(RETRY_DELAY_MS);
        }
    }
}

void Microphone::process(std::span<int16_t> samples, const DatabaseInfo& info)
{
    apply_gain(samples, info.gain_db);

    const auto now    = k_uptime_get();
    const bool detect = info.sound_detection_enabled || info.transient_detection_enabled;

    Amplitude::Result amplitude = {};
    Frequency::Result frequency = {};
    Events::Result    events    = {};

    if (info.amplitude_enabled || detect || info.amplitude.noise_gate_level != 0)
    {
        _amplitude.update_config(info.amplitude);

        amplitude = _amplitude.process(samples);
    }
    else
    {
        _amplitude.reset();
    }

    if (detect)
    {
        _events.update_config(info.events);

        events = _events.process(amplitude, now);
    }
    else
    {
        _events.reset();
    }

    if (info.frequency_enabled && !amplitude.gated)
    {
        frequency = _frequency.process(samples);
    }
    else
    {
        _frequency.reset();
    }

    publish_result(info, amplitude, frequency, events, now);
}

void Microphone::publish_result(const DatabaseInfo& info, const Amplitude::Result& amplitude, const Frequency::Result& frequency, const Events::Result& events, int64_t now)
{
    if (_refresh_requested.exchange(false))
    {
        _mapper.reset();
        _last_amplitude_ms.reset();
        _last_frequency_ms.reset();
    }

    if (!info.amplitude_enabled)
    {
        _mapper.reset_amplitude();
        _last_amplitude_ms.reset();
    }
    else if (!_last_amplitude_ms || now - *_last_amplitude_ms >= info.report_interval_ms)
    {
        if (const auto result = _mapper.amplitude_result(amplitude))
        {
            if (signaling::publish(*result))
            {
                _last_amplitude_ms = now;
            }
            else
            {
                _mapper.reset_amplitude();
            }
        }
    }

    if (!info.frequency_enabled)
    {
        _mapper.reset_frequency();
        _last_frequency_ms.reset();
    }
    else if (!_last_frequency_ms || now - *_last_frequency_ms >= info.report_interval_ms)
    {
        if (const auto result = _mapper.frequency_result(frequency))
        {
            if (signaling::publish(*result))
            {
                _last_frequency_ms = now;
            }
            else
            {
                _mapper.reset_frequency();
            }
        }
    }

    if (info.sound_detection_enabled)
    {
        if (const auto result = _mapper.sound_result(events.sound_detected); result && !signaling::publish(*result))
        {
            _mapper.reset_sound();
        }
    }
    else
    {
        _mapper.reset_sound();
    }

    if (info.transient_detection_enabled)
    {
        if (const auto result = Mapper::transient_result(events))
        {
            signaling::publish(*result);
        }
    }
}

std::optional<uint8_t> Microphone::sys_config_get(sys::Config::Section::Microphone section, size_t index, uint16_t& value)
{
    if (section != sys::Config::Section::Microphone::Setting)
    {
        return {};
    }

    uint32_t read_value = 0;

    if (index >= static_cast<size_t>(Setting::Count) || !_database.read(util::Conversion::sys_2_db_section(section), index, read_value))
    {
        return sys::Config::Status::ErrorRead;
    }

    value = static_cast<uint16_t>(read_value);

    return sys::Config::Status::Ack;
}

std::optional<uint8_t> Microphone::sys_config_set(sys::Config::Section::Microphone section, size_t index, uint16_t value)
{
    if (section != sys::Config::Section::Microphone::Setting)
    {
        return {};
    }

    if (index >= static_cast<size_t>(Setting::Count))
    {
        return sys::Config::Status::ErrorWrite;
    }

    bool valid        = false;
    bool wake_capture = false;

    switch (static_cast<Setting>(index))
    {
    case Setting::EnableAmplitude:
    case Setting::EnableFrequency:
    case Setting::EnableSoundDetection:
    case Setting::EnableTransientDetection:
    {
        valid        = value <= 1;
        wake_capture = value != 0;
    }
    break;

    case Setting::Gain:
    {
        valid = value <= MAX_GAIN_DB;
    }
    break;

    case Setting::Attack:
    {
        valid = value <= MAX_ATTACK_MS;
    }
    break;

    case Setting::Release:
    {
        valid = value <= MAX_RELEASE_MS;
    }
    break;

    case Setting::NoiseGateLevel:
    case Setting::DetectionLevel:
    {
        valid = value <= LEVEL_MAX;
    }
    break;

    case Setting::TransientSensitivity:
    {
        valid = value <= MAX_SENSITIVITY;
    }
    break;

    case Setting::ReportInterval:
    {
        valid = value >= MIN_REPORT_INTERVAL_MS && value <= MAX_REPORT_INTERVAL_MS;
    }
    break;

    default:
        return sys::Config::Status::ErrorWrite;
    }

    if (!valid || !_database.update(util::Conversion::sys_2_db_section(section), index, value))
    {
        return sys::Config::Status::ErrorWrite;
    }

    if (wake_capture)
    {
        k_sem_give(&_capture_wakeup);
    }

    return sys::Config::Status::Ack;
}
