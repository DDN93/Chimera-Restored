// SPDX-License-Identifier: GPL-3.0-only
#include "focus_audio.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <windows.h>
#include <mmsystem.h>

namespace Chimera::SettingsPanels::FocusAudio {
    namespace {
        constexpr unsigned sample_rate = 22050;
        constexpr unsigned enter_ms = 720;
        constexpr unsigned sustain_ms = 800;
        constexpr unsigned exit_ms = 440;
        constexpr unsigned sustain_loops = 15; // Covers a full 10 s charge without an unbounded loop.
        constexpr ULONGLONG cleanup_interval_ms = 50;
        constexpr double tau = 6.283185307179586;
        using Sample = std::int16_t;

        constexpr WAVEFORMATEX format{
            WAVE_FORMAT_PCM, 1, sample_rate, sample_rate * sizeof(Sample),
            sizeof(Sample), 16, 0
        };

        double smooth(double value) noexcept {
            value = std::clamp(value, 0.0, 1.0);
            return value * value * (3.0 - 2.0 * value);
        }

        double envelope(double time, double length, double attack, double release) noexcept {
            return smooth(time / attack) * smooth((length - time) / release);
        }

        double sweep(double time, double from, double to, double length) noexcept {
            return tau * time * (from + (to - from) * time / (2.0 * length));
        }

        Sample pcm(double signal) noexcept {
            return static_cast<Sample>(std::lround(32767.0 * std::clamp(signal, -1.0, 1.0)));
        }

        Sample sustain_sample(std::size_t sample, std::size_t count) noexcept {
            const double phase = tau * static_cast<double>(sample) / count;
            const double pulse = 0.84 + 0.16 * std::cos(2.0 * phase);
            return pcm(pulse * (0.044 * std::sin(44.0 * phase) +
                                0.016 * std::sin(65.0 * phase) +
                                0.006 * std::sin(110.0 * phase)));
        }

        // Original tones synthesized once. The periodic hum has an integer
        // number of cycles in its buffer, so it can loop without an audible seam.
        struct Clips {
            std::array<Sample, sample_rate * enter_ms / 1000> enter;
            std::array<Sample, sample_rate * sustain_ms / 1000> sustain;
            std::array<Sample, sample_rate * exit_ms / 1000> exit;

            Clips() noexcept {
                constexpr double activation = enter_ms / 1000.0;
                constexpr double pulse_spacing = 0.076;
                constexpr double short_pulse = 0.057;
                constexpr unsigned last_pulse = 4;
                // Four separate impacts lead into a longer, falling fifth hit.
                for(std::size_t sample = 0; sample < enter.size(); sample++) {
                    const double time = static_cast<double>(sample) / sample_rate;
                    const auto pulse = std::min(static_cast<unsigned>(time / pulse_spacing), last_pulse);
                    const bool sustained = pulse == last_pulse;
                    const double age = time - pulse * pulse_spacing;
                    const double length = sustained ? activation - last_pulse * pulse_spacing : short_pulse;
                    if(age >= length) {
                        enter[sample] = 0;
                        continue;
                    }
                    const double body = std::sin(sweep(age, 184.0 - 9.0 * pulse, sustained ? 53.0 : 91.0, length));
                    const double phase = sweep(age, 558.0 - 29.0 * pulse, sustained ? 108.0 : 268.0, length);
                    const double rasp = std::sin(phase + 1.65 * std::sin(1.47 * phase)) * std::exp(-4.2 * age);
                    const double snap = std::sin(sweep(age, 1800.0, 730.0, length)) * std::exp(-85.0 * age);
                    const double impact = 0.45 * body + 0.27 * rasp + 0.17 * snap;
                    enter[sample] = pcm(0.79 * std::tanh(1.35 * impact) *
                                        envelope(age, length, 0.003, sustained ? 0.125 : 0.017));
                }

                for(std::size_t sample = 0; sample < sustain.size(); sample++) {
                    sustain[sample] = sustain_sample(sample, sustain.size());
                }

                constexpr double release = exit_ms / 1000.0;
                for(std::size_t sample = 0; sample < exit.size(); sample++) {
                    const double time = static_cast<double>(sample) / sample_rate;
                    const double phase = sweep(time, 140.0, 622.0, release);
                    const double drive = std::sin(phase + 1.1 * std::exp(-4.0 * time) * std::sin(2.07 * phase));
                    const double ring = std::sin(sweep(time, 368.0, 914.0, release));
                    exit[sample] = pcm(envelope(time, release, 0.018, 0.15) *
                                       (0.22 * drive * std::exp(-2.2 * time) + 0.085 * ring));
                }
            }
        };

