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

// Echo-train picture: bars above the line = left, below = right
class DelayViz : public DragGraph {
public:
    DelayViz(MutadrumsAudioProcessor& p) : DragGraph(p.getAPVTS(), &p.getUndoManager()), proc_(p) {
        names_ = { "Ping-Pong", "Feedback" };
        colour_ = Theme::marblesT(0);
        setTargets(Params::ID::dlyPingPong, Params::ID::dlyFeedback);
        setTooltip("Drag up and down for the repeats, sideways for how far they bounce left and right.\nShift: finely. Double-click: back to the default.");
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        Theme::wellBox(g, r);
        auto a = r.reduced(12.0f, 10.0f);
        auto& s = proc_.getAPVTS();
        const float fb = s.getRawParameterValue(Params::ID::dlyFeedback)->load();
        const float w = s.getRawParameterValue(Params::ID::dlyPingPong)->load();
        const float tone = s.getRawParameterValue(Params::ID::dlyTone)->load();
        const float ms = proc_.delayTimeMs.load();
        const float mid = a.getCentreY();
        const float half = a.getHeight() * 0.5f - 4.0f;

        g.setColour(Theme::outline);
        g.drawHorizontalLine(juce::roundToInt(mid), a.getX(), a.getRight());
        g.setColour(Theme::textFaint);
        g.setFont(Theme::font(9.5f, true));
        g.drawText("L", a.withWidth(12.0f).withHeight(12.0f), juce::Justification::centredLeft);
        g.drawText("R", a.withWidth(12.0f).withHeight(12.0f).withBottomY(a.getBottom()), juce::Justification::centredLeft);

        const int maxEchoes = 14;
        const float spacing = (a.getWidth() - 20.0f) / static_cast<float>(maxEchoes);
        float L = 1.0f, R = 1.0f - w;
        // dry hit
        g.setColour(Theme::text);
        g.fillRoundedRectangle(a.getX() + 14.0f, mid - half, 3.0f, half * 2.0f, 1.5f);
        for (int n = 1; n <= maxEchoes; ++n) {
            const float x = a.getX() + 14.0f + n * spacing;
            const float darken = juce::jlimit(0.0f, 1.0f, (1.0f - tone) * 0.12f * n);
            const auto col = Theme::marblesT(0).interpolatedWith(Theme::textFaint, darken);
            g.setColour(col);
            if (L > 0.01f) g.fillRoundedRectangle(x, mid - half * L, 4.0f, half * L, 2.0f);
            g.setColour(col.withMultipliedAlpha(0.8f));
            if (R > 0.01f) g.fillRoundedRectangle(x, mid, 4.0f, half * R, 2.0f);
            const float nl = fb * ((1.0f - w) * L + w * R);
            const float nr = fb * ((1.0f - w) * R + w * L);
            L = nl; R = nr;
        }
        const float first = fb * juce::jmax(1.0f - w, w); // the handle rides the second echo
        drawHandle(g, { a.getX() + 14.0f + 2.0f * spacing + 2.0f, mid - half * first });
        drawReadout(g, a, juce::Justification::bottomRight);
        g.setColour(Theme::text);
        g.setFont(Theme::font(12.0f, true));
        g.drawText(Params::msText(ms, 0), a.removeFromTop(16.0f), juce::Justification::centredRight);
    }
private:
    MutadrumsAudioProcessor& proc_;
};

