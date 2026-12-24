// Mutadrums - generative drum machine
// Copyright (C) 2026 mtyas
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

namespace Mutadrums {

using APVTS = juce::AudioProcessorValueTreeState;

// =====================================================================================
//  Knob — label on top, rotary in the middle, live value underneath.
//  Double-click resets to default, drag for coarse, Shift-drag for fine. Click the value to type one,
//  right-click for a menu.
// =====================================================================================
class Knob : public juce::Component, private juce::Slider::Listener {
public:
    explicit Knob(const juce::String& labelText = {}, juce::Colour accentColour = Theme::accent, bool bipolar = false)
        : label_(labelText) {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
        slider.setMouseDragSensitivity(220);
        slider.setVelocityBasedMode(false);
        slider.setPopupDisplayEnabled(false, false, nullptr);
        slider.addListener(this);
        slider.addMouseListener(this, false);
        setAccent(accentColour);
        setBipolar(bipolar);
        addAndMakeVisible(slider);
    }
    ~Knob() override { slider.removeMouseListener(this); slider.removeListener(this); }

    void attach(APVTS& state, const juce::String& paramID, juce::UndoManager* um = nullptr) {
        attachment_.reset();
        if (auto* p = state.getParameter(paramID)) {
            param_ = p;
            attachment_ = std::make_unique<juce::SliderParameterAttachment>(*p, slider, um);
            if (tooltip_.isEmpty()) slider.setTooltip(p->getName(64));
        }
        repaint();
    }

    void setLabel(const juce::String& t) { if (t != label_) { label_ = t; repaint(); } }
    void setTooltipText(const juce::String& t) { tooltip_ = t; slider.setTooltip(t); }
    void setAccent(juce::Colour c) { slider.getProperties().set("accent", static_cast<juce::int64>(c.getARGB())); slider.repaint(); }
    void setBipolar(bool b) { slider.getProperties().set("bipolar", b); }
    void setShowValue(bool b) { showValue_ = b; repaint(); }

    // Normalised (0..1 range units) modulation offset to draw as a teal arc. NaN/0 hides it.
    void setModOffset(float normalised) {
        if (std::abs(normalised - lastMod_) < 0.001f) return;
        lastMod_ = normalised;
        if (std::abs(normalised) < 0.001f) slider.getProperties().remove("modOffset");
        else slider.getProperties().set("modOffset", normalised);
        slider.repaint();
    }

    juce::Slider slider;

    void resized() override {
        auto r = getLocalBounds();
        const int labelH = label_.isNotEmpty() ? 14 : 0;
        r.removeFromTop(labelH);
        if (showValue_) r.removeFromBottom(14);
        slider.setBounds(r);
    }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds();
        if (label_.isNotEmpty()) {
            g.setColour(isEnabled() ? Theme::textDim : Theme::textFaint);
            g.setFont(Theme::label());
            g.drawFittedText(label_.toUpperCase(), r.removeFromTop(14), juce::Justification::centred, 1, 0.8f);
        }
        if (showValue_) {
            if (overValue_ && isEnabled()) {
                g.setColour(Theme::outline);
                g.fillRoundedRectangle(getLocalBounds().removeFromBottom(14).reduced(getWidth() > 60 ? 8 : 1, 0).toFloat(), 3.0f);
            }
            g.setColour(overValue_ || slider.isMouseOverOrDragging() ? Theme::text : Theme::textDim.brighter(0.2f));
            g.setFont(Theme::value());
            g.drawFittedText(slider.getTextFromValue(slider.getValue()), r.removeFromBottom(14),
                             juce::Justification::centred, 1, 0.8f);
        }
    }

    void enablementChanged() override { slider.setEnabled(isEnabled()); repaint(); }

