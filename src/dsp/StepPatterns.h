// Mutadrums - generative drum machine
// Copyright (C) 2026 mtyas
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>

namespace Mutadrums {

struct StepCell {
    int velocity{ 0 };  // 0 = no hit, up to 127
    int ratchet{ 1 };   // 1 to 4 hits within the step
    int delay{ 0 };     // 0 to 127, in 128ths of a step
    int chance{ 100 };  // percent

    bool operator==(const StepCell& o) const { return velocity == o.velocity && ratchet == o.ratchet && delay == o.delay && chance == o.chance; }
};

// Four patterns of eight lanes with up to 64 steps. The GUI writes and the audio thread reads, both without locks.
class StepPatterns {
public:
    static constexpr int kPatterns = 4, kLanes = 8, kSteps = 64;

    StepPatterns() { for (int p = 0; p < kPatterns; ++p) clear(p); }

    StepCell get(int pattern, int lane, int step) const {
        const uint32_t bits = cell(pattern, lane, step).load(std::memory_order_relaxed);
        return { static_cast<int>(bits & 127u), static_cast<int>((bits >> 7) & 3u) + 1, static_cast<int>((bits >> 9) & 127u), static_cast<int>((bits >> 16) & 127u) };
    }

    void set(int pattern, int lane, int step, const StepCell& c) {
        const auto bits = static_cast<uint32_t>(juce::jlimit(0, 127, c.velocity))
                        | static_cast<uint32_t>(juce::jlimit(1, 4, c.ratchet) - 1) << 7
                        | static_cast<uint32_t>(juce::jlimit(0, 127, c.delay)) << 9
                        | static_cast<uint32_t>(juce::jlimit(0, 100, c.chance)) << 16;
        cell(pattern, lane, step).store(bits, std::memory_order_relaxed);
    }

    int getLength(int pattern, int lane) const { return lengths_[index(pattern, kPatterns)][index(lane, kLanes)].load(std::memory_order_relaxed); }
    void setLength(int pattern, int lane, int steps) { lengths_[index(pattern, kPatterns)][index(lane, kLanes)].store(juce::jlimit(1, kSteps, steps)); }

    void clear(int pattern) {
        for (int lane = 0; lane < kLanes; ++lane) {
            setLength(pattern, lane, 16);
            for (int s = 0; s < kSteps; ++s) set(pattern, lane, s, {});
        }
    }

    bool isEmpty(int pattern) const {
        for (int lane = 0; lane < kLanes; ++lane)
            for (int s = 0; s < getLength(pattern, lane); ++s)
                if (get(pattern, lane, s).velocity > 0) return false;
        return true;
    }

    // One pattern as text: "lane:length:step,velocity,ratchet,delay,chance;..." with one lane per '|'
    juce::String toText(int pattern) const {
        juce::StringArray lanes;
        for (int lane = 0; lane < kLanes; ++lane) {
            juce::String t(getLength(pattern, lane));
            for (int s = 0; s < kSteps; ++s)
                if (const auto c = get(pattern, lane, s); c.velocity > 0)
                    t << ";" << s << "," << c.velocity << "," << c.ratchet << "," << c.delay << "," << c.chance;
            lanes.add(t);
        }
        return lanes.joinIntoString("|");
    }

    void fromText(int pattern, const juce::String& text) {
        clear(pattern);
        const auto lanes = juce::StringArray::fromTokens(text, "|", {});
        for (int lane = 0; lane < juce::jmin<int>(kLanes, lanes.size()); ++lane) {
            const auto parts = juce::StringArray::fromTokens(lanes[lane], ";", {});
            if (parts[0].getIntValue() > 0) setLength(pattern, lane, parts[0].getIntValue());
            for (int i = 1; i < parts.size(); ++i) {
                const auto v = juce::StringArray::fromTokens(parts[i], ",", {});
                if (v.size() == 5 && juce::isPositiveAndBelow(v[0].getIntValue(), kSteps))
                    set(pattern, lane, v[0].getIntValue(), { v[1].getIntValue(), v[2].getIntValue(), v[3].getIntValue(), v[4].getIntValue() });
            }
        }
    }

private:
    static size_t index(int i, int size) { return static_cast<size_t>(juce::jlimit(0, size - 1, i)); }
    std::atomic<uint32_t>& cell(int p, int l, int s) { return cells_[index(p, kPatterns)][index(l, kLanes)][index(s, kSteps)]; }
    const std::atomic<uint32_t>& cell(int p, int l, int s) const { return cells_[index(p, kPatterns)][index(l, kLanes)][index(s, kSteps)]; }

    std::array<std::array<std::array<std::atomic<uint32_t>, kSteps>, kLanes>, kPatterns> cells_;
    std::array<std::array<std::atomic<int>, kLanes>, kPatterns> lengths_;
};

} // namespace Mutadrums