// Decay-envelope picture for the reverb
class ReverbViz : public DragGraph {
public:
    ReverbViz(MutadrumsAudioProcessor& p) : DragGraph(p.getAPVTS(), &p.getUndoManager()), proc_(p) {
        names_ = { "Decay", "Brightness" };
        colour_ = Theme::marblesT(1);
        setTargets(Params::ID::revDecay, Params::ID::revBright);
        setTooltip("Drag sideways for the length, up and down for the brightness.\nShift: finely. Double-click: back to the default.");
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        Theme::wellBox(g, r);
        auto a = r.reduced(12.0f, 10.0f);
        auto& s = proc_.getAPVTS();
        const float rt = FxReverb::decayToSeconds(s.getRawParameterValue(Params::ID::revDecay)->load());
        const float bright = s.getRawParameterValue(Params::ID::revBright)->load();
        const float pre = s.getRawParameterValue(Params::ID::revPreDelay)->load() * 0.001f;
        const float width = s.getRawParameterValue(Params::ID::revWidth)->load();
        const float span = 13.0f;
        const auto xAt = [&](float t) { return a.getX() + a.getWidth() * std::pow(juce::jlimit(0.0f, 1.0f, t / span), 0.45f); };

        // second gridlines
        g.setColour(Theme::outline);
        g.setFont(Theme::font(9.5f));
        for (const float t : { 0.1f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f }) {
            g.setColour(Theme::outline);
            g.drawVerticalLine(juce::roundToInt(xAt(t)), a.getY(), a.getBottom());
            g.setColour(Theme::textFaint);
            g.drawText(juce::String(t, t < 1.0f ? 1 : 0) + " s", juce::Rectangle<float>(xAt(t) + 3.0f, a.getBottom() - 11.0f, 30.0f, 10.0f), juce::Justification::left);
        }

        auto envelope = [&](float spread) {
            juce::Path p;
            p.startNewSubPath(a.getX(), a.getBottom());
            const int n = 160;
            for (int i = 0; i <= n; ++i) {
                const float t = span * std::pow(static_cast<float>(i) / n, 1.0f / 0.45f);
                float db = -60.0f;
                if (t >= pre) db = -60.0f * (t - pre) / rt;
                const float h = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f) * (1.0f - spread);
                p.lineTo(xAt(t), a.getBottom() - h * a.getHeight());
            }
            p.lineTo(a.getRight(), a.getBottom());
            p.closeSubPath();
            return p;
        };
        const auto col = Theme::marblesT(1).interpolatedWith(juce::Colour(0xffbfe3ff), bright * 0.6f);
        g.setColour(col.withAlpha(0.12f + 0.15f * width));
        g.fillPath(envelope(0.0f));
        g.setColour(col.withAlpha(0.45f));
        g.fillPath(envelope(0.18f * width));
        g.setColour(Theme::text);
        g.setFont(Theme::font(12.0f, true));
        drawHandle(g, { xAt(pre + rt * 0.7f), a.getBottom() - 0.3f * a.getHeight() });
        if (lit()) drawReadout(g, a);
        else g.drawText("RT60  " + juce::String(rt, 1) + " s", a.removeFromTop(16.0f), juce::Justification::centredRight);
    }
private:
    MutadrumsAudioProcessor& proc_;
};