    void mouseMove(const juce::MouseEvent& e) override { setOverValue(e.eventComponent == this && showValue_ && e.y >= getHeight() - 14); }
    void mouseExit(const juce::MouseEvent&) override { setOverValue(false); }
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) showMenu();
        else if (e.eventComponent == &slider) slider.setMouseDragSensitivity(e.mods.isShiftDown() ? 1600 : 220);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (overValue_ && isEnabled() && !e.mods.isPopupMenu() && !e.mouseWasDraggedSinceMouseDown()) typeValue();
    }

    void typeValue() {
        editor_ = std::make_unique<juce::TextEditor>();
        editor_->setJustification(juce::Justification::centred);
        editor_->setFont(Theme::value());
        editor_->setBorder({ 0, 0, 0, 0 });
        editor_->setIndents(1, 0);
        editor_->setText(slider.getTextFromValue(slider.getValue()), false);
        addAndMakeVisible(*editor_);
        editor_->setBounds(getLocalBounds().removeFromBottom(16));
        const auto finish = [safe = juce::Component::SafePointer<Knob>(this)](bool use) {
            if (safe == nullptr || safe->editor_ == nullptr) return;
            const auto text = safe->editor_->getText().trim();
            if (use && text.isNotEmpty() && text != safe->slider.getTextFromValue(safe->slider.getValue())) {
                juce::Slider::ScopedDragNotification gesture(safe->slider);
                safe->slider.setValue(safe->slider.getValueFromText(text), juce::sendNotificationSync);
            }
            juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->editor_.reset(); }); // it is still calling us
        };
        editor_->onReturnKey = [finish] { finish(true); };
        editor_->onFocusLost = [finish] { finish(true); };
        editor_->onEscapeKey = [finish] { finish(false); };
        editor_->selectAll();
        editor_->grabKeyboardFocus();
    }

