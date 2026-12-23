// Mutadrums - generative drum machine
// Copyright (C) 2026 mtyas
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#include "PluginEditor.h"
#include <iostream>

using namespace Mutadrums;
namespace ID = Mutadrums::Params::ID;

static int passed = 0, failed = 0;
static void check(bool ok, const juce::String& what) {
    (ok ? passed : failed)++;
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << what << std::endl;
}

struct Host : public juce::AudioPlayHead {
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setBpm(bpm);
        p.setPpqPosition(ppq);
        p.setIsPlaying(playing);
        return p;
    }
    double bpm{ 120.0 }, ppq{ 0.0 };
    bool playing{ true };
};

struct Rig {
    static constexpr int kBlock = 480; // 120 BPM at 48 kHz: 50 blocks per beat
    Rig() {
        p.setPlayHead(&host);
        p.prepareToPlay(48000.0, kBlock);
        buffer.setSize(p.getTotalNumOutputChannels(), kBlock);
        set(ID::run, 1.0f);
        set(ID::hostSync, 1.0f);
        set(ID::gridsSwing, 0.0f);
        set(ID::marblesJitter, 0.0f);
    }
    void set(const juce::String& id, float v) {
        auto* q = p.getAPVTS().getParameter(id);
        q->setValueNotifyingHost(q->convertTo0to1(v));
    }
    float get(const juce::String& id) { return p.getAPVTS().getRawParameterValue(id)->load(); }
    void play(double beats) {
        for (int i = 0; i < juce::roundToInt(beats * 50.0); ++i) {
            juce::MidiBuffer midi;
            p.processBlock(buffer, midi);
            if (host.playing) host.ppq += 0.02;
        }
    }
    uint32_t hits(int v) const { return p.voiceHitCount[static_cast<size_t>(v)].load(); }
    MutadrumsAudioProcessor p;
    Host host;
    juce::AudioBuffer<float> buffer;
};

static juce::String notesOf(const MidiCapture::Clip& clip) {
    juce::String s;
    for (const auto* e : clip.sequence)
        if (e->message.isNoteOn())
            s << juce::roundToInt(e->message.getTimeStamp() * 32.0) << ":" << e->message.getNoteNumber() << ":" << static_cast<int>(e->message.getVelocity()) << " ";
    return s;
}

static void testPatternText() {
    StepPatterns a, b;
    a.set(1, 3, 63, { 127, 4, 127, 1 });
    a.set(1, 0, 0, { 1, 1, 0, 100 });
    a.setLength(1, 3, 64);
    a.setLength(1, 0, 7);
    b.fromText(2, a.toText(1));
    check(b.get(2, 3, 63) == a.get(1, 3, 63) && b.get(2, 0, 0) == a.get(1, 0, 0), "Steps survive being saved as text");
    check(b.getLength(2, 3) == 64 && b.getLength(2, 0) == 7 && b.getLength(2, 5) == 16, "Lane lengths survive being saved as text");
    b.fromText(0, "999;70,5,1,0,100;-1,5,1,0,100;x|;;,|0");
    check(b.getLength(0, 0) == 64 && b.isEmpty(0), "Damaged pattern text is ignored safely");
}

static void testLockedTiming() {
    Rig r;
    r.set(ID::patLock, 1.0f);
    auto& pat = r.p.getPatterns();
    pat.set(0, 0, 0, { 100, 1, 0, 100 });
    pat.set(0, 1, 4, { 90, 4, 0, 100 });
    pat.set(0, 2, 2, { 80, 1, 64, 100 });
    pat.set(0, 3, 1, { 70, 1, 0, 0 });
    pat.setLength(0, 4, 3);
    pat.set(0, 4, 0, { 60, 1, 0, 100 });
    const auto h0 = r.hits(0), h1 = r.hits(1), h2 = r.hits(2), h3 = r.hits(3), h4 = r.hits(4);
    r.play(4.0);
    check(r.hits(0) - h0 == 1 && r.hits(2) - h2 == 1, "A locked pattern plays its hits once per bar");
    check(r.hits(1) - h1 == 4, "A ratchet of four plays four hits");
    check(r.hits(3) == h3, "A step with 0% chance never plays");
    check(r.hits(4) - h4 == 6, "A three-step lane loops on its own length");

    const auto clip = r.p.getMidiClip(1);
    juce::Array<double> ratchet;
    double late = -1.0;
    const int note1 = juce::roundToInt(r.get(Params::vid(1, Params::V::note))), note2 = juce::roundToInt(r.get(Params::vid(2, Params::V::note)));
    for (const auto* e : clip.sequence) {
        if (e->message.isNoteOn() && e->message.getNoteNumber() == note1) ratchet.add(e->message.getTimeStamp());
        if (e->message.isNoteOn() && e->message.getNoteNumber() == note2) late = e->message.getTimeStamp();
    }
    bool even = ratchet.size() == 4;
    for (int i = 0; even && i < 4; ++i) even = std::abs(ratchet[i] - (1.0 + i / 16.0)) < 0.001;
    check(even, "Ratchets are evenly spaced within the step");
    check(std::abs(late - 0.625) < 0.001, "A delayed step plays late by the right amount");

    r.host.ppq = 100.0;
    const auto before = r.hits(0);
    r.play(4.0);
    check(r.hits(0) - before == 1, "The pattern stays on the bar after the song position jumps");

    r.host.playing = false;
    const auto stopped = r.hits(0) + r.hits(1) + r.hits(4);
    r.play(8.0);
    check(r.hits(0) + r.hits(1) + r.hits(4) == stopped, "Nothing plays while the host is stopped");
}

