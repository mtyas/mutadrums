// Mutadrums - generative drum machine
// Copyright (C) 2026 mtyas
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#pragma once
#include "Widgets.h"
#include "../PluginProcessor.h"

namespace Mutadrums {

// The locked patterns: capture what the generators just played, then edit it step by step
class StepPage : public juce::Component {
public:
    explicit StepPage(MutadrumsAudioProcessor& p) : proc_(p), grid_(*this) {
        slots_.attach(p.getAPVTS(), Params::ID::patSlot, nullptr);
        addAndMakeVisible(slots_);
        for (const int bars : { 1, 2, 4 }) {
            auto* b = capture_.add(new juce::TextButton(juce::String(bars) + (bars == 1 ? " bar" : " bars")));
            b->setTooltip("Keep the last " + b->getButtonText() + " you heard in this pattern, and lock it");
            b->onClick = [this, bars] {
                message_ = proc_.captureToPattern(bars) ? juce::String() : juce::String("Nothing has played yet");
                bar_ = 0;
                repaint();
            };
            addAndMakeVisible(b);
        }
        for (int i = 0; i < 4; ++i) {
            auto* b = bars_.add(new juce::TextButton(juce::String(i + 1)));
            b->setTooltip("Show bar " + juce::String(i + 1));
            b->onClick = [this, i] { bar_ = i; follow_.setToggleState(false, juce::dontSendNotification); };
            addAndMakeVisible(b);
        }
        follow_.setClickingTogglesState(true);
        follow_.setToggleState(true, juce::dontSendNotification);
        follow_.setTooltip("Show the bar that is playing");
        copy_.onClick = [this] { clipboard_ = proc_.getPatterns().toText(slot()); };
        paste_.onClick = [this] { if (clipboard_.isNotEmpty()) edit([this] { proc_.getPatterns().fromText(slot(), clipboard_); }); };
        clear_.onClick = [this] { edit([this] { proc_.getPatterns().clear(slot()); }); };
        copy_.setTooltip("Copy this pattern");
        paste_.setTooltip("Replace this pattern with the copied one");
        clear_.setTooltip("Remove every hit from this pattern");
        for (auto* c : std::initializer_list<juce::Component*>{ &follow_, &copy_, &paste_, &clear_, &grid_ }) addAndMakeVisible(c);

        for (int v = 0; v < Params::kNumVoices; ++v) {
            auto* s = lengths_.add(new juce::Slider(juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft));
            s->setRange(1, StepPatterns::kSteps, 1);
            s->setTextBoxStyle(juce::Slider::TextBoxLeft, false, 30, 24);
            s->setIncDecButtonsMode(juce::Slider::incDecButtonsDraggable_Vertical);
            s->setTooltip("Steps in this lane. Lanes of different lengths drift against each other.");
            s->onValueChange = [this, v, s] { edit([&] { proc_.getPatterns().setLength(slot(), v, juce::roundToInt(s->getValue())); }); };
            addAndMakeVisible(s);
        }
    }

    void refresh() {
        const int playing = proc_.lockedStep.load();
        if (follow_.getToggleState() && proc_.clockRunning.load()) {
            int longest = 1;
            for (int v = 0; v < Params::kNumVoices; ++v) longest = juce::jmax(longest, proc_.getPatterns().getLength(slot(), v));
            bar_ = (playing % longest) / 16;
        }
        for (int i = 0; i < 4; ++i) bars_[i]->setToggleState(i == bar_, juce::dontSendNotification);
        for (int v = 0; v < lengths_.size(); ++v) lengths_[v]->setValue(proc_.getPatterns().getLength(slot(), v), juce::dontSendNotification);
        paste_.setEnabled(clipboard_.isNotEmpty());
        grid_.repaint();
    }

    void paint(juce::Graphics& g) override {
        Theme::panelBox(g, getLocalBounds().toFloat());
        g.setFont(Theme::label());
        g.setColour(Theme::textDim);
        g.drawText("PATTERN", 14, 12, 60, 26, juce::Justification::centredLeft);
        g.drawText("CAPTURE LAST", 262, 12, 90, 26, juce::Justification::centredLeft);
        g.drawText("BAR", 14, getHeight() - 40, 40, 26, juce::Justification::centredLeft);
        g.drawText("STEPS", getWidth() - 88, 44, 70, 14, juce::Justification::centred);
        g.setColour(Theme::textFaint);
        g.setFont(Theme::font(11.0f));
        const juce::String help = message_.isNotEmpty() ? message_
            : proc_.isLocked() ? "Click for a hit, drag up or down for its level, right-click for ratchets, chance and delay"
                               : "Press LOCK to play these steps in place of Topo and Chance";
        g.drawText(help, 330, getHeight() - 40, getWidth() - 344, 26, juce::Justification::centredRight);
        for (int v = 0; v < Params::kNumVoices; ++v) {
            auto r = laneBounds(v).removeFromLeft(kNames);
            g.setColour(Theme::voice(v));
            g.setFont(Theme::font(11.0f, true));
            g.drawFittedText(juce::String(v + 1) + "  " + proc_.getAPVTS().getParameter(Params::vid(v, Params::V::engine))->getCurrentValueAsText(),
                             r.withTrimmedRight(6), juce::Justification::centredLeft, 1, 0.75f);
        }
    }