class FxPage : public juce::Component {
public:
    explicit FxPage(MutadrumsAudioProcessor& p) : proc_(p), delayViz_(p), reverbViz_(p) {
        auto& s = p.getAPVTS();
        auto* um = &p.getUndoManager();
        using namespace Params;

        sync_.attach(s, ID::dlySync, um);
        sync_.setTooltip("Sync the delay time to the tempo");
        div_.attach(s, ID::dlyDiv, um);
        div_.combo.setTooltip("Note value of one echo (D = dotted, T = triplet)");
        auto knob = [&](Knob& k, const juce::String& id, juce::Colour c, const juce::String& tip) {
            k.attach(s, id, um);
            k.setAccent(c);
            k.setTooltipText(tip);
            addAndMakeVisible(k);
        };
        const auto dc = Theme::marblesT(0), rc = Theme::marblesT(1);
        knob(time_, ID::dlyTime, dc, "Delay time in milliseconds (when Sync is off)");
        knob(fb_, ID::dlyFeedback, dc, "How many repeats. High values give long dub trails - it never runs away.");
        knob(tone_, ID::dlyTone, dc, "Brightness of the repeats; each repeat gets darker when this is low.");
        knob(ping_, ID::dlyPingPong, dc, "0% = repeats in the centre, 100% = repeats bounce left / right");
        knob(tape_, ID::dlyTape, dc, "Tape colour: soft saturation and a gentle wobble on the repeats");
        knob(dRet_, ID::dlyReturn, dc, "Delay return level");
        knob(decay_, ID::revDecay, rc, "Reverb time (RT60)");
        knob(bright_, ID::revBright, rc, "Dark (absorbent room) to bright (metal plate)");
        knob(pre_, ID::revPreDelay, rc, "Gap before the reverb starts; keeps drum attacks clear");
        knob(width_, ID::revWidth, rc, "Stereo width of the reverb");
        knob(rRet_, ID::revReturn, rc, "Reverb return level");

        const auto mc = Theme::accent;
        knob(glue_, ID::busGlue, mc, "Glue: gentle compression of the whole kit, with make-up gain");
        knob(drive_, ID::busDrive, mc, "Saturation of the whole kit. Peaks get rounder, quiet parts come forward.");
        knob(duck_, ID::duck, mc, "How far each hit of the Duck By channel pushes the other channels and the effects down");
        knob(duckRel_, ID::duckRelease, mc, "How long the others take to come back");
        duckBy_.attach(s, ID::duckBy, um);
        duckBy_.combo.setTooltip("The channel that pushes the others down, usually the kick. It works even while that channel is muted.");
        knob(morph_, ID::morph, Theme::mod, "Moves every knob's sound from where it is (0%) to the target (100%). Automate it for builds and changes.\n"
                                            "Engines, triggers, notes and switches don't morph.");
        set_.setTooltip("Remember the knobs as they are now as the morph target. Then change the sound and turn Morph.");
        swap_.setTooltip("Exchange the knobs and the target");
        clear_.setTooltip("Forget the target");
        set_.onClick = [this] { proc_.captureMorphTarget(); };
        swap_.onClick = [this] { proc_.swapMorphTarget(); };
        clear_.onClick = [this] { proc_.clearMorphTarget(); };
        for (auto* c : std::initializer_list<juce::Component*>{ &duckBy_, &set_, &swap_, &clear_ }) addAndMakeVisible(c);

        for (auto* c : std::initializer_list<juce::Component*>{ &sync_, &div_, &delayViz_, &reverbViz_ }) addAndMakeVisible(c);

        syncWatch_ = std::make_unique<juce::ParameterAttachment>(*s.getParameter(ID::dlySync), [this](float v) {
            const bool synced = v > 0.5f;
            div_.setVisible(synced);
            time_.setVisible(!synced);
        });
        syncWatch_->sendInitialUpdate();
    }

    void refresh() {
        const bool target = proc_.hasMorphTarget();
        swap_.setEnabled(target);
        clear_.setEnabled(target);
        morph_.setAlpha(target ? 1.0f : 0.45f);
        if (const float gr = proc_.getMasterGR(); std::abs(gr - gr_) > 0.05f) { gr_ = gr; repaint(grArea_); }
        if (++frame_ % 3 == 0) { delayViz_.repaint(); reverbViz_.repaint(); }
    }

    void paint(juce::Graphics& g) override {
        Theme::panelBox(g, dlyArea_.toFloat(), "Delay  -  send A", Theme::marblesT(0));
        Theme::panelBox(g, revArea_.toFloat(), "Reverb  -  send B", Theme::marblesT(1));
        Theme::panelBox(g, busArea_.toFloat(), "Master");
        g.setColour(Theme::textDim);
        g.setFont(Theme::font(10.0f, true));
        g.drawText("GR " + juce::String(gr_ < 0.05f ? 0.0f : -gr_, 1) + " dB", grArea_, juce::Justification::centredRight);
        g.setColour(Theme::outline);
        g.drawHorizontalLine(set_.getY() - 14, static_cast<float>(busArea_.getX() + 12), static_cast<float>(busArea_.getRight() - 12));
        g.setColour(Theme::textFaint);
        g.setFont(Theme::font(11.5f));
        g.drawFittedText("Send voices to the effects with the Delay / Reverb knobs on the Voice or Mixer page.",
                         hintArea_, juce::Justification::centred, 2);
    }