private:
    void showMenu() {
        if (!isEnabled()) return;
        juce::PopupMenu m;
        m.addSectionHeader(param_ != nullptr ? param_->getName(64) : label_);
        m.addItem(1, "Reset to " + slider.getTextFromValue(slider.getDoubleClickReturnValue()));
        m.addItem(2, "Type a value...");
        m.setLookAndFeel(&getLookAndFeel());
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [safe = juce::Component::SafePointer<Knob>(this)](int r) {
            if (safe == nullptr) return;
            if (r == 1) {
                juce::Slider::ScopedDragNotification gesture(safe->slider);
                safe->slider.setValue(safe->slider.getDoubleClickReturnValue(), juce::sendNotificationSync);
            }
            if (r == 2) safe->typeValue();
        });
    }
    void setOverValue(bool b) {
        if (b == overValue_) return;
        overValue_ = b;
        setMouseCursor(b ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    std::unique_ptr<juce::TextEditor> editor_;
    bool overValue_{ false };
    void sliderValueChanged(juce::Slider*) override { repaint(); }
    void sliderDragStarted(juce::Slider*) override { repaint(); }
    void sliderDragEnded(juce::Slider*) override { repaint(); }

    juce::String label_, tooltip_;
    bool showValue_{ true };
    float lastMod_{ 0.0f };
    juce::AudioProcessorParameter* param_{ nullptr };
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

// =====================================================================================
//  DragGraph — a picture with one handle that turns two parameters. Drag anywhere in it:
//  sideways for one, up and down for the other. Shift: finely. Double-click: defaults.
// =====================================================================================
class DragGraph : public juce::Component, public juce::SettableTooltipClient {
public:
    DragGraph(APVTS& s, juce::UndoManager* um) : state_(s), um_(um) {
        setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
        setRepaintsOnMouseActivity(true);
    }

    void setTargets(const juce::String& acrossId, const juce::String& upId, bool acrossReversed = false) {
        if (acrossId == ids_[0] && upId == ids_[1]) return;
        ids_ = { acrossId, upId };
        reversed_ = acrossReversed;
        dragging_ = false;
        for (size_t i = 0; i < 2; ++i) {
            params_[i] = dynamic_cast<juce::RangedAudioParameter*>(state_.getParameter(ids_[i]));
            atts_[i] = std::make_unique<juce::ParameterAttachment>(*params_[i], [this](float) { changed(); }, um_);
        }
        changed();
    }
    void setColour(juce::Colour c) { colour_ = c; repaint(); }

    void mouseDown(const juce::MouseEvent& e) override {
        if (params_[0] == nullptr || e.mods.isPopupMenu() || !isEnabled()) return;
        dragging_ = true;
        last_ = e.position;
        for (size_t i = 0; i < 2; ++i) { at_[i] = params_[i]->getValue(); atts_[i]->beginGesture(); }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (!dragging_) return;
        const float speed = e.mods.isShiftDown() ? 0.15f : 1.0f;
        const float moved[2] = { (e.position.x - last_.x) / travel().x * (reversed_ ? -1.0f : 1.0f), (last_.y - e.position.y) / travel().y };
        for (size_t i = 0; i < 2; ++i) {
            at_[i] = juce::jlimit(0.0f, 1.0f, at_[i] + speed * moved[i]);
            atts_[i]->setValueAsPartOfGesture(params_[i]->convertFrom0to1(at_[i]));
        }
        last_ = e.position;
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (!dragging_) return;
        dragging_ = false;
        for (auto& a : atts_) a->endGesture();
    }
    void mouseDoubleClick(const juce::MouseEvent&) override {
        for (size_t i = 0; i < 2; ++i)
            if (params_[i] != nullptr && isEnabled()) atts_[i]->setValueAsCompleteGesture(params_[i]->convertFrom0to1(params_[i]->getDefaultValue()));
    }

protected:
    virtual void changed() { repaint(); }
    virtual juce::Point<float> travel() const { return { static_cast<float>(getWidth()), static_cast<float>(getHeight()) }; } // pixels for the whole range
    float value(const juce::String& id) const { return state_.getRawParameterValue(id)->load(); }
    bool lit() const { return isEnabled() && isMouseOverOrDragging(); }
    void drawHandle(juce::Graphics& g, juce::Point<float> p) const {
        p = { juce::jlimit(7.0f, getWidth() - 7.0f, p.x), juce::jlimit(7.0f, getHeight() - 7.0f, p.y) };
        g.setColour(colour_.withAlpha(lit() ? 0.4f : 0.2f));
        g.fillEllipse(p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f);
        g.setColour(Theme::well);
        g.fillEllipse(p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour(lit() ? juce::Colours::white : colour_.brighter(0.3f));
        g.fillEllipse(p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
    }
    /** "Decay 50%   Tune +2.0 st" while the mouse is here */
    void drawReadout(juce::Graphics& g, juce::Rectangle<float> area, juce::Justification j = juce::Justification::topRight) const {
        if (!lit() || params_[0] == nullptr) return;
        g.setFont(Theme::font(10.5f, true));
        g.setColour(Theme::text);
        g.drawText(names_[0] + " " + params_[0]->getCurrentValueAsText() + "   " + names_[1] + " " + params_[1]->getCurrentValueAsText(), area, j);
    }

    APVTS& state_;
    juce::UndoManager* um_;
    std::array<juce::String, 2> names_, ids_;
    juce::Colour colour_{ Theme::accent };

private:
    std::array<juce::RangedAudioParameter*, 2> params_{};
    std::array<std::unique_ptr<juce::ParameterAttachment>, 2> atts_;
    std::array<float, 2> at_{};
    juce::Point<float> last_;
    bool reversed_{ false }, dragging_{ false };
};

// =====================================================================================
//  ChoiceBox — combo bound to an AudioParameterChoice (or Int), optional label above.
// =====================================================================================
class ChoiceBox : public juce::Component {
public:
    explicit ChoiceBox(const juce::String& labelText = {}) : label_(labelText) {
        addAndMakeVisible(combo);
    }

    void attach(APVTS& state, const juce::String& paramID, juce::UndoManager* um = nullptr) {
        attachment_.reset();
        combo.clear(juce::dontSendNotification);
        if (auto* p = state.getParameter(paramID)) {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(p)) {
                combo.addItemList(c->choices, 1);
            } else if (auto* ip = dynamic_cast<juce::AudioParameterInt*>(p)) {
                const auto range = ip->getRange();
                for (int v = range.getStart(); v <= range.getEnd(); ++v)
                    combo.addItem(static_cast<juce::AudioProcessorParameter*>(ip)->getText(ip->convertTo0to1(static_cast<float>(v)), 64), v - range.getStart() + 1);
            }
            attachment_ = std::make_unique<juce::ComboBoxParameterAttachment>(*dynamic_cast<juce::RangedAudioParameter*>(p), combo, um);
            if (combo.getTooltip().isEmpty()) combo.setTooltip(p->getName(64));
        }
    }

    void setLabel(const juce::String& t) { label_ = t; resized(); repaint(); }

    juce::ComboBox combo;

    void resized() override {
        auto r = getLocalBounds();
        if (label_.isNotEmpty()) r.removeFromTop(15);
        combo.setBounds(r);
    }
    void paint(juce::Graphics& g) override {
        if (label_.isEmpty()) return;
        g.setColour(Theme::textDim);
        g.setFont(Theme::label());
        g.drawText(label_.toUpperCase(), getLocalBounds().removeFromTop(14), juce::Justification::centredLeft);
    }

private:
    juce::String label_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment_;
};

// =====================================================================================
//  ToggleChip — small pill toggle bound to a bool parameter.
// =====================================================================================
class ToggleChip : public juce::TextButton {
public:
    explicit ToggleChip(const juce::String& t, juce::Colour onColour = Theme::accent) : juce::TextButton(t) {
        setClickingTogglesState(true);
        setColour(juce::TextButton::buttonOnColourId, onColour);
    }
    void attach(APVTS& state, const juce::String& paramID, juce::UndoManager* um = nullptr) {
        attachment_.reset();
        if (auto* p = state.getParameter(paramID)) {
            attachment_ = std::make_unique<juce::ButtonParameterAttachment>(*p, *this, um);
            if (getTooltip().isEmpty()) setTooltip(p->getName(64));
        }
    }
    void setOnColour(juce::Colour c) { setColour(juce::TextButton::buttonOnColourId, c); }

private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment_;
};

// =====================================================================================
//  Segmented — a row of radio buttons bound to a choice parameter.
// =====================================================================================
class Segmented : public juce::Component {
public:
    Segmented() = default;

    void attach(APVTS& state, const juce::String& paramID, juce::UndoManager* um = nullptr,
                juce::StringArray labels = {}) {
        attachment_.reset();
        buttons_.clear();
        auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(paramID));
        if (p == nullptr) return;
        param_ = p;
        if (labels.isEmpty()) {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(p)) labels = c->choices;
        }
        for (int i = 0; i < labels.size(); ++i) {
            auto* b = buttons_.add(new juce::TextButton(labels[i]));
            b->setClickingTogglesState(false);
            b->setColour(juce::TextButton::buttonOnColourId, onColour_);
            b->onClick = [this, i] {
                if (attachment_) attachment_->setValueAsCompleteGesture(static_cast<float>(i));
            };
            addAndMakeVisible(b);
        }
        attachment_ = std::make_unique<juce::ParameterAttachment>(*p, [this](float v) { setSelected(juce::roundToInt(v)); }, um);
        attachment_->sendInitialUpdate();
        resized();
    }

    void setOnColour(juce::Colour c) {
        onColour_ = c;
        for (auto* b : buttons_) b->setColour(juce::TextButton::buttonOnColourId, c);
    }

    void resized() override {
        if (buttons_.isEmpty()) return;
        auto r = getLocalBounds();
        const int w = r.getWidth() / buttons_.size();
        for (int i = 0; i < buttons_.size(); ++i)
            buttons_[i]->setBounds(i == buttons_.size() - 1 ? r : r.removeFromLeft(w).withTrimmedRight(2));
    }

private:
    void setSelected(int idx) {
        for (int i = 0; i < buttons_.size(); ++i) buttons_[i]->setToggleState(i == idx, juce::dontSendNotification);
    }
    juce::OwnedArray<juce::TextButton> buttons_;
    juce::Colour onColour_{ Theme::accent };
    juce::RangedAudioParameter* param_{ nullptr };
    std::unique_ptr<juce::ParameterAttachment> attachment_;
};

// =====================================================================================
//  Meter — vertical (or horizontal) peak meter with smooth fall and peak hold.
// =====================================================================================
class Meter : public juce::Component {
public:
    explicit Meter(bool vertical = true) : vertical_(vertical) { setInterceptsMouseClicks(false, false); }

    void setLevel(float linear) {
        const float db = linear > 0.00001f ? juce::Decibels::gainToDecibels(linear) : -100.0f;
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 54.0f) / 60.0f); // -54..+6 dB
        level_ = norm > level_ ? norm : level_ * 0.86f + norm * 0.14f;
        if (norm >= hold_) { hold_ = norm; holdFrames_ = 30; }
        else if (--holdFrames_ < 0) hold_ = juce::jmax(0.0f, hold_ - 0.015f);
        clip_ = db > -0.3f ? 45 : juce::jmax(0, clip_ - 1);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(Theme::well);
        g.fillRoundedRectangle(r, 2.0f);
        auto fillArea = r.reduced(1.0f);
        const float zeroPos = 54.0f / 60.0f;
        juce::ColourGradient grad = vertical_
            ? juce::ColourGradient(Theme::ok, fillArea.getBottomLeft(), Theme::danger, fillArea.getTopLeft(), false)
            : juce::ColourGradient(Theme::ok, fillArea.getTopLeft(), Theme::danger, fillArea.getTopRight(), false);
        grad.addColour(zeroPos * 0.8, Theme::ok);
        grad.addColour(zeroPos, Theme::accent);
        g.setGradientFill(grad);
        if (vertical_) {
            g.fillRect(fillArea.withTop(fillArea.getBottom() - fillArea.getHeight() * level_));
            const float hy = fillArea.getBottom() - fillArea.getHeight() * hold_;
            if (hold_ > 0.01f) g.fillRect(fillArea.getX(), hy, fillArea.getWidth(), 1.5f);
            if (clip_ > 0) { g.setColour(Theme::danger); g.fillRect(fillArea.withHeight(3.0f)); }
        } else {
            g.fillRect(fillArea.withWidth(fillArea.getWidth() * level_));
            const float hx = fillArea.getX() + fillArea.getWidth() * hold_;
            if (hold_ > 0.01f) g.fillRect(hx, fillArea.getY(), 1.5f, fillArea.getHeight());
        }
    }

