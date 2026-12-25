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

// =====================================================================================
//  EQ response curve for the selected channel, with a draggable point per band.
//  Drag: frequency (x) and gain (y). Mouse wheel on the Mid point: Q. Double-click: gain to 0 dB.
//  Each parameter has its own attachment, so the curve redraws the moment a value changes.
// =====================================================================================
class EqCurve : public juce::Component, public juce::SettableTooltipClient {
public:
    EqCurve(APVTS& s, juce::UndoManager* um) : state_(s), um_(um) {
        setTooltip("Drag a point to set its frequency and gain.\n"
                   "Mouse wheel over the Mid point (M) changes its Q.\n"
                   "Double-click a point to reset its gain to 0 dB.");
    }

    void setVoice(int v) {
        using namespace Params;
        const char* ids[kNumValues] = { V::eqLoF, V::eqLoG, V::eqMidF, V::eqMidQ, V::eqMidG, V::eqHiF, V::eqHiG, V::eqOn };
        dragging_ = -1;
        for (int k = 0; k < kNumValues; ++k) {
            const auto i = static_cast<size_t>(k);
            params_[i] = dynamic_cast<juce::RangedAudioParameter*>(state_.getParameter(vid(v, ids[k])));
            atts_[i] = std::make_unique<juce::ParameterAttachment>(*params_[i],
                [this, i](float x) { values_[i] = x; repaint(); }, um_);
            atts_[i]->sendInitialUpdate();
        }
    }
    void setColour(juce::Colour c) { colour_ = c; repaint(); }

    void paint(juce::Graphics& g) override {
        Theme::wellBox(g, getLocalBounds().toFloat(), 5.0f);
        const auto a = plotArea();
        const bool on = values_[kOn] > 0.5f;
        const float sr = 48000.0f;
        Biquad lo, mid, hi;
        lo.setLowShelf(values_[kLoF], values_[kLoG], sr);
        mid.setPeaking(values_[kMidF], values_[kMidQ], values_[kMidG], sr);
        hi.setHighShelf(values_[kHiF], values_[kHiG], sr);

        // grid: 100 Hz, 1 kHz, 10 kHz and -12 / 0 / +12 dB
        g.setColour(Theme::outline.withAlpha(0.8f));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
            g.drawVerticalLine(juce::roundToInt(xForFreq(f)), a.getY(), a.getBottom());
        g.drawHorizontalLine(juce::roundToInt(a.getCentreY()), a.getX(), a.getRight());
        g.setColour(Theme::outline.withAlpha(0.35f));
        for (float db : { -12.0f, 12.0f }) g.drawHorizontalLine(juce::roundToInt(yForDb(db)), a.getX(), a.getRight());
        g.setColour(Theme::textFaint);
        g.setFont(Theme::font(9.0f));
        const std::pair<float, const char*> labels[] = { { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } };
        for (const auto& [f, t] : labels)
            g.drawText(t, juce::Rectangle<float>(xForFreq(f) + 2.0f, a.getBottom() - 11.0f, 30.0f, 10.0f), juce::Justification::left);

        juce::Path path;
        const int n = juce::jmax(2, static_cast<int>(a.getWidth() / 1.5f));
        for (int i = 0; i < n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n - 1);
            const float f = kMinF * std::pow(kMaxF / kMinF, t);
            float db = 0.0f;
            if (on) db = juce::Decibels::gainToDecibels(lo.magnitudeAt(f, sr) * mid.magnitudeAt(f, sr) * hi.magnitudeAt(f, sr));
            const float x = a.getX() + t * a.getWidth();
            if (i == 0) path.startNewSubPath(x, yForDb(db)); else path.lineTo(x, yForDb(db));
        }
        juce::Path fill(path);
        fill.lineTo(a.getRight(), a.getCentreY());
        fill.lineTo(a.getX(), a.getCentreY());
        fill.closeSubPath();
        const auto col = on ? colour_ : Theme::textFaint;
        g.setColour(col.withAlpha(0.15f));
        g.fillPath(fill);
        g.setColour(col);
        g.strokePath(path, juce::PathStrokeType(1.6f));

