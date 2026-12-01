#pragma once
#include <atomic>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>

struct SynthVoice {
    bool active = false;
    double phase = 0.0;
    double step = 0.0;
    double amp = 0.0;
    double decay = 0.9995;
    int type = 0;
};

class SpaceAudio {
public:
    static constexpr double SAMPLE_RATE = 48000.0;
    std::atomic<bool> enabled{false};
    std::atomic<bool> valueMode{true};
    std::atomic<bool> fftMode{true};
    std::atomic<float> fftGate{0.0f};
    std::array<std::atomic<float>, 64> fftBins{};
    std::vector<SynthVoice> voices;
    std::array<double, 64> fftPhases{};

    pw_thread_loop* loop = nullptr;
    pw_stream* stream = nullptr;
    pw_stream_events streamEvents{};

    SpaceAudio() : voices(32) {
        for (int i = 0; i < 64; ++i) fftBins[i].store(0.0f);
        initPipeWire();
    }

    ~SpaceAudio() {
        if (loop) pw_thread_loop_stop(loop);
        if (stream) pw_stream_destroy(stream);
        if (loop) pw_thread_loop_destroy(loop);
        pw_deinit();
    }

    void trigger(double normY, int type, long long gapVal = 6) {
        if (!enabled.load()) return;
        if (fftMode.load()) {
            fftGate.store(1.0f, std::memory_order_relaxed);
            return;
        }
        double freq = 440.0;
        int synthType = type;
        if (valueMode.load() && gapVal > 0) {
            double semitone = (gapVal <= 1) ? 0.0 : std::min(72.0, std::round((double)gapVal * 0.5));
            double midi = 24.0 + semitone;
            if (type == 1) midi -= 12.0;
            if (type == 2) midi += 7.0;
            freq = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
            if (type == 0) synthType = (gapVal == 2) ? 1 : ((gapVal % 6 == 0) ? 2 : 0);
        } else {
            double clamped = std::max(-1.0, std::min(1.0, normY));
            double midi = 57.0 + (clamped + 1.0) * 18.0;
            if (type == 1) midi -= 12.0;
            if (type == 2) midi += 7.0;
            freq = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
        }
        double amp = (type == 0) ? 0.16 : 0.24;
        double dec = (type == 0) ? 0.9988 : 0.9992;
        triggerRawFreq(freq, amp, dec, synthType);
    }

    void triggerRawFreq(double freq, double amp, double dec, int type) {
        for (auto& v : voices) {
            if (v.active) v.decay = 0.96;
        }
        for (auto& v : voices) {
            if (!v.active || v.amp < 0.002) {
                v.phase = 0.0;
                v.step = 2.0 * 3.14159265358979323846 * freq / SAMPLE_RATE;
                v.amp = amp;
                v.decay = dec;
                v.type = type;
                v.active = true;
                return;
            }
        }
    }

private:
    static void onProcessCb(void* userdata) {
        auto* self = static_cast<SpaceAudio*>(userdata);
        pw_buffer* b = pw_stream_dequeue_buffer(self->stream);
        if (!b) return;

        spa_buffer* buf = b->buffer;
        float* dst = static_cast<float*>(buf->datas[0].data);
        if (!dst) {
            pw_stream_queue_buffer(self->stream, b);
            return;
        }

        uint32_t stride = sizeof(float);
        uint32_t nFrames = buf->datas[0].maxsize / stride;
        if (b->requested > 0 && b->requested < nFrames) nFrames = (uint32_t)b->requested;

        bool on = self->enabled.load(std::memory_order_relaxed);
        bool fftOn = self->fftMode.load(std::memory_order_relaxed);

        for (uint32_t i = 0; i < nFrames; ++i) {
            if (!on) {
                dst[i] = 0.0f;
                continue;
            }
            double mix = 0.0;
            if (fftOn) {
                float gate = self->fftGate.load(std::memory_order_relaxed);
                if (gate > 0.001f) {
                    for (int k = 1; k < 64; ++k) {
                        float mag = self->fftBins[k].load(std::memory_order_relaxed);
                        if (mag > 0.12f) {
                            double f = 65.41 * std::pow(2.0, (double)k / 12.0);
                            self->fftPhases[k] += 2.0 * 3.14159265358979323846 * f / SAMPLE_RATE;
                            if (self->fftPhases[k] > 6.2831853) self->fftPhases[k] -= 6.2831853;
                            mix += std::sin(self->fftPhases[k]) * (double)mag * 0.065 * (double)gate;
                        }
                    }
                    self->fftGate.store(gate * 0.99925f, std::memory_order_relaxed);
                }
            }
            for (auto& v : self->voices) {
                if (!v.active) continue;
                double s = std::sin(v.phase);
                if (v.type == 1) s = 0.7 * s + 0.3 * std::sin(v.phase * 0.5);
                else if (v.type == 2) s = 0.65 * s + 0.35 * std::sin(v.phase * 2.0);
                mix += s * v.amp;
                v.phase += v.step;
                if (v.phase > 6.2831853) v.phase -= 6.2831853;
                v.amp *= v.decay;
                if (v.amp < 0.0008) v.active = false;
            }
            dst[i] = (float)(std::tanh(mix * 1.5) * 0.75);
        }

        buf->datas[0].chunk->offset = 0;
        buf->datas[0].chunk->stride = stride;
        buf->datas[0].chunk->size = nFrames * stride;
        pw_stream_queue_buffer(self->stream, b);
    }

    void initPipeWire() {
        pw_init(nullptr, nullptr);
        loop = pw_thread_loop_new("planetarium-dsp", nullptr);
        if (!loop) return;

        pw_properties* props = pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Playback",
            PW_KEY_MEDIA_ROLE, "Music",
            PW_KEY_APP_NAME, "Planetarium 3D",
            PW_KEY_NODE_NAME, "Planetarium 3D Synth",
            nullptr
        );

        streamEvents.version = PW_VERSION_STREAM_EVENTS;
        streamEvents.process = &SpaceAudio::onProcessCb;

        pw_thread_loop_lock(loop);
        stream = pw_stream_new_simple(
            pw_thread_loop_get_loop(loop),
            "Planetarium 3D Synth",
            props,
            &streamEvents,
            this
        );

        uint8_t podBuf[1024];
        spa_pod_builder b = SPA_POD_BUILDER_INIT(podBuf, sizeof(podBuf));
        spa_audio_info_raw info{};
        info.format = SPA_AUDIO_FORMAT_F32;
        info.channels = 1;
        info.rate = (uint32_t)SAMPLE_RATE;

        const spa_pod* params[1];
        params[0] = spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &info);

        pw_stream_connect(
            stream,
            PW_DIRECTION_OUTPUT,
            PW_ID_ANY,
            (pw_stream_flags)(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS),
            params,
            1
        );
        pw_thread_loop_unlock(loop);
        pw_thread_loop_start(loop);
    }
};