        struct PcmBuffer {
            LPSTR data = nullptr;
            DWORD bytes = 0;
        };

        template<std::size_t N>
        PcmBuffer pcm_buffer(std::array<Sample, N> &samples) noexcept {
            return {reinterpret_cast<LPSTR>(samples.data()), static_cast<DWORD>(sizeof(Sample) * N)};
        }

        struct PlaybackClips {
            const WAVEFORMATEX &format;
            PcmBuffer enter, sustain, exit;
        };

#ifdef CHIMERA_FOCUS_AUDIO_RESOURCES
        constexpr unsigned stereo_rate = 48000;
        constexpr unsigned stereo_channels = 2;
        constexpr unsigned stereo_frame_bytes = stereo_channels * sizeof(Sample);
        constexpr WAVEFORMATEX stereo_format{
            WAVE_FORMAT_PCM, stereo_channels, stereo_rate, stereo_rate * stereo_frame_bytes,
            stereo_frame_bytes, 16, 0
        };

        struct StereoSustain {
            static constexpr std::size_t frames = stereo_rate * sustain_ms / 1000;
            std::array<Sample, frames * stereo_channels> samples;

            StereoSustain() noexcept {
                for(std::size_t frame = 0; frame < frames; frame++) {
                    const Sample sample = sustain_sample(frame, frames);
                    samples[frame * stereo_channels] = sample;
                    samples[frame * stereo_channels + 1] = sample;
                }
            }
        };

        PcmBuffer load_pcm_resource(HMODULE module, LPCWSTR name) noexcept {
            // Resource type 10 is RT_RCDATA. The locked data belongs to this DLL.
            const auto resource = FindResourceW(module, name, MAKEINTRESOURCEW(10));
            if(!resource) return {};
            const DWORD bytes = SizeofResource(module, resource);
            if(!bytes || bytes % stereo_frame_bytes) return {};
            const auto handle = LoadResource(module, resource);
            if(!handle) return {};
            const auto data = static_cast<LPSTR>(LockResource(handle));
            return data ? PcmBuffer{data, bytes} : PcmBuffer{};
        }

        const char resource_module_anchor = 0;
#endif

        const PlaybackClips &active_clips() noexcept {
            static const auto selected = []() noexcept -> PlaybackClips {
#ifdef CHIMERA_FOCUS_AUDIO_RESOURCES
                HMODULE module = nullptr;
                constexpr DWORD lookup = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
                if(GetModuleHandleExW(lookup, reinterpret_cast<LPCWSTR>(&resource_module_anchor), &module)) {
                    const auto entry = load_pcm_resource(module, L"CHIMERA_FOCUS_ENTER");
                    const auto release = load_pcm_resource(module, L"CHIMERA_FOCUS_EXIT");
                    if(entry.data && release.data) {
                        static StereoSustain hum;
                        return {stereo_format, entry, pcm_buffer(hum.samples), release};
                    }
                }
#endif
                static Clips fallback;
                return {format, pcm_buffer(fallback.enter), pcm_buffer(fallback.sustain), pcm_buffer(fallback.exit)};
            }();
            return selected;
        }