private:
    bool vertical_;
    float level_{ 0.0f }, hold_{ 0.0f };
    int holdFrames_{ 0 }, clip_{ 0 };
};

// =====================================================================================
//  DragNumber — compact numeric field: drag up/down to change, double-click to type.
// =====================================================================================
class DragNumber : public juce::Slider {
public:
    DragNumber() {
        setSliderStyle(juce::Slider::LinearBarVertical);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity(400);
        setVelocityBasedMode(false);
        setSliderSnapsToMousePosition(false);
        editor_.setJustification(juce::Justification::centred);
        editor_.setFont(Theme::font(15.0f, true));
        editor_.onReturnKey = [this] { commit(); };
        editor_.onFocusLost = [this] { commit(); };
        editor_.onEscapeKey = [this] { editor_.setVisible(false); };
        addChildComponent(editor_);
    }
    void attach(APVTS& state, const juce::String& paramID, juce::UndoManager* um = nullptr) {
        attachment_.reset();
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(paramID)))
            attachment_ = std::make_unique<juce::SliderParameterAttachment>(*p, *this, um);
        setDoubleClickReturnValue(false, 0.0);
    }
    void setDisplayOverride(const juce::String& s) { if (s != override_) { override_ = s; repaint(); } }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(Theme::well);
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(isMouseOverOrDragging() && isEnabled() ? Theme::outlineHi : Theme::outline);
        g.drawRoundedRectangle(r, 5.0f, 1.0f);
        g.setColour(isEnabled() ? Theme::text : Theme::textDim);
        g.setFont(Theme::font(15.0f, true));
        g.drawText(override_.isNotEmpty() ? override_ : getTextFromValue(getValue()), getLocalBounds(), juce::Justification::centred);
    }
    void resized() override { editor_.setBounds(getLocalBounds().reduced(2)); }
    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (!isEnabled()) return;
        editor_.setText(juce::String(getValue(), 1), false);
        editor_.setVisible(true);
        editor_.grabKeyboardFocus();
        editor_.selectAll();
    }

private:
    void commit() {
        if (!editor_.isVisible()) return;
        const double v = editor_.getText().getDoubleValue();
        editor_.setVisible(false);
        if (v > 0.0) setValue(v, juce::sendNotificationSync);
    }
    juce::TextEditor editor_;
    juce::String override_;
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

} // namespace Mutadrums
