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
//  Full-window preset browser: groups and categories | presets, search, favourites, random, save / rename / delete
// =====================================================================================
class PresetBrowser : public juce::Component {
public:
    explicit PresetBrowser(MutadrumsAudioProcessor& p) : proc_(p), catModel_(*this), presetModel_(*this) {
        addAndMakeVisible(categories_);
        addAndMakeVisible(presets_);
        categories_.setModel(&catModel_);
        presets_.setModel(&presetModel_);
        categories_.setRowHeight(30);
        presets_.setRowHeight(40);
        for (auto* lb : { &categories_, &presets_ }) {
            lb->setColour(juce::ListBox::backgroundColourId, Theme::well);
            lb->setColour(juce::ListBox::outlineColourId, Theme::outline);
            lb->setOutlineThickness(1);
        }

        search_.setTextToShowWhenEmpty("Search presets...", Theme::textFaint);
        search_.onTextChange = [this] { refreshPresets(); };
        search_.setFont(Theme::font(14.0f));
        addAndMakeVisible(search_);

        for (auto* b : { &random_, &close_, &del_, &rename_, &saveBtn_ }) addAndMakeVisible(b);
        random_.setTooltip("Loads any preset of this group");
        random_.onClick = [this] {
            load(proc_.getPresetManager().randomIndex());
            refreshPresets();
        };
        rename_.setTooltip("Gives the selected user preset the name and category written below");
        rename_.onClick = [this] { renameSelected(); };
        close_.onClick = [this] { if (onClose) onClose(); };
        del_.onClick = [this] { deleteSelected(); };
        del_.setTooltip("Moves the selected user preset to the bin (factory presets can't be deleted)");

        saveName_.setTextToShowWhenEmpty("Preset name", Theme::textFaint);
        saveCat_.setTextToShowWhenEmpty("Category", Theme::textFaint);
        for (auto* t : { &saveName_, &saveCat_ }) { t->setFont(Theme::font(14.0f)); addAndMakeVisible(t); }
        saveBtn_.setColour(juce::TextButton::buttonColourId, Theme::ok.withAlpha(0.85f));
        saveBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff111111));
        saveBtn_.onClick = [this] { saveCurrent(); };
        saveName_.onReturnKey = [this] { saveCurrent(); };
        saveName_.onTextChange = [this] { updateButtons(); };
    }

    std::function<void()> onClose;
    std::function<void()> onLoaded;

    void open(bool focusSave = false) {
        proc_.getPresetManager().reloadAllPresets();
        refreshCategories();
        refreshPresets();
        saveName_.setText(proc_.getCurrentPresetName(), false);
        updateButtons();
        if (saveCat_.isEmpty() || ownSelected()) saveCat_.setText(ownSelected() ? juce::String(proc_.getPresetManager().getCurrentPreset().category) : juce::String("User"), false);
        setVisible(true);
        toFront(true);
        if (focusSave) { saveName_.grabKeyboardFocus(); saveName_.selectAll(); }
        else search_.grabKeyboardFocus();
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(Theme::bg.withAlpha(0.88f));
        Theme::panelBox(g, box_.toFloat(), "Presets", Theme::accent);
        g.setColour(Theme::textDim);
        g.setFont(Theme::label());
        g.drawText("CATEGORIES", catLabel_, juce::Justification::centredLeft);
        g.drawText("SAVE CURRENT SOUND AS", saveLabel_, juce::Justification::centredLeft);
        // Description of the selected preset
        const int sel = selectedPresetIndex();
        if (sel >= 0) {
            const auto& pd = proc_.getPresetManager().getAllPresets()[static_cast<size_t>(sel)];
            g.setColour(Theme::text);
            g.setFont(Theme::font(14.0f, true));
            g.drawText(pd.name, descArea_.withHeight(18), juce::Justification::centredLeft);
            g.setColour(Theme::textDim);
            g.setFont(Theme::font(12.5f));
            g.drawFittedText(pd.description.empty() ? juce::String("No description") : juce::String(pd.description),
                             descArea_.withTrimmedTop(20), juce::Justification::topLeft, 3);
        }
    }

    void resized() override {
        box_ = getLocalBounds().reduced(60, 40);
        auto r = box_.reduced(14, 0);
        auto head = r.removeFromTop(38);
        close_.setBounds(head.removeFromRight(80).reduced(0, 7));
        r.removeFromBottom(12);

        auto bottom = r.removeFromBottom(112);
        auto saveCol = bottom.removeFromRight(330);
        descArea_ = bottom.reduced(0, 8);
        saveLabel_ = saveCol.removeFromTop(22);
        saveName_.setBounds(saveCol.removeFromTop(30));
        saveCol.removeFromTop(6);
        auto sr = saveCol.removeFromTop(30);
        saveBtn_.setBounds(sr.removeFromRight(90));
        sr.removeFromRight(6);
        saveCat_.setBounds(sr);

        r.removeFromBottom(8);
        auto left = r.removeFromLeft(200);
        catLabel_ = left.removeFromTop(22);
        categories_.setBounds(left);
        r.removeFromLeft(12);
        auto top = r.removeFromTop(30);
        random_.setBounds(top.removeFromRight(80));
        top.removeFromRight(6);
        del_.setBounds(top.removeFromRight(74));
        top.removeFromRight(6);
        rename_.setBounds(top.removeFromRight(80));
        top.removeFromRight(10);
        search_.setBounds(top);
        r.removeFromTop(8);
        presets_.setBounds(r);
    }

    bool keyPressed(const juce::KeyPress& k) override {
        if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
        if (k == juce::KeyPress::returnKey && !saveName_.hasKeyboardFocus(true)) { if (onClose) onClose(); return true; }
        return false;
    }