    void resized() override {
        slots_.setBounds(76, 12, 168, 26);
        int x = 354;
        for (auto* b : capture_) { b->setBounds(x, 12, 58, 26); x += 62; }
        int right = getWidth() - 14;
        for (auto* b : { &clear_, &paste_, &copy_ }) { right -= 58; b->setBounds(right, 12, 54, 26); }
        for (int i = 0; i < 4; ++i) bars_[i]->setBounds(48 + i * 36, getHeight() - 40, 32, 26);
        follow_.setBounds(200, getHeight() - 40, 70, 26);
        grid_.setBounds(laneBounds(0).getUnion(laneBounds(7)).withTrimmedLeft(kNames).withTrimmedRight(kLengths));
        for (int v = 0; v < lengths_.size(); ++v)
            lengths_[v]->setBounds(laneBounds(v).removeFromRight(kLengths).withTrimmedLeft(8).withSizeKeepingCentre(kLengths - 8, 26));
    }

private:
    static constexpr int kNames = 96, kLengths = 88;

    struct Grid : public juce::Component {
        explicit Grid(StepPage& o) : owner(o) {}

        void paint(juce::Graphics& g) override {
            auto& patterns = owner.proc_.getPatterns();
            const int slot = owner.slot();
            const int playing = owner.proc_.lockedStep.load();
            const bool running = owner.proc_.clockRunning.load() && owner.proc_.isLocked();
            for (int lane = 0; lane < Params::kNumVoices; ++lane) {
                const int length = patterns.getLength(slot, lane);
                for (int i = 0; i < 16; ++i) {
                    const int step = owner.bar_ * 16 + i;
                    auto r = cellBounds(lane, i);
                    const bool inside = step < length;
                    g.setColour(!inside ? Theme::panel : i % 8 < 4 ? Theme::well : Theme::well.brighter(0.12f));
                    g.fillRoundedRectangle(r, 4.0f);
                    g.setColour(running && inside && playing % length == step ? Theme::text : Theme::outline.withAlpha(inside ? 1.0f : 0.4f));
                    g.drawRoundedRectangle(r, 4.0f, 1.0f);
                    const auto c = patterns.get(slot, lane, step);
                    if (c.velocity == 0) continue;
                    auto body = r.reduced(3.0f);
                    body.removeFromLeft(body.getWidth() * static_cast<float>(c.delay) / 128.0f * 0.7f);
                    body.removeFromTop(body.getHeight() * (1.0f - static_cast<float>(c.velocity) / 127.0f) * 0.85f);
                    g.setColour(Theme::voice(lane).withAlpha((inside ? 1.0f : 0.25f) * (0.35f + 0.0065f * static_cast<float>(c.chance))));
                    const float w = body.getWidth() / static_cast<float>(c.ratchet);
                    for (int k = 0; k < c.ratchet; ++k)
                        g.fillRoundedRectangle(body.getX() + w * static_cast<float>(k), body.getY(), w - (c.ratchet > 1 ? 1.5f : 0.0f), body.getHeight(), 2.0f);
                    if (c.chance < 100) {
                        g.setColour(Theme::text);
                        g.setFont(Theme::font(9.0f, true));
                        g.drawText(juce::String(c.chance) + "%", r.reduced(2.0f), juce::Justification::centredTop);
                    }
                }
            }
        }

        void mouseDown(const juce::MouseEvent& e) override {
            if (!find(e.position, lane, column)) return;
            auto& patterns = owner.proc_.getPatterns();
            const int step = owner.bar_ * 16 + column;
            if (e.mods.isPopupMenu()) { showMenu(lane, step); lane = -1; return; }
            before = patterns.toText(owner.slot());
            start = patterns.get(owner.slot(), lane, step);
            adding = start.velocity == 0;
            level = adding ? 100 : start.velocity;
            moved = false;
            if (adding) put(step);
        }