        // Band points
        static const char* names[3] = { "L", "M", "H" };
        for (int b = 0; b < 3; ++b) {
            const auto c = nodePos(b);
            const bool hot = b == dragging_ || b == hover_;
            const float rad = hot ? 7.5f : 6.0f;
            const juce::Rectangle<float> dot(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
            g.setColour(Theme::well);
            g.fillEllipse(dot);
            g.setColour(hot ? col.brighter(0.4f) : col);
            g.drawEllipse(dot, hot ? 2.0f : 1.5f);
            g.setFont(Theme::font(9.0f, true));
            g.drawText(names[b], dot, juce::Justification::centred);
        }

        // Read-out of the band being dragged or hovered
        const int shown = dragging_ >= 0 ? dragging_ : hover_;
        if (shown >= 0) {
            juce::String txt = bandName(shown) + "  " + text(fIdx(shown)) + "  " + text(gIdx(shown));
            if (shown == 1) txt << "  Q " << text(kMidQ);
            g.setFont(Theme::font(10.5f, true));
            g.setColour(Theme::text);
            g.drawText(txt, a.reduced(4.0f, 1.0f).removeFromTop(13.0f), juce::Justification::centredRight);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { setHover(hitNode(e.position)); }
    void mouseExit(const juce::MouseEvent&) override { setHover(-1); }

    void mouseDown(const juce::MouseEvent& e) override {
        dragging_ = hitNode(e.position);
        if (dragging_ < 0) return;
        att(fIdx(dragging_)).beginGesture();
        att(gIdx(dragging_)).beginGesture();
        grabOffset_ = nodePos(dragging_) - e.position;
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragging_ < 0) return;
        const auto pos = e.position + grabOffset_;
        setPlain(fIdx(dragging_), freqForX(pos.x), true);
        setPlain(gIdx(dragging_), dbForY(pos.y), true);
    }

    void mouseUp(const juce::MouseEvent&) override {
        if (dragging_ < 0) return;
        att(fIdx(dragging_)).endGesture();
        att(gIdx(dragging_)).endGesture();
        dragging_ = -1;
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        const int b = hitNode(e.position);
        if (b >= 0) setPlain(gIdx(b), 0.0f, false);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        if (hitNode(e.position) != 1 || std::abs(w.deltaY) < 1.0e-4f) return;
        const float dir = w.isReversed ? -w.deltaY : w.deltaY;
        setPlain(kMidQ, values_[kMidQ] * std::pow(1.25f, dir * 4.0f), false);
    }

private:
    enum { kLoF, kLoG, kMidF, kMidQ, kMidG, kHiF, kHiG, kOn, kNumValues };
    static constexpr float kMinF = 20.0f, kMaxF = 20000.0f, kRangeDb = 20.0f;

    static int fIdx(int band) { return band == 0 ? kLoF : (band == 1 ? kMidF : kHiF); }
    static int gIdx(int band) { return band == 0 ? kLoG : (band == 1 ? kMidG : kHiG); }
    static juce::String bandName(int band) { return band == 0 ? "LOW" : (band == 1 ? "MID" : "HIGH"); }
    juce::ParameterAttachment& att(int k) { return *atts_[static_cast<size_t>(k)]; }

    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced(4.0f, 4.0f); }
    float halfSpan() const { return plotArea().getHeight() * 0.5f - 7.0f; }
    float xForFreq(float f) const {
        const auto a = plotArea();
        return a.getX() + a.getWidth() * std::log(f / kMinF) / std::log(kMaxF / kMinF);
    }
    float freqForX(float x) const {
        const auto a = plotArea();
        return kMinF * std::pow(kMaxF / kMinF, juce::jlimit(0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
    }
    float yForDb(float db) const { return plotArea().getCentreY() - juce::jlimit(-kRangeDb, kRangeDb, db) / kRangeDb * halfSpan(); }
    float dbForY(float y) const { return (plotArea().getCentreY() - y) / halfSpan() * kRangeDb; }
    juce::Point<float> nodePos(int band) const {
        return { xForFreq(values_[static_cast<size_t>(fIdx(band))]), yForDb(values_[static_cast<size_t>(gIdx(band))]) };
    }
    int hitNode(juce::Point<float> p) const {
        int best = -1;
        float bestD = 14.0f;
        for (int b = 0; b < 3; ++b) {
            const float d = nodePos(b).getDistanceFrom(p);
            if (d < bestD) { bestD = d; best = b; }
        }
        return best;
    }
    void setHover(int b) {
        if (b == hover_) return;
        hover_ = b;
        setMouseCursor(b >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    void setPlain(int k, float v, bool inGesture) {
        auto* p = params_[static_cast<size_t>(k)];
        if (p == nullptr) return;
        const auto& range = p->getNormalisableRange();
        v = range.snapToLegalValue(juce::jlimit(range.start, range.end, v));
        if (inGesture) att(k).setValueAsPartOfGesture(v);
        else att(k).setValueAsCompleteGesture(v);
    }
    juce::String text(int k) const {
        auto* p = params_[static_cast<size_t>(k)];
        return p != nullptr ? p->getCurrentValueAsText() : juce::String();
    }

    APVTS& state_;
    juce::UndoManager* um_;
    int dragging_{ -1 }, hover_{ -1 };
    juce::Point<float> grabOffset_;
    juce::Colour colour_{ Theme::accent };
    std::array<float, kNumValues> values_{ 100.0f, 0.0f, 1200.0f, 1.0f, 0.0f, 8000.0f, 0.0f, 1.0f };
    std::array<juce::RangedAudioParameter*, kNumValues> params_{};
    std::array<std::unique_ptr<juce::ParameterAttachment>, kNumValues> atts_;
};

// =====================================================================================
//  HitView — one hit of the selected voice, played by a copy of its own engine.
//  Sideways: Decay. Up and down: Tune.
// =====================================================================================
class HitView : public DragGraph {
public:
    explicit HitView(MutadrumsAudioProcessor& p) : DragGraph(p.getAPVTS(), &p.getUndoManager()), proc_(p) {
        names_ = { "Decay", "Tune" };
        setTooltip("One hit of this voice, as its settings make it.\nDrag sideways for Decay, up and down for Tune. Shift: finely. Double-click: back to the defaults.");
        engine_.init(kRate);
    }
    void setVoice(int v) {
        voice_ = v;
        seen_.clear();
        setTargets(Params::vid(v, Params::V::decay), Params::vid(v, Params::V::tune));
        setColour(Theme::voice(v));
    }
    /** Called at frame rate: redraws the hit when something it depends on has moved */
    void refresh() {
        using namespace Params;
        const auto sample = proc_.isPlayingSample(voice_) ? proc_.getSample(voice_) : nullptr;
        std::vector<float> now;
        for (const auto* id : { V::engine, V::tune, V::decay, V::tone, V::chr }) now.push_back(value(vid(voice_, id)));
        if (now == seen_ && sample == sample_) return;
        seen_ = std::move(now);
        engine_.setSample(sample.get(), sample != nullptr);
        sample_ = sample;
        engine_.setEngineType(juce::roundToInt(seen_[0]));
        engine_.setTune(seen_[1]);
        engine_.setDecay(seen_[2]);
        engine_.setTone(seen_[3]);
        engine_.setCharacter(seen_[4]);
        engine_.reset();
        engine_.trigger(1.0f, {});
        size_t done = 0;
        float loudest = 0.01f;
        for (size_t c = 0; c < peaks_.size(); ++c) {
            const auto end = static_cast<size_t>(kRate * timeAt(static_cast<float>(c + 1) / static_cast<float>(peaks_.size())));
            float lo = 0.0f, hi = 0.0f;
            for (; done < end; ++done) {
                const float s = engine_.process();
                lo = juce::jmin(lo, s);
                hi = juce::jmax(hi, s);
            }
            peaks_[c] = { lo, hi };
            loudest = juce::jmax(loudest, hi, -lo);
        }
        tail_ = 0;
        for (size_t c = 0; c < peaks_.size(); ++c) {
            peaks_[c].first /= loudest;
            peaks_[c].second /= loudest;
            if (juce::jmax(peaks_[c].second, -peaks_[c].first) > 0.08f) tail_ = c;
        }
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat();
        Theme::wellBox(g, r, 5.0f);
        const auto a = r.reduced(6.0f, 4.0f);
        g.setFont(Theme::font(9.0f));
        for (const float t : { 0.05f, 0.2f, 0.5f, 1.0f }) {
            const float x = a.getX() + a.getWidth() * std::pow(t / kSeconds, 1.0f / kBend);
            g.setColour(Theme::outline);
            g.drawVerticalLine(juce::roundToInt(x), a.getY(), a.getBottom());
            g.setColour(Theme::textFaint);
            g.drawText(t < 1.0f ? juce::String(juce::roundToInt(t * 1000.0f)) + " ms" : juce::String("1 s"),
                       juce::Rectangle<float>(x + 3.0f, a.getBottom() - 10.0f, 40.0f, 10.0f), juce::Justification::left);
        }
        juce::Path wave;
        const float step = a.getWidth() / static_cast<float>(peaks_.size() - 1);
        for (size_t i = 0; i < peaks_.size(); ++i) {
            const juce::Point<float> p(a.getX() + step * static_cast<float>(i), a.getCentreY() - peaks_[i].second * a.getHeight() * 0.48f);
            if (i == 0) wave.startNewSubPath(p); else wave.lineTo(p);
        }
        for (size_t i = peaks_.size(); i-- > 0;)
            wave.lineTo(a.getX() + step * static_cast<float>(i), a.getCentreY() - peaks_[i].first * a.getHeight() * 0.48f);
        wave.closeSubPath();
        g.setColour(colour_.withAlpha(0.55f));
        g.fillPath(wave);
        g.setColour(colour_);
        g.strokePath(wave, juce::PathStrokeType(1.0f));
        drawHandle(g, { a.getX() + step * static_cast<float>(tail_), a.getCentreY() });
        drawReadout(g, a);
    }

private:
    static constexpr float kRate = 44100.0f, kSeconds = 2.5f, kBend = 2.2f;
    static float timeAt(float x) { return kSeconds * std::pow(x, kBend); }
    MutadrumsAudioProcessor& proc_;
    VoiceEngine engine_;
    SampleSlot::Ptr sample_;
    int voice_{ 0 };
    size_t tail_{ 0 };
    std::vector<float> seen_;
    std::array<std::pair<float, float>, 240> peaks_{};
};

// =====================================================================================
//  DriveView — a plain wave before (grey) and after the drive. Sideways: Tone. Up: Drive.
// =====================================================================================
class DriveView : public DragGraph {
public:
    explicit DriveView(MutadrumsAudioProcessor& p) : DragGraph(p.getAPVTS(), &p.getUndoManager()) {
        names_ = { "Tone", "Drive" };
        setTooltip("What Drive does to a plain wave.\nDrag up for more Drive, sideways for its Tone. Shift: finely. Double-click: back to the defaults.");
        strip_.init(48000.0f);
        strip_.setEQEnabled(false);
        strip_.setCompressor(false, 0.0f, 1.0f, 5.0f, 50.0f, 0.0f);
        strip_.setMix(0.0f, -1.0f, -60.0f, -60.0f, true);
        strip_.reset();
    }
    void setVoice(int v) {
        voice_ = v;
        seen_.clear();
        setTargets(Params::vid(v, Params::V::drvTone), Params::vid(v, Params::V::drive));
        setColour(Theme::voice(v));
    }
    void refresh() {
        using namespace Params;
        std::vector<float> now;
        for (const auto* id : { V::drvOn, V::drive, V::drvTone, V::drvTrim, V::drvMode }) now.push_back(value(vid(voice_, id)));
        if (now == seen_) return;
        seen_ = std::move(now);
        strip_.setDrive(seen_[0] > 0.5f, seen_[1], seen_[2], seen_[3], juce::roundToInt(seen_[4]));
        const int n = static_cast<int>(out_.size());
        for (int i = -4 * n; i < n; ++i) {
            const float in = 0.45f * std::sin(juce::MathConstants<float>::twoPi * 2.0f * static_cast<float>(i) / static_cast<float>(n));
            float l, r, s1, s2;
            strip_.process(in, l, r, s1, s2);
            if (i >= 0) out_[static_cast<size_t>(i)] = l;
        }
        repaint();
    }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat();
        Theme::wellBox(g, r, 5.0f);
        const auto a = r.reduced(5.0f, 5.0f);
        const auto path = [&](const std::function<float(size_t)>& f) {
            juce::Path p;
            for (size_t i = 0; i < out_.size(); ++i) {
                const juce::Point<float> q(a.getX() + a.getWidth() * static_cast<float>(i) / static_cast<float>(out_.size() - 1),
                                           a.getCentreY() - a.getHeight() * 0.5f * std::tanh(f(i)) / 0.85f);
                if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
            }
            return p;
        };
        g.setColour(Theme::textFaint);
        g.strokePath(path([this](size_t i) { return 0.45f * std::sin(juce::MathConstants<float>::twoPi * 2.0f * static_cast<float>(i) / static_cast<float>(out_.size())); }), juce::PathStrokeType(1.0f));
        g.setColour(!seen_.empty() && seen_[0] > 0.5f ? colour_ : Theme::textFaint);
        g.strokePath(path([this](size_t i) { return out_[i]; }), juce::PathStrokeType(1.6f));
        const auto top = static_cast<size_t>(std::max_element(out_.begin() + 192, out_.end()) - out_.begin());
        drawHandle(g, { a.getX() + a.getWidth() * static_cast<float>(top) / static_cast<float>(out_.size() - 1), a.getCentreY() - a.getHeight() * 0.5f * std::tanh(out_[top]) / 0.85f });
        drawReadout(g, a, juce::Justification::centredBottom);
    }

private:
    ChannelStrip strip_;
    int voice_{ 0 };
    std::vector<float> seen_;
    std::array<float, 384> out_{};
};

// =====================================================================================
//  CompView — level in (across) against level out (up). The bright dot is the drum playing now.
//  Drag the corner: sideways for the threshold, up and down for the ratio.
// =====================================================================================
class CompView : public DragGraph {
public:
    explicit CompView(MutadrumsAudioProcessor& p) : DragGraph(p.getAPVTS(), &p.getUndoManager()) {
        names_ = { "Thresh", "Ratio" };
        setTooltip("Level in against level out. The bright dot is the drum that plays now.\nDrag sideways for the threshold, down for a higher ratio. Shift: finely. Double-click: back to the defaults.");
    }
    void setVoice(int v) {
        voice_ = v;
        setTargets(Params::vid(v, Params::V::cmpThr), Params::vid(v, Params::V::cmpRat));
        setColour(Theme::voice(v));
    }
    void setReduction(float db) { if (std::abs(db - gr_) > 0.05f) { gr_ = db; repaint(); } }

    void paint(juce::Graphics& g) override {
        using namespace Params;
        const auto r = getLocalBounds().toFloat();
        Theme::wellBox(g, r, 5.0f);
        const auto a = r.reduced(6.0f);
        const bool on = value(vid(voice_, V::cmpOn)) > 0.5f;
        const float thr = value(vid(voice_, V::cmpThr)), ratio = value(vid(voice_, V::cmpRat)), makeup = value(vid(voice_, V::cmpMak));
        const auto x = [&](float db) { return a.getX() + a.getWidth() * (db + kRange) / kRange; };
        const auto y = [&](float db) { return a.getBottom() - a.getHeight() * juce::jlimit(0.0f, 1.0f, (db + kRange) / (kRange + 6.0f)); };
        const auto out = [&](float db) { return (db > thr ? thr + (db - thr) / ratio : db) + makeup; };
        g.setColour(Theme::outline);
        g.drawLine(x(-kRange), y(-kRange), x(0.0f), y(0.0f), 1.0f);
        g.drawVerticalLine(juce::roundToInt(x(thr)), a.getY(), a.getBottom());
        juce::Path p;
        p.startNewSubPath(x(-kRange), y(out(-kRange)));
        p.lineTo(x(thr), y(out(thr)));
        p.lineTo(x(0.0f), y(out(0.0f)));
        g.setColour(on ? colour_ : Theme::textFaint);
        g.strokePath(p, juce::PathStrokeType(1.8f));
        drawHandle(g, { x(thr), y(out(thr)) });
        if (on && gr_ > 0.1f && ratio > 1.01f) {
            const float in = juce::jmin(0.0f, thr + gr_ / (1.0f - 1.0f / ratio));
            g.setColour(juce::Colours::white);
            g.fillEllipse(x(in) - 3.0f, y(out(in)) - 3.0f, 6.0f, 6.0f);
        }
        if (lit()) {
            g.setFont(Theme::font(9.5f, true));
            g.setColour(Theme::text);
            g.drawText(juce::String(thr, 1) + " dB", a, juce::Justification::topLeft);
            g.drawText(juce::String(ratio, 1) + ":1", a, juce::Justification::bottomRight);
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override { DragGraph::mouseDrag(e); }

protected:
    juce::Point<float> travel() const override { return { static_cast<float>(getWidth()), -1.4f * static_cast<float>(getHeight()) }; } // down is more

private:
    static constexpr float kRange = 40.0f;
    int voice_{ 0 };
    float gr_{ 0.0f };
};

// =====================================================================================
//  One modulation slot: [source] -> [destination]  [amount]
// =====================================================================================
class ModSlotRow : public juce::Component {
public:
    explicit ModSlotRow(int slot) : slot_(slot) {
        addAndMakeVisible(src_);
        addAndMakeVisible(dst_);
        addAndMakeVisible(amt_);
        amt_.setSliderStyle(juce::Slider::LinearHorizontal);
        amt_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        amt_.getProperties().set("bipolar", true);
        amt_.getProperties().set("accent", static_cast<juce::int64>(Theme::mod.getARGB()));
        amt_.onValueChange = [this] { repaint(); };
        src_.combo.setTooltip("Modulation source. Sampled once on every hit:\n"
                              "Chance X1-X3 - stepped random voltages\nVelocity - softer hits move the destination\n"
                              "Random - new value per hit\nLFO - global tempo-synced LFO\nBar Ramp - rises across the bar");
        dst_.combo.setTooltip("What this slot modulates");
        amt_.setTooltip("Depth and direction. Double-click to reset.");
    }

    void attach(APVTS& s, int voice, juce::UndoManager* um) {
        src_.attach(s, Params::modSrcId(voice, slot_), um);
        dst_.attach(s, Params::modDstId(voice, slot_), um);
        att_.reset();
        att_ = std::make_unique<juce::SliderParameterAttachment>(*s.getParameter(Params::modAmtId(voice, slot_)), amt_, um);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        g.setColour(Theme::textFaint);
        g.setFont(Theme::font(11.0f, true));
        g.drawText(juce::String(slot_ + 1), numArea_, juce::Justification::centredLeft);
        g.drawText(juce::CharPointer_UTF8("\xe2\x86\x92"), arrowArea_, juce::Justification::centred);
        const bool active = src_.combo.getSelectedId() > 1 && std::abs(amt_.getValue()) > 0.001;
        g.setColour(active ? Theme::mod : Theme::textDim);
        g.setFont(Theme::font(11.5f, true));
        g.drawText(amt_.getTextFromValue(amt_.getValue()), valueArea_, juce::Justification::centredRight);
    }

    void resized() override {
        auto r = getLocalBounds();
        numArea_ = r.removeFromLeft(14);
        src_.setBounds(r.removeFromLeft(118).reduced(0, 2));
        arrowArea_ = r.removeFromLeft(20);
        dst_.setBounds(r.removeFromLeft(100).reduced(0, 2));
        r.removeFromLeft(10);
        valueArea_ = r.removeFromRight(44);
        amt_.setBounds(r.reduced(0, 3));
    }

private:
    int slot_;
    ChoiceBox src_, dst_;
    juce::Slider amt_;
    std::unique_ptr<juce::SliderParameterAttachment> att_;
    juce::Rectangle<int> numArea_, arrowArea_, valueArea_;
};

// =====================================================================================
//  VoicePage — everything about the selected voice
// =====================================================================================
class VoicePage : public juce::Component, public juce::FileDragAndDropTarget {
public:
    explicit VoicePage(MutadrumsAudioProcessor& p) : proc_(p), state_(p.getAPVTS()), eq_(state_, &p.getUndoManager()),
                                                    hit_(p), driveView_(p), compView_(p) {
        for (auto* c : std::initializer_list<juce::Component*>{ &engine_, &trig_, &choke_, &note_,
                                                                &tune_, &decay_, &tone_, &char_, &level_, &pan_,
                                                                &send1_, &send2_, &out_, &lfoRate_, &lfoShape_,
                                                                &eqOn_, &eq_, &eqLoF_, &eqLoG_, &eqMidF_, &eqMidQ_, &eqMidG_, &eqHiF_, &eqHiG_,
                                                                &drvOn_, &drvMode_, &drive_, &drvTone_, &drvTrim_,
                                                                &cmpOn_, &cmpThr_, &cmpRat_, &cmpAtk_, &cmpRel_, &cmpMak_,
                                                                &flam_, &sampleOn_, &load_, &hit_, &driveView_, &compView_ })
            addAndMakeVisible(c);
        for (int i = 0; i < kNumModSlots; ++i) addAndMakeVisible(slots_.add(new ModSlotRow(i)));

        engine_.combo.setTooltip("Sound engine for this voice");
        trig_.combo.setTooltip("What plays this voice: a Topo lane, a Chance gate, or only MIDI / the pad.\n"
                               "MIDI notes always play it as well.");
        choke_.combo.setTooltip("Voices in the same group cut each other off (e.g. closed hat chokes open hat).");
        note_.combo.setTooltip("MIDI note that plays this voice");

        flam_.setTooltipText("Flam: a soft stroke first, then the main hit this much later. 0 = off.");
        sampleOn_.setTooltip("Play the loaded sample in place of the engine");
        load_.setTooltip("Load a WAV, AIFF, FLAC, OGG or MP3 file (up to 20 seconds).\nYou can also drop a file here or on a pad. The sample is saved with your project and presets.");
        load_.onClick = [this] { chooseSample(); };

        tune_.setTooltipText("Pitch in semitones. Double-click to reset.");
        decay_.setTooltipText("Length of the sound");
        level_.setTooltipText("Channel fader");
        pan_.setTooltipText("Stereo position");
        send1_.setTooltipText("How much of this voice goes to the Delay");
        send2_.setTooltipText("How much of this voice goes to the Reverb");
        out_.combo.setTooltip("Which plugin output this voice plays through. Enable Out 2-8 in your DAW "
                              "to give voices their own mixer channels; a disabled output falls back to Main.\n"
                              "Delay and reverb returns always play on Main.");
        pan_.setBipolar(true);
        tune_.setBipolar(true);
        eqLoG_.setBipolar(true); eqMidG_.setBipolar(true); eqHiG_.setBipolar(true); drvTrim_.setBipolar(true);
        lfoRate_.combo.setTooltip("Global LFO speed (tempo-synced). Shared by all voices.");
        lfoShape_.combo.setTooltip("Global LFO shape");

        auto* um = &p.getUndoManager();
        lfoRate_.attach(state_, Params::ID::lfoRate, um);
        lfoShape_.attach(state_, Params::ID::lfoShape, um);

        setVoice(p.selectedVoice.load());
    }

    void setVoice(int v) {
        voice_ = juce::jlimit(0, Params::kNumVoices - 1, v);
        auto* um = &proc_.getUndoManager();
        using namespace Params;
        engine_.attach(state_, vid(voice_, V::engine), um);
        trig_.attach(state_, vid(voice_, V::trig), um);
        choke_.attach(state_, vid(voice_, V::choke), um);
        note_.attach(state_, vid(voice_, V::note), um);
        tune_.attach(state_, vid(voice_, V::tune), um);
        decay_.attach(state_, vid(voice_, V::decay), um);
        tone_.attach(state_, vid(voice_, V::tone), um);
        char_.attach(state_, vid(voice_, V::chr), um);
        level_.attach(state_, vid(voice_, V::level), um);
        pan_.attach(state_, vid(voice_, V::pan), um);
        send1_.attach(state_, vid(voice_, V::send1), um);
        send2_.attach(state_, vid(voice_, V::send2), um);
        out_.attach(state_, vid(voice_, V::out), um);
        eqOn_.attach(state_, vid(voice_, V::eqOn), um);
        eqLoF_.attach(state_, vid(voice_, V::eqLoF), um);
        eqLoG_.attach(state_, vid(voice_, V::eqLoG), um);
        eqMidF_.attach(state_, vid(voice_, V::eqMidF), um);
        eqMidQ_.attach(state_, vid(voice_, V::eqMidQ), um);
        eqMidG_.attach(state_, vid(voice_, V::eqMidG), um);
        eqHiF_.attach(state_, vid(voice_, V::eqHiF), um);
        eqHiG_.attach(state_, vid(voice_, V::eqHiG), um);
        drvOn_.attach(state_, vid(voice_, V::drvOn), um);
        drvMode_.attach(state_, vid(voice_, V::drvMode), um);
        drive_.attach(state_, vid(voice_, V::drive), um);
        drvTone_.attach(state_, vid(voice_, V::drvTone), um);
        drvTrim_.attach(state_, vid(voice_, V::drvTrim), um);
        cmpOn_.attach(state_, vid(voice_, V::cmpOn), um);
        cmpThr_.attach(state_, vid(voice_, V::cmpThr), um);
        cmpRat_.attach(state_, vid(voice_, V::cmpRat), um);
        cmpAtk_.attach(state_, vid(voice_, V::cmpAtk), um);
        cmpRel_.attach(state_, vid(voice_, V::cmpRel), um);
        cmpMak_.attach(state_, vid(voice_, V::cmpMak), um);
        for (auto* s : slots_) s->attach(state_, voice_, um);
        flam_.attach(state_, vid(voice_, V::flam), um);
        sampleOn_.attach(state_, vid(voice_, V::sample), um);
        sampleOn_.setOnColour(Theme::voice(voice_));

        engineWatch_ = std::make_unique<juce::ParameterAttachment>(*state_.getParameter(vid(voice_, V::engine)),
                                                                   [this](float e) { setEngine(juce::roundToInt(e)); });
        engineWatch_->sendInitialUpdate();

        const auto col = Theme::voice(voice_);
        for (auto* k : { &tune_, &decay_, &tone_, &char_, &flam_ }) k->setAccent(col);
        eq_.setVoice(voice_);
        hit_.setVoice(voice_);
        driveView_.setVoice(voice_);
        compView_.setVoice(voice_);
        eq_.setColour(col);
        eqOn_.setOnColour(col);
        drvOn_.setOnColour(col);
        cmpOn_.setOnColour(col);
        drvMode_.setOnColour(col);
        repaint();
    }

    void refresh() {
        const auto name = proc_.isPlayingSample(voice_) ? proc_.getSampleName(voice_) : juce::String();
        if (name != sampleName_) { sampleName_ = name; setEngine(engineIdx_); }
        sampleOn_.setEnabled(proc_.getSampleName(voice_).isNotEmpty());

        hit_.refresh();
        driveView_.refresh();

        // Live per-hit modulation rings
        auto mod = [this](int d) { return proc_.voiceMod[static_cast<size_t>(voice_)][static_cast<size_t>(d)].load(); };
        tune_.setModOffset(mod(MOD_DEST_PITCH) * 24.0f / 72.0f);
        decay_.setModOffset(mod(MOD_DEST_DECAY) * 0.5f);
        tone_.setModOffset(mod(MOD_DEST_TONE) * 0.5f);
        char_.setModOffset(mod(MOD_DEST_CHARACTER) * 0.5f);
        level_.setModOffset(mod(MOD_DEST_LEVEL) * 24.0f / 66.0f);
        pan_.setModOffset(mod(MOD_DEST_PAN) * 0.5f);

        const float gr = proc_.getChannelGR(voice_);
        compView_.setReduction(gr);
        if (std::abs(gr - gr_) > 0.05f) { gr_ = gr; repaint(grLabel_); }
    }

    void paint(juce::Graphics& g) override {
        const auto col = Theme::voice(voice_);
        Theme::panelBox(g, soundArea_.toFloat());
        // Title
        auto head = soundArea_.reduced(12, 0).removeFromTop(30);
        g.setColour(col);
        g.fillRoundedRectangle(head.removeFromLeft(4).withSizeKeepingCentre(4, 14).toFloat(), 2.0f);
        head.removeFromLeft(8);
        g.setColour(Theme::text);
        g.setFont(Theme::font(14.0f, true));
        g.drawText("VOICE " + juce::String(voice_ + 1), head.removeFromLeft(80), juce::Justification::centredLeft);
        g.setColour(Theme::textDim);
        g.setFont(Theme::font(13.0f));
        g.drawText(sampleName_.isNotEmpty() ? sampleName_ : juce::String(getEngineInfo(engineIdx_).name), head.withTrimmedRight(150), juce::Justification::centredLeft);

        g.setColour(Theme::textDim);
        g.setFont(Theme::font(11.5f));
        g.drawFittedText(sampleName_.isNotEmpty() ? "Your sample. Decay at 100% plays it to the end; Start skips into it."
                                                  : getEngineInfo(engineIdx_).blurb, blurbArea_, juce::Justification::topLeft, 2, 0.9f);

        Theme::panelBox(g, modArea_.toFloat(), "Modulation  (per hit)", Theme::mod);
        Theme::panelBox(g, sendArea_.toFloat(), "Output");
        Theme::panelBox(g, eqArea_.toFloat(), "EQ");
        Theme::panelBox(g, drvArea_.toFloat(), "Drive");
        Theme::panelBox(g, cmpArea_.toFloat(), "Compressor");

        g.setColour(Theme::textFaint);
        g.setFont(Theme::font(9.5f, true));
        g.drawText("GLOBAL LFO", lfoLabel_, juce::Justification::centredLeft);

        g.setColour(Theme::textDim);
        g.setFont(Theme::font(10.0f, true));
        g.drawText("GR " + juce::String(gr_ < 0.05f ? 0.0f : -gr_, 1) + " dB", grLabel_, juce::Justification::centredRight);
    }

    void resized() override {
        auto r = getLocalBounds();

        // ---- Row A: sound
        soundArea_ = r.removeFromTop(180);
        {
            auto a = soundArea_.reduced(12, 0);
            auto head = a.removeFromTop(32);
            load_.setBounds(head.removeFromRight(76).reduced(0, 5));
            head.removeFromRight(6);
            sampleOn_.setBounds(head.removeFromRight(68).reduced(0, 5));
            a.removeFromBottom(10);
            auto left = a.removeFromLeft(300);
            engine_.setBounds(left.removeFromTop(46));
            left.removeFromTop(4);
            blurbArea_ = left.removeFromTop(32);
            left.removeFromTop(6);
            auto row = left.removeFromTop(46);
            const int w3 = (row.getWidth() - 12) / 3;
            trig_.setBounds(row.removeFromLeft(w3 + 10));
            row.removeFromLeft(6);
            choke_.setBounds(row.removeFromLeft(w3 - 10));
            row.removeFromLeft(6);
            note_.setBounds(row);

            a.removeFromLeft(14);
            const int kw = a.getWidth() / 5;
            hit_.setBounds(a.removeFromTop(50));
            a.removeFromTop(5);
            auto knobs = a.withTrimmedBottom(-6);
            tune_.setBounds(knobs.removeFromLeft(kw).reduced(4, 0));
            decay_.setBounds(knobs.removeFromLeft(kw).reduced(4, 0));
            tone_.setBounds(knobs.removeFromLeft(kw).reduced(4, 0));
            char_.setBounds(knobs.removeFromLeft(kw).reduced(4, 0));
            flam_.setBounds(knobs.reduced(4, 0));
        }
        r.removeFromTop(10);

        // ---- Row B: modulation + output
        auto rowB = r.removeFromTop(146);
        sendArea_ = rowB.removeFromRight(300);
        rowB.removeFromRight(10);
        modArea_ = rowB;
        {
            auto a = modArea_.reduced(12, 0);
            a.removeFromTop(30);
            for (auto* s : slots_) s->setBounds(a.removeFromTop(28));
            a.removeFromTop(4);
            auto lfo = a.removeFromTop(26);
            lfoLabel_ = lfo.removeFromLeft(80);
            lfoRate_.setBounds(lfo.removeFromLeft(110).reduced(0, 1));
            lfo.removeFromLeft(8);
            lfoShape_.setBounds(lfo.removeFromLeft(110).reduced(0, 1));
        }
        {
            auto a = sendArea_.reduced(10, 0);
            out_.setBounds(a.removeFromTop(30).removeFromRight(96).reduced(0, 4));
            a.removeFromBottom(8);
            const int w = a.getWidth() / 4;
            level_.setBounds(a.removeFromLeft(w));
            pan_.setBounds(a.removeFromLeft(w));
            send1_.setBounds(a.removeFromLeft(w));
            send2_.setBounds(a);
        }
        r.removeFromTop(10);

        // ---- Row C: channel inserts
        auto rowC = r;
        eqArea_ = rowC.removeFromLeft(334);
        rowC.removeFromLeft(10);
        drvArea_ = rowC.removeFromLeft(184);
        rowC.removeFromLeft(10);
        cmpArea_ = rowC;
        {
            auto a = eqArea_.reduced(10, 0);
            auto head = a.removeFromTop(30);
            eqOn_.setBounds(head.removeFromRight(44).reduced(0, 6));
            eq_.setBounds(a.removeFromTop(100));
            a.removeFromTop(4);
            const int w = a.getWidth() / 7;
            for (auto* k : { &eqLoF_, &eqLoG_, &eqMidF_, &eqMidQ_, &eqMidG_, &eqHiF_ }) k->setBounds(a.removeFromLeft(w).withHeight(78));
            eqHiG_.setBounds(a.withHeight(78));
        }
        {
            auto a = drvArea_.reduced(10, 0);
            auto head = a.removeFromTop(30);
            drvOn_.setBounds(head.removeFromRight(44).reduced(0, 6));
            drvMode_.setBounds(a.removeFromTop(24));
            a.removeFromTop(6);
            driveView_.setBounds(a.removeFromTop(a.getHeight() - 92));
            a.removeFromTop(6);
            const int w = a.getWidth() / 3;
            drive_.setBounds(a.removeFromLeft(w).withHeight(84));
            drvTone_.setBounds(a.removeFromLeft(w).withHeight(84));
            drvTrim_.setBounds(a.withHeight(84));
        }
        {
            auto a = cmpArea_.reduced(10, 0);
            auto head = a.removeFromTop(30);
            cmpOn_.setBounds(head.removeFromRight(44).reduced(0, 6));
            grLabel_ = head.removeFromRight(76).withTrimmedRight(6);
            auto row1 = a.removeFromTop(82);
            compView_.setBounds(row1.removeFromLeft(100));
            row1.removeFromLeft(4);
            cmpThr_.setBounds(row1.removeFromLeft(row1.getWidth() / 2));
            cmpRat_.setBounds(row1);
            a.removeFromTop(8);
            auto row2 = a.removeFromTop(78);
            const int w = row2.getWidth() / 3;
            cmpAtk_.setBounds(row2.removeFromLeft(w));
            cmpRel_.setBounds(row2.removeFromLeft(w));
            cmpMak_.setBounds(row2);
        }
    }

    bool isInterestedInFileDrag(const juce::StringArray& files) override { return files.size() > 0 && MutadrumsAudioProcessor::canLoad(files[0]); }
    void filesDropped(const juce::StringArray& files, int, int) override { loadSample(files[0]); }

private:
    void loadSample(const juce::File& file) {
        if (proc_.loadSample(voice_, file)) proc_.triggerVoiceManual(voice_);
        else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Couldn't load this file",
                                                    file.getFileName() + " is not an audio file Mutadrums can read.");
    }
    void chooseSample() {
        chooser_ = std::make_unique<juce::FileChooser>("Load a sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [self = juce::Component::SafePointer<VoicePage>(this)](const juce::FileChooser& fc) {
                                  if (self != nullptr && fc.getResult().existsAsFile()) self->loadSample(fc.getResult());
                              });
    }
    void setEngine(int e) {
        engineIdx_ = e;
        if (sampleName_.isNotEmpty()) {
            tone_.setLabel("Tone");
            char_.setLabel("Start");
            tone_.setTooltipText("Below the middle cuts highs, above it cuts lows");
            char_.setTooltipText("Where in the sample a hit starts. Modulate it for variation.");
            repaint();
            return;
        }
        const auto& info = getEngineInfo(e);
        tone_.setLabel(info.toneLabel);
        char_.setLabel(info.charLabel);
        tone_.setTooltipText(juce::String(info.toneLabel) + " - tone control for " + info.name);
        char_.setTooltipText(juce::String(info.charLabel) + " - character control for " + info.name);
        repaint();
    }

    MutadrumsAudioProcessor& proc_;
    APVTS& state_;
    int voice_{ 0 }, engineIdx_{ 0 };
    float gr_{ 0.0f };

    juce::Rectangle<int> soundArea_, blurbArea_, modArea_, sendArea_, eqArea_, drvArea_, cmpArea_, lfoLabel_, grLabel_;

    ChoiceBox engine_{ "Engine" }, trig_{ "Trigger" }, choke_{ "Choke" }, note_{ "MIDI Note" }, out_;
    Knob tune_{ "Tune" }, decay_{ "Decay" }, tone_{ "Tone" }, char_{ "Character" };
    Knob level_{ "Level", Theme::text }, pan_{ "Pan", Theme::text }, send1_{ "Delay", Theme::marblesT(0) }, send2_{ "Reverb", Theme::marblesT(1) };

    Knob flam_{ "Flam" };
    ToggleChip sampleOn_{ "SAMPLE" };
    juce::TextButton load_{ "LOAD..." };
    juce::String sampleName_;
    std::unique_ptr<juce::FileChooser> chooser_;

    juce::OwnedArray<ModSlotRow> slots_;
    ChoiceBox lfoRate_, lfoShape_;

    ToggleChip eqOn_{ "ON" }, drvOn_{ "ON" }, cmpOn_{ "ON" };
    EqCurve eq_;
    HitView hit_;
    DriveView driveView_;
    CompView compView_;
    Knob eqLoF_{ "Low" }, eqLoG_{ "Gain" }, eqMidF_{ "Mid" }, eqMidQ_{ "Q" }, eqMidG_{ "Gain" }, eqHiF_{ "High" }, eqHiG_{ "Gain" };
    Segmented drvMode_;
    Knob drive_{ "Drive" }, drvTone_{ "Tone" }, drvTrim_{ "Trim" };
    Knob cmpThr_{ "Thresh" }, cmpRat_{ "Ratio" }, cmpAtk_{ "Attack" }, cmpRel_{ "Release" }, cmpMak_{ "Makeup" };

    std::unique_ptr<juce::ParameterAttachment> engineWatch_;
};

} // namespace Mutadrums