static void testCapture() {
    Rig r;
    check(!r.p.captureToPattern(1), "Capture before anything has played does nothing");
    r.set(ID::gridsChaos, 0.0f);
    r.set(ID::gridsDensBD, 0.9f);
    r.set(ID::gridsDensHH, 0.9f);
    r.play(16.0);
    const auto heard = r.p.getMidiClip(2);
    check(heard.numNotes > 4 && std::abs(heard.lengthInBeats - 8.0) < 1.0e-9, "Two bars can be taken out as MIDI");
    check(r.p.captureToPattern(2) && r.get(ID::patLock) > 0.5f, "Capture locks the pattern");
    r.play(16.0);
    const auto locked = r.p.getMidiClip(2);
    check(notesOf(heard) == notesOf(locked), "The locked pattern plays exactly what was captured");
    if (notesOf(heard) != notesOf(locked)) std::cout << notesOf(heard) << "\n" << notesOf(locked) << std::endl;

    const auto text = r.p.getPatterns().toText(0);
    r.p.getUndoManager().undo();
    check(r.p.getPatterns().isEmpty(0), "Undo takes the capture back");
    r.p.getUndoManager().redo();
    check(r.p.getPatterns().toText(0) == text, "Redo brings it again");

    juce::MemoryBlock state;
    r.p.getStateInformation(state);
    Rig other;
    other.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(other.p.getPatterns().toText(0) == text && other.get(ID::patLock) > 0.5f, "Patterns are saved with the project");

    const auto file = juce::File::createTempFile(".mid");
    check(MidiCapture::writeFile(locked, file), "The MIDI file can be written");
    juce::MidiFile in;
    juce::FileInputStream stream(file);
    check(stream.openedOk() && in.readFrom(stream) && in.getNumTracks() == 1, "The MIDI file can be read back");
    file.deleteFile();
}

static void testSwingCapture() {
    Rig r;
    r.set(ID::gridsSwing, 0.5f);
    r.set(ID::gridsDensHH, 1.0f);
    r.set(ID::gridsChaos, 0.0f);
    r.play(8.0);
    const auto heard = notesOf(r.p.getMidiClip(1));
    r.p.captureToPattern(1);
    r.play(8.0);
    check(heard.isNotEmpty() && heard == notesOf(r.p.getMidiClip(1)), "Swing is not added twice after a capture");
}

static void testFill() {
    const auto count = [](bool fill) {
        Rig r;
        r.set(ID::gridsDensBD, 0.4f);
        r.set(ID::gridsDensSD, 0.4f);
        r.set(ID::gridsDensHH, 0.4f);
        r.set(ID::gridsChaos, 0.0f);
        r.set(ID::fill, fill ? 1.0f : 0.0f);
        uint32_t before = 0, after = 0;
        for (int v = 0; v < 8; ++v) before += r.hits(v);
        r.play(16.0);
        for (int v = 0; v < 8; ++v) after += r.hits(v);
        return after - before;
    };
    check(count(true) > count(false), "Fill plays more hits");
}

int main() {
    const juce::ScopedJuceInitialiser_GUI init;
    testPatternText();
    testLockedTiming();
    testCapture();
    testSwingCapture();
    testFill();
    std::cout << passed << " passed, " << failed << " failed" << std::endl;
    return failed == 0 ? 0 : 1;
}