        enum class Playback { Idle, Active, Ending, Closing };
        struct Buffer {
            WAVEHDR header{};
            bool prepared = false;
        };

        HWAVEOUT device = nullptr;
        Playback playback = Playback::Idle;
        ULONGLONG cleanup_at = 0;
        Buffer enter, sustain, exit;
        constexpr std::array buffers{&enter, &sustain, &exit};

        void forget_device() noexcept {
            device = nullptr;
            playback = Playback::Idle;
            cleanup_at = 0;
            for(auto *buffer : buffers) {
                *buffer = {};
            }
        }

        bool clear_queue(bool interrupt) noexcept {
            if(interrupt) {
                const auto result = waveOutReset(device);
                if(result == MMSYSERR_INVALHANDLE) {
                    forget_device();
                    return true;
                }
                if(result != MMSYSERR_NOERROR) return false;
            }

            for(auto *buffer : buffers) {
                if(!buffer->prepared) continue;
                const auto result = waveOutUnprepareHeader(device, &buffer->header, sizeof(WAVEHDR));
                if(result == MMSYSERR_INVALHANDLE) {
                    forget_device();
                    return true;
                }
                if(result != MMSYSERR_NOERROR) return false;
                *buffer = {};
            }
            return true;
        }

        bool close_stream(bool interrupt) noexcept {
            if(device && !clear_queue(interrupt)) return false;
            if(device) {
                const auto result = waveOutClose(device);
                if(result != MMSYSERR_NOERROR && result != MMSYSERR_INVALHANDLE) return false;
            }
            forget_device();
            return true;
        }

        void discard_stream() noexcept {
            if(!close_stream(true)) {
                playback = Playback::Closing;
                cleanup_at = GetTickCount64() + cleanup_interval_ms;
            }
        }

        bool prepare(Buffer &buffer, PcmBuffer samples) noexcept {
            buffer.header.lpData = samples.data;
            buffer.header.dwBufferLength = samples.bytes;
            buffer.prepared = waveOutPrepareHeader(device, &buffer.header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR;
            return buffer.prepared;
        }

        bool queue(Buffer &buffer) noexcept {
            return waveOutWrite(device, &buffer.header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR;
        }
    }

    void start() noexcept {
        if(playback == Playback::Active) return;
        if(device && !clear_queue(true)) {
            discard_stream();
            return;
        }
        const auto &samples = active_clips();
        if(!device) {
            HWAVEOUT opened = nullptr;
            if(waveOutOpen(&opened, WAVE_MAPPER, &samples.format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return;
            device = opened;
        }

        if(!prepare(enter, samples.enter) || !prepare(sustain, samples.sustain)) {
            discard_stream();
            return;
        }
        sustain.header.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP;
        sustain.header.dwLoops = sustain_loops;
        if(!queue(enter) || !queue(sustain)) {
            discard_stream();
            return;
        }
        playback = Playback::Active;
    }

    void stop(bool cue) noexcept {
        if(!device || playback == Playback::Closing) return;
        if(cue && playback == Playback::Ending) return;

        const auto &samples = active_clips();
        if(cue && playback == Playback::Active && clear_queue(true) && device &&
           prepare(exit, samples.exit) && queue(exit)) {
            playback = Playback::Ending;
            const auto bytes_per_second = samples.format.nAvgBytesPerSec;
            const auto duration_ms = (ULONGLONG(samples.exit.bytes) * 1000 + bytes_per_second - 1) / bytes_per_second;
            cleanup_at = GetTickCount64() + duration_ms + cleanup_interval_ms;
        }
        else discard_stream();
    }

    void service() noexcept {
        if((playback != Playback::Ending && playback != Playback::Closing) ||
           GetTickCount64() < cleanup_at) {
            return;
        }
        if(!close_stream(playback == Playback::Closing)) {
            cleanup_at = GetTickCount64() + cleanup_interval_ms;
        }
    }
}
