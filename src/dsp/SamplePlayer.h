// Mutadrums - generative drum machine
// Copyright (C) 2026 mtyas
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace Mutadrums {

// One loaded sample. Never changes once a voice can see it.
struct SampleData {
    std::string name;
    double rate{ 44100.0 };
    std::vector<float> audio; // mono, with 3 silent samples at the end for the interpolator
    std::string packed;       // the same as FLAC in base64, for projects and presets
};

// Hands samples from the message thread to the audio thread without locks. Old samples are deleted on
// the message thread, once the audio thread has let go of them.
class SampleSlot {
public:
    using Ptr = std::shared_ptr<const SampleData>;

    // Message thread
    void set(Ptr s) {
        if (s != nullptr) alive_.push_back(s);
        current_ = s;
        shared_.store(s.get());
        collect();
    }
    const Ptr& get() const { return current_; }
    void collect() {
        const auto* used = inUse_.load();
        alive_.erase(std::remove_if(alive_.begin(), alive_.end(),
                                    [&](const Ptr& p) { return p != current_ && p.get() != used; }), alive_.end());
    }

    // Audio thread, once per block
    const SampleData* acquire() {
        const auto* p = shared_.load();
        for (;;) {
            inUse_.store(p);
            const auto* again = shared_.load();
            if (again == p) return p;
            p = again;
        }
    }

private:
    Ptr current_;
    std::vector<Ptr> alive_;
    std::atomic<const SampleData*> shared_{ nullptr }, inUse_{ nullptr };
};

class SamplePlayer {
public:
    void init(float sampleRate) {
        sampleRate_ = sampleRate;
        tailCoef_ = std::exp(-1.0f / (0.0015f * sampleRate));
        lastTone_ = -1.0f;
        reset();
    }
    void reset() { playing_ = false; tail_ = last_ = ic1_ = ic2_ = 0.0f; }
    void choke() { playing_ = false; last_ = 0.0f; ic1_ = ic2_ = 0.0f; }

    void setSample(const SampleData* s) {
        if (s == sample_) return;
        sample_ = s;
        tail_ += last_;
        last_ = 0.0f;
        playing_ = false;
    }
    bool hasSample() const { return sample_ != nullptr; }

    void trigger(float velocity) {
        tail_ += last_; // the hit that is still ringing fades out quickly under the new one
        last_ = 0.0f;
        velocity_ = velocity;
        env_ = 1.0f;
        fade_ = 0.0f;
        ic1_ = ic2_ = 0.0f;
        starting_ = true;
        playing_ = sample_ != nullptr;
    }

    // ratio: playback speed, decay: 1 = whole sample, tone: 0.5 = unfiltered, start: 0..1
    float process(float ratio, float decay, float tone, float start) {
        float out = 0.0f;
        if (playing_) {
            const int length = static_cast<int>(sample_->audio.size()) - 3;
            if (starting_) {
                starting_ = false;
                pos_ = static_cast<double>(std::clamp(start, 0.0f, 1.0f)) * 0.9 * length;
                fade_ = pos_ < 1.0 ? 1.0f : 0.0f; // starting inside the sample: half a millisecond of fade-in
                updateDecay(decay);
            }
            if (decay != lastDecay_) updateDecay(decay);
            const double inc = static_cast<double>(ratio) * sample_->rate / sampleRate_;
            const double left = length - pos_;
            if (left <= 0.0 || env_ < 1.0e-4f) {
                choke();
            } else {
                out = read(pos_) * velocity_ * env_ * fade_;
                const double endFade = 0.002 * sample_->rate;
                if (left < endFade) out *= static_cast<float>(left / endFade);
                out = filter(out, tone);
                pos_ += inc;
                env_ *= envCoef_;
                fade_ = std::min(1.0f, fade_ + 2000.0f / sampleRate_);
                last_ = out;
            }
        }
        if (std::abs(tail_) > 1.0e-6f) {
            out += tail_;
            tail_ *= tailCoef_;
        } else tail_ = 0.0f;
        return out;
    }

private:
    void updateDecay(float decay) {
        lastDecay_ = decay;
        // -60 dB after 30 ms to 10 s; at the top the sample plays untouched
        envCoef_ = decay >= 0.995f ? 1.0f
                 : std::exp(-6.9078f / (0.03f * std::pow(333.0f, decay) * sampleRate_));
    }
    float read(double pos) const {
        const auto& a = sample_->audio;
        const int i = static_cast<int>(pos);
        const float f = static_cast<float>(pos - i);
        const float y0 = i > 0 ? a[static_cast<size_t>(i - 1)] : 0.0f;
        const float y1 = a[static_cast<size_t>(i)], y2 = a[static_cast<size_t>(i + 1)], y3 = a[static_cast<size_t>(i + 2)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    float filter(float x, float tone) {
        if (tone != lastTone_) {
            lastTone_ = tone;
            mode_ = tone < 0.49f ? -1 : (tone > 0.51f ? 1 : 0);
            const float hz = mode_ < 0 ? 120.0f * std::pow(150.0f, tone / 0.49f) : 20.0f * std::pow(300.0f, (tone - 0.51f) / 0.49f);
            g_ = std::tan(3.14159265f * std::min(hz, 0.45f * sampleRate_) / sampleRate_);
            a1_ = 1.0f / (1.0f + g_ * (g_ + kDamp));
        }
        if (mode_ == 0) return x;
        const float v3 = x - ic2_;
        const float v1 = a1_ * (ic1_ + g_ * v3);
        const float v2 = ic2_ + g_ * v1;
        ic1_ = 2.0f * v1 - ic1_;
        ic2_ = 2.0f * v2 - ic2_;
        return mode_ < 0 ? v2 : x - kDamp * v1 - v2;
    }

    static constexpr float kDamp = 1.41421356f;
    const SampleData* sample_{ nullptr };
    float sampleRate_{ 44100.0f };
    double pos_{ 0.0 };
    float velocity_{ 1.0f }, env_{ 0.0f }, envCoef_{ 1.0f }, fade_{ 1.0f }, lastDecay_{ -1.0f };
    float last_{ 0.0f }, tail_{ 0.0f }, tailCoef_{ 0.98f };
    float lastTone_{ -1.0f }, g_{ 0.0f }, a1_{ 0.0f }, ic1_{ 0.0f }, ic2_{ 0.0f };
    int mode_{ 0 };
    bool playing_{ false }, starting_{ false };
};

} // namespace Mutadrums