    void resized() override {
        auto r = getLocalBounds();
        hintArea_ = r.removeFromBottom(26);
        r.removeFromBottom(6);
        busArea_ = r.removeFromRight(210);
        r.removeFromRight(10);
        dlyArea_ = r.removeFromLeft((r.getWidth() - 10) / 2);
        r.removeFromLeft(10);
        revArea_ = r;

        {
            auto a = busArea_.reduced(12, 0);
            grArea_ = a.removeFromTop(34).removeFromRight(90);
            const int w = a.getWidth() / 2;
            auto row = a.removeFromTop(98);
            glue_.setBounds(row.removeFromLeft(w));
            drive_.setBounds(row);
            a.removeFromTop(4);
            row = a.removeFromTop(98);
            duck_.setBounds(row.removeFromLeft(w));
            duckRel_.setBounds(row);
            a.removeFromTop(4);
            duckBy_.setBounds(a.removeFromTop(44));
            a.removeFromTop(26);
            row = a.removeFromTop(98);
            auto buttons = row.removeFromRight(w).withSizeKeepingCentre(w, 84);
            for (auto* b : { &set_, &swap_, &clear_ }) b->setBounds(buttons.removeFromTop(28).reduced(0, 2));
            morph_.setBounds(row);
        }

        {
            auto a = dlyArea_.reduced(12, 0);
            auto head = a.removeFromTop(34);
            sync_.setBounds(head.removeFromRight(64).reduced(0, 6));
            delayViz_.setBounds(a.removeFromTop(a.getHeight() - 240));
            a.removeFromTop(14);
            auto row = a.removeFromTop(98);
            const int w = row.getWidth() / 3;
            auto timeCell = row.removeFromLeft(w);
            time_.setBounds(timeCell);
            div_.setBounds(timeCell.withSizeKeepingCentre(timeCell.getWidth() - 20, 46));
            fb_.setBounds(row.removeFromLeft(w));
            tone_.setBounds(row);
            a.removeFromTop(16);
            auto row2 = a.removeFromTop(98);
            ping_.setBounds(row2.removeFromLeft(w));
            tape_.setBounds(row2.removeFromLeft(w));
            dRet_.setBounds(row2);
        }
        {
            auto a = revArea_.reduced(12, 0);
            a.removeFromTop(34);
            reverbViz_.setBounds(a.removeFromTop(a.getHeight() - 240));
            a.removeFromTop(14);
            auto row = a.removeFromTop(98);
            const int w = row.getWidth() / 3;
            decay_.setBounds(row.removeFromLeft(w));
            bright_.setBounds(row.removeFromLeft(w));
            pre_.setBounds(row);
            a.removeFromTop(16);
            auto row2 = a.removeFromTop(98);
            width_.setBounds(row2.removeFromLeft(w).translated(w / 2, 0));
            rRet_.setBounds(row2.removeFromLeft(w).translated(w / 2, 0));
        }
    }

private:
    MutadrumsAudioProcessor& proc_;
    juce::Rectangle<int> dlyArea_, revArea_, busArea_, grArea_, hintArea_;
    Knob glue_{ "Glue" }, drive_{ "Drive" }, duck_{ "Duck" }, duckRel_{ "Release" }, morph_{ "Morph" };
    ChoiceBox duckBy_{ "Duck by" };
    juce::TextButton set_{ "Set target" }, swap_{ "Swap" }, clear_{ "Clear" };
    float gr_{ 0.0f };
    ToggleChip sync_{ "SYNC", Theme::marblesT(0) };
    ChoiceBox div_{ "Division" };
    Knob time_{ "Time" }, fb_{ "Feedback" }, tone_{ "Tone" }, ping_{ "Ping-Pong" }, tape_{ "Tape" }, dRet_{ "Return" };
    Knob decay_{ "Decay" }, bright_{ "Brightness" }, pre_{ "Pre-Delay" }, width_{ "Width" }, rRet_{ "Return" };
    DelayViz delayViz_;
    ReverbViz reverbViz_;
    std::unique_ptr<juce::ParameterAttachment> syncWatch_;
    int frame_{ 0 };
};

} // namespace Mutadrums