        void mouseDrag(const juce::MouseEvent& e) override {
            if (lane < 0 || e.mods.isPopupMenu()) return;
            if (e.getDistanceFromDragStart() > 4) moved = true;
            if (!moved) return;
            int l = 0, c = 0;
            const bool sameCell = !find(e.position.withY(cellBounds(lane, 0).getCentreY()), l, c) || c == column;
            if (sameCell) level = juce::jlimit(1, 127, (adding ? 100 : start.velocity) - e.getDistanceFromDragStartY());
            else column = c; // sideways: paint the same level
            put(owner.bar_ * 16 + column);
        }

        void mouseUp(const juce::MouseEvent& e) override {
            if (lane < 0 || e.mods.isPopupMenu()) return;
            auto& patterns = owner.proc_.getPatterns();
            const int slot = owner.slot();
            if (!adding && !moved) {
                auto c = start;
                c.velocity = 0;
                patterns.set(slot, lane, owner.bar_ * 16 + column, c);
            }
            lane = -1;
            owner.proc_.patternEdited(slot, before);
            repaint();
        }

        void put(int step) {
            auto& patterns = owner.proc_.getPatterns();
            auto c = patterns.get(owner.slot(), lane, step);
            if (c.velocity == 0) c = {};
            c.velocity = level;
            patterns.set(owner.slot(), lane, step, c);
            repaint();
        }

        void showMenu(int l, int step) {
            const auto current = owner.proc_.getPatterns().get(owner.slot(), l, step);
            if (current.velocity == 0) return;
            const auto change = [safe = SafePointer<Grid>(this), l, step](std::function<void(StepCell&)> f) {
                return [safe, l, step, f] {
                    if (safe == nullptr) return;
                    auto& o = safe->owner;
                    o.edit([&] { auto c = o.proc_.getPatterns().get(o.slot(), l, step); f(c); o.proc_.getPatterns().set(o.slot(), l, step, c); });
                };
            };
            juce::PopupMenu m;
            m.addSectionHeader("Hits in this step");
            for (int n = 1; n <= 4; ++n) m.addItem(n == 1 ? "Single" : "Ratchet x" + juce::String(n), true, current.ratchet == n, change([n](StepCell& c) { c.ratchet = n; }));
            m.addSectionHeader("Chance");
            for (const int n : { 100, 75, 50, 25 }) m.addItem(juce::String(n) + "%", true, current.chance == n, change([n](StepCell& c) { c.chance = n; }));
            m.addSectionHeader("Delay");
            for (const int n : { 0, 16, 32, 64 }) m.addItem(n == 0 ? "On the grid" : juce::String(n * 100 / 128) + "% late", true, current.delay == n, change([n](StepCell& c) { c.delay = n; }));
            m.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
        }

        juce::Rectangle<float> cellBounds(int l, int i) const {
            const float w = static_cast<float>(getWidth()) / 16.0f, h = static_cast<float>(getHeight()) / 8.0f;
            return juce::Rectangle<float>(w * static_cast<float>(i), h * static_cast<float>(l), w, h).reduced(1.5f, 4.0f);
        }
        bool find(juce::Point<float> p, int& l, int& c) const {
            if (!getLocalBounds().toFloat().contains(p)) return false;
            l = juce::jlimit(0, 7, static_cast<int>(p.y * 8.0f / static_cast<float>(getHeight())));
            c = juce::jlimit(0, 15, static_cast<int>(p.x * 16.0f / static_cast<float>(getWidth())));
            return true;
        }

        StepPage& owner;
        int lane{ -1 }, column{ 0 }, level{ 100 };
        bool adding{ false }, moved{ false };
        StepCell start;
        juce::String before;
    };

    int slot() const { return proc_.getPatternSlot(); }

    template <typename Change> void edit(Change&& change) {
        const auto before = proc_.getPatterns().toText(slot());
        change();
        proc_.patternEdited(slot(), before);
        grid_.repaint();
    }

    juce::Rectangle<int> laneBounds(int v) const {
        const int top = 60, height = (getHeight() - top - 50) / 8;
        return { 14, top + v * height, getWidth() - 28, height };
    }

    MutadrumsAudioProcessor& proc_;
    Segmented slots_;
    juce::OwnedArray<juce::TextButton> capture_, bars_;
    juce::TextButton follow_{ "FOLLOW" }, copy_{ "COPY" }, paste_{ "PASTE" }, clear_{ "CLEAR" };
    juce::OwnedArray<juce::Slider> lengths_;
    Grid grid_;
    int bar_{ 0 };
    juce::String clipboard_, message_;
};

} // namespace Mutadrums