private:
    // ---- list models
    struct CatModel : public juce::ListBoxModel {
        explicit CatModel(PresetBrowser& o) : owner(o) {}
        int getNumRows() override { return static_cast<int>(owner.proc_.getPresetManager().getCategories().size()); }
        void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
            const auto& cats = owner.proc_.getPresetManager().getCategories();
            if (row < 0 || row >= static_cast<int>(cats.size())) return;
            if (selected) { g.setColour(Theme::accent.withAlpha(0.18f)); g.fillRect(0, 0, w, h); }
            g.setColour(selected ? Theme::accent : Theme::text);
            g.setFont(Theme::font(13.5f, selected));
            g.drawText(cats[static_cast<size_t>(row)], 12, 0, w - 50, h, juce::Justification::centredLeft);
            g.setColour(Theme::textFaint);
            g.setFont(Theme::font(11.5f));
            g.drawText(juce::String(owner.proc_.getPresetManager().getIndicesForCategory(cats[static_cast<size_t>(row)]).size()), w - 44, 0, 32, h, juce::Justification::centredRight);
        }
        void selectedRowsChanged(int row) override {
            auto& pm = owner.proc_.getPresetManager();
            if (juce::isPositiveAndBelow(row, static_cast<int>(pm.getCategories().size()))) pm.setGroup(pm.getCategories()[static_cast<size_t>(row)]);
            owner.refreshPresets();
        }
        PresetBrowser& owner;
    };

    struct PresetModel : public juce::ListBoxModel {
        explicit PresetModel(PresetBrowser& o) : owner(o) {}
        int getNumRows() override { return static_cast<int>(owner.filtered_.size()); }
        void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
            if (row < 0 || row >= static_cast<int>(owner.filtered_.size())) return;
            const int idx = owner.filtered_[static_cast<size_t>(row)];
            const auto& pd = owner.proc_.getPresetManager().getAllPresets()[static_cast<size_t>(idx)];
            const bool current = idx == owner.proc_.getPresetManager().getCurrentPresetIndex();
            if (selected) { g.setColour(Theme::accent.withAlpha(0.16f)); g.fillRect(0, 0, w, h); }
            g.setColour(Theme::outline.withAlpha(0.6f));
            g.drawHorizontalLine(h - 1, 0.0f, static_cast<float>(w));
            const bool starred = owner.proc_.getPresetManager().isFavourite(idx);
            juce::Path star;
            star.addStar({ kStarWidth * 0.5f, h * 0.5f }, 5, 3.2f, 7.0f);
            g.setColour(starred ? Theme::accent : Theme::textFaint);
            if (starred) g.fillPath(star); else g.strokePath(star, juce::PathStrokeType(1.0f));
            g.setColour(current ? Theme::accent : Theme::text);
            g.setFont(Theme::font(14.0f, true));
            g.drawText(pd.name, kStarWidth, 3, w - 146 - kStarWidth, h / 2, juce::Justification::bottomLeft);
            g.setColour(Theme::textDim);
            g.setFont(Theme::font(11.5f));
            g.drawText(pd.description, kStarWidth, h / 2 + 1, w - 146 - kStarWidth, h / 2 - 4, juce::Justification::topLeft);
            g.setColour(pd.isFactory ? Theme::textFaint : Theme::ok);
            g.setFont(Theme::font(11.0f, true));
            g.drawText(juce::String(pd.category).toUpperCase() + (pd.isFactory ? "" : "  -  USER"), w - 140, 0, 128, h,
                       juce::Justification::centredRight);
        }
        // A click or the arrow keys load; the star only marks
        void selectedRowsChanged(int) override {
            if (!owner.filling_ && !owner.starClicked()) owner.load(owner.selectedPresetIndex());
            owner.updateButtons();
            owner.repaint();
        }
        void listBoxItemClicked(int row, const juce::MouseEvent& e) override {
            if (e.x >= kStarWidth || row < 0 || row >= static_cast<int>(owner.filtered_.size())) return;
            owner.proc_.getPresetManager().toggleFavourite(owner.filtered_[static_cast<size_t>(row)]);
            const auto top = owner.presets_.getViewport()->getViewPosition();
            owner.refreshPresets();
            owner.presets_.getViewport()->setViewPosition(top);
        }
        void listBoxItemDoubleClicked(int, const juce::MouseEvent& e) override { if (e.x >= kStarWidth && owner.onClose) owner.onClose(); }
        void returnKeyPressed(int) override { if (owner.onClose) owner.onClose(); }
        PresetBrowser& owner;
    };

    void refreshCategories() {
        categories_.updateContent();
        const auto& cats = proc_.getPresetManager().getCategories();
        const auto at = std::find(cats.begin(), cats.end(), proc_.getPresetManager().getGroup());
        categories_.selectRow(at == cats.end() ? 0 : static_cast<int>(at - cats.begin()));
        categories_.repaint();
    }

    void refreshPresets() {
        auto& pm = proc_.getPresetManager();
        const auto& cats = pm.getCategories();
        const int c = categories_.getSelectedRow();
        const std::string cat = (c >= 0 && c < static_cast<int>(cats.size())) ? cats[static_cast<size_t>(c)] : "All";
        filtered_ = pm.getIndicesForCategory(cat, search_.getText());
        const juce::ScopedValueSetter<bool> quiet(filling_, true);
        presets_.updateContent();
        presets_.deselectAllRows();
        // select the current preset if visible
        const int cur = pm.getCurrentPresetIndex();
        for (size_t i = 0; i < filtered_.size(); ++i)
            if (filtered_[i] == cur) { presets_.selectRow(static_cast<int>(i)); break; }
        presets_.repaint();
        categories_.repaint();
        updateButtons();
        repaint();
    }

    int selectedPresetIndex() const {
        const int row = presets_.getSelectedRow();
        return (row >= 0 && row < static_cast<int>(filtered_.size())) ? filtered_[static_cast<size_t>(row)] : -1;
    }

    void load(int idx) {
        auto& pm = proc_.getPresetManager();
        if (idx < 0 || (idx == pm.getCurrentPresetIndex() && proc_.getCurrentPresetName() == juce::String(pm.getCurrentPreset().name))) return;
        proc_.loadPreset(idx);
        if (pm.getGroup() != PresetManager::kLastUsed) pm.noteUsed(idx);
        saveName_.setText(proc_.getCurrentPresetName(), false);
        saveCat_.setText(ownSelected() ? juce::String(pm.getCurrentPreset().category) : juce::String("User"), false);
        if (onLoaded) onLoaded();
        presets_.repaint();
        categories_.repaint();
    }

    bool starClicked() const {
        const auto& mouse = juce::Desktop::getInstance().getMainMouseSource();
        if (!juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return false;
        const auto x = presets_.getLocalPoint(nullptr, mouse.getScreenPosition()).x;
        return x >= 0.0f && x < static_cast<float>(kStarWidth);
    }

    bool ownSelected() const {
        const int idx = selectedPresetIndex();
        return idx >= 0 && !proc_.getPresetManager().getAllPresets()[static_cast<size_t>(idx)].isFactory;
    }

    void updateButtons() {
        del_.setEnabled(ownSelected());
        rename_.setEnabled(ownSelected());
        saveBtn_.setButtonText(proc_.getPresetManager().ownPresetExists(saveName_.getText()) && saveName_.getText().isNotEmpty() ? "Replace" : "Save");
    }

    void renameSelected() {
        if (!ownSelected()) return;
        if (proc_.getPresetManager().renamePreset(selectedPresetIndex(), saveName_.getText(), saveCat_.getText())) {
            proc_.setCurrentPresetName(saveName_.getText().trim());
            if (onLoaded) onLoaded();
        } else {
            juce::NativeMessageBox::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::WarningIcon).withTitle("Not renamed")
                                                  .withMessage("Write a new name below the list first, one that no other preset has.").withButton("OK").withAssociatedComponent(this), nullptr);
        }
        refreshCategories();
        refreshPresets();
    }

    void deleteSelected() {
        if (!ownSelected()) return;
        proc_.getPresetManager().deletePreset(selectedPresetIndex());
        refreshCategories();
        refreshPresets();
    }

    void saveCurrent() {
        auto name = saveName_.getText().trim();
        if (name.isEmpty()) { saveName_.grabKeyboardFocus(); return; }
        auto cat = saveCat_.getText().trim();
        if (cat.isEmpty()) cat = "User";
        auto preset = proc_.captureState();
        preset.name = name.toStdString();
        preset.category = cat.toStdString();
        preset.author = "User";
        if (proc_.getPresetManager().saveUserPreset(preset)) {
            proc_.setCurrentPresetName(name);
            refreshCategories();
            refreshPresets();
            if (onLoaded) onLoaded();
        }
    }

    MutadrumsAudioProcessor& proc_;
    CatModel catModel_;
    PresetModel presetModel_;
    juce::ListBox categories_, presets_;
    juce::TextEditor search_, saveName_, saveCat_;
    juce::TextButton random_{ "Random" }, close_{ "Close" }, del_{ "Delete" }, rename_{ "Rename" }, saveBtn_{ "Save" };
    std::vector<int> filtered_;
    bool filling_{ false }; // the list is being filled: a new selection loads nothing
    static constexpr int kStarWidth = 30;
    juce::Rectangle<int> box_, catLabel_, saveLabel_, descArea_;
};

} // namespace Mutadrums
