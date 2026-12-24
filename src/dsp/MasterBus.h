// Mutadrums - generative drum machine
// Copyright (C) 2026 mtyas
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#pragma once
#include <algorithm>
#include <cmath>

namespace Mutadrums {

// Glue compressor and saturation for the whole kit. Both at zero: the signal passes untouched.
class MasterBus {
public:
    void init(float sampleRate) {
        attack_ = 1.0f - std::exp(-1.0f / (0.010f * sampleRate));
        release_ = 1.0f - std::exp(-1.0f / (0.150f * sampleRate));
        smooth_ = 1.0f - std::exp(-1.0f / (0.020f * sampleRate));
        reset();
    }
    void reset() { grDb_ = 0.0f; glue_ = glueTarget_; drive_ = driveTarget_; left_ = right_ = {}; }

    void setParameters(float glue, float drive) { glueTarget_ = glue; driveTarget_ = drive; }
    float getGainReductionDb() const { return grDb_; }

    void process(float& l, float& r) {
        glue_ += (glueTarget_ - glue_) * smooth_;
        drive_ += (driveTarget_ - drive_) * smooth_;
        if (glueTarget_ > 0.0f || glue_ > 1.0e-4f) {
            const float peak = std::max(std::abs(l), std::abs(r));
            const float over = 20.0f * std::log10(std::max(peak, 1.0e-6f)) + 8.0f + 16.0f * glue_; // dB above the threshold
            const float slope = 1.0f - 1.0f / (2.0f + 2.0f * glue_);
            const float want = over <= -kKnee ? 0.0f
                             : slope * (over >= kKnee ? over : (over + kKnee) * (over + kKnee) / (4.0f * kKnee));
            grDb_ += (want - grDb_) * (want > grDb_ ? attack_ : release_);
            const float gain = std::pow(10.0f, (std::min(1.0f, glue_ * 20.0f) * (4.0f * glue_ - grDb_)) / 20.0f);
            l *= gain;
            r *= gain;
        } else grDb_ = 0.0f;

        if (driveTarget_ > 0.0f || drive_ > 1.0e-4f) {
            const double g = 1.0 + 7.0 * drive_;
            const double norm = 0.5 / std::tanh(0.5 * g); // a peak at -6 dB keeps its level
            const float wet = std::min(1.0f, drive_ * 10.0f);
            l += wet * (static_cast<float>(left_.process(l * g) * norm) - l);
            r += wet * (static_cast<float>(right_.process(r * g) * norm) - r);
        } else { left_ = {}; right_ = {}; }
    }

private:
    static constexpr float kKnee = 3.0f;

    // tanh with first-order antiderivative antialiasing
    struct Shaper {
        double x1{ 0.0 };
        static double integral(double x) { const double a = std::abs(x); return a + std::log1p(std::exp(-2.0 * a)); }
        double process(double x) {
            const double d = x - x1;
            const double y = std::abs(d) > 1.0e-4 ? (integral(x) - integral(x1)) / d : std::tanh(0.5 * (x + x1));
            x1 = x;
            return y;
        }
    };

    float attack_{ 0.0f }, release_{ 0.0f }, smooth_{ 1.0f };
    float glue_{ 0.0f }, glueTarget_{ 0.0f }, drive_{ 0.0f }, driveTarget_{ 0.0f }, grDb_{ 0.0f };
    Shaper left_, right_;
};

} // namespace Mutadrums
