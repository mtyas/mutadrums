// Mutadrums - generative drum machine
// Copyright (C) 2026 mtyas
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#include "PluginEditor.h"
#include "UndoTest.h"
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

// Loudness and pitch helpers for one voice played alone from its pad
static juce::AudioBuffer<float> playPad(Rig& r, int voice, int blocks) {
    r.host.playing = false;
    juce::AudioBuffer<float> out(2, blocks * Rig::kBlock);
    r.p.triggerVoiceManual(voice);
    for (int i = 0; i < blocks; ++i) {
        juce::MidiBuffer midi;
        r.p.processBlock(r.buffer, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom(c, i * Rig::kBlock, r.buffer, c, 0, Rig::kBlock);
    }
    return out;
}
static double risingZeros(const juce::AudioBuffer<float>& b, int from, int to) {
    int n = 0;
    for (int i = from + 1; i < to; ++i) n += b.getSample(0, i - 1) < 0.0f && b.getSample(0, i) >= 0.0f;
    return n * 48000.0 / (to - from);
}
static void soloKit(Rig& r) { // no processing on channel 1, nothing else audible
    using namespace Params;
    r.p.loadPreset(0);
    r.set(ID::run, 0.0f);
    r.set(ID::master, 0.0f);
    r.set(vid(0, V::level), 0.0f);
    r.set(vid(0, V::pan), 0.0f);
    r.set(vid(0, V::solo), 1.0f);
    for (auto* s : { V::eqOn, V::drvOn, V::cmpOn }) r.set(vid(0, s), 0.0f);
    r.set(vid(0, V::send1), -60.0f);
    r.set(vid(0, V::send2), -60.0f);
}
static juce::File makeTone(double seconds, double hz, double rate, int channels) {
    auto file = juce::File::createTempFile(".wav");
    juce::AudioBuffer<float> b(channels, static_cast<int>(seconds * rate));
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample(c, i, 0.5f * static_cast<float>(std::sin(i * hz * juce::MathConstants<double>::twoPi / rate)));
    std::unique_ptr<juce::AudioFormatWriter> w(juce::WavAudioFormat().createWriterFor(new juce::FileOutputStream(file), rate, static_cast<unsigned>(channels), 24, {}, 0));
    w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    return file;
}

static void testSamples() {
    using namespace Params;
    Rig r;
    soloKit(r);
    const auto file = makeTone(0.5, 440.0, 44100.0, 2);
    check(MutadrumsAudioProcessor::canLoad(file) && r.p.loadSample(0, file) && r.p.isPlayingSample(0), "A stereo 44.1 kHz file loads");
    auto a = playPad(r, 0, 80);
    check(std::abs(risingZeros(a, 2400, 21600) - 440.0) < 3.0, "It plays at its own pitch at 48 kHz");
    check(a.getMagnitude(0, 2400, 19200) > 0.05f && a.getMagnitude(0, 24100, 14000) < 1.0e-4f, "It plays to its end and stops");
    r.set(vid(0, V::tune), 12.0f);
    a = playPad(r, 0, 80);
    check(std::abs(risingZeros(a, 1200, 10800) - 880.0) < 6.0, "Tune changes its pitch");
    r.set(vid(0, V::tune), 0.0f);
    r.set(vid(0, V::decay), 0.2f);
    a = playPad(r, 0, 80);
    check(a.getMagnitude(0, 9600, 4800) < 0.02f, "Decay shortens it");
    r.set(vid(0, V::decay), 1.0f);
    r.set(vid(0, V::chr), 0.5f);
    a = playPad(r, 0, 80);
    check(a.getMagnitude(0, 12000, 1000) > 0.05f && a.getMagnitude(0, 14000, 10000) < 1.0e-4f, "Start skips into it");

    // Project, preset, and back to the engine
    juce::MemoryBlock state;
    r.p.getStateInformation(state);
    Rig s;
    s.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(s.p.isPlayingSample(0) && s.p.getSampleName(0) == file.getFileNameWithoutExtension(), "A project keeps the sample");
    playPad(s, 0, 80); // lets the master volume settle
    auto b = playPad(s, 0, 80);
    a = playPad(r, 0, 80);
    float diff = 0.0f;
    for (int i = 0; i < a.getNumSamples(); ++i) diff = std::max(diff, std::abs(a.getSample(0, i) - b.getSample(0, i)));
    check(diff < 1.0e-3f, "It sounds the same after reopening");
    auto& pm = r.p.getPresetManager();
    const auto preset = pm.deserializePreset(juce::JSON::parse(juce::JSON::toString(pm.serializePreset(r.p.captureState()))));
    Rig t;
    t.p.applyPreset(preset);
    check(t.p.isPlayingSample(0) && std::abs(t.get(vid(0, V::chr)) - 0.5f) < 0.01f, "A preset keeps the sample");
    t.p.loadPreset(1);
    check(!t.p.isPlayingSample(0) && t.p.getSampleName(0).isEmpty(), "Another preset removes it");

    r.p.getUndoManager().clearUndoHistory();
    const auto other = makeTone(0.2, 300.0, 48000.0, 1);
    r.p.loadSample(0, other);
    r.p.getUndoManager().undo();
    check(r.p.getSampleName(0) == file.getFileNameWithoutExtension(), "Loading a sample can be undone");
    check(!r.p.loadSample(0, juce::File::getSpecialLocation(juce::File::tempDirectory)), "Something that isn't audio is refused");
    file.deleteFile();
    other.deleteFile();
}

static void testFlam() {
    using namespace Params;
    Rig r;
    soloKit(r);
    const auto file = makeTone(0.01, 1000.0, 48000.0, 1);
    r.p.loadSample(0, file);
    file.deleteFile();
    r.set(vid(0, V::flam), 30.0f);
    const auto before = r.hits(0);
    const auto a = playPad(r, 0, 10);
    const float grace = a.getMagnitude(0, 0, 480), gap = a.getMagnitude(0, 700, 700), main = a.getMagnitude(0, 1440, 480);
    check(grace > 0.03f && gap < 1.0e-3f && main > 2.0f * grace, "A flam plays a soft stroke, then the hit 30 ms later");
    check(r.hits(0) == before + 1, "It counts as one hit");
}

static void testMaster() {
    using namespace Params;
    // Ducking: a long tone on channel 2, pushed down by a muted channel 1
    Rig r;
    soloKit(r);
    r.set(vid(0, V::solo), 0.0f);
    r.set(vid(0, V::mute), 1.0f);
    r.set(vid(1, V::level), 0.0f);
    r.set(vid(1, V::pan), 0.0f);
    for (auto* s : { V::eqOn, V::drvOn, V::cmpOn }) r.set(vid(1, s), 0.0f);
    const auto file = makeTone(3.0, 1000.0, 48000.0, 1);
    r.p.loadSample(1, file);
    file.deleteFile();
    r.set(ID::duck, 1.0f);
    r.set(ID::duckRelease, 200.0f);
    playPad(r, 1, 20);
    const auto a = playPad(r, 0, 60);
    const float before = 0.5f * 0.65f, low = a.getMagnitude(0, 960, 480), later = a.getMagnitude(0, 24000, 480);
    check(low < 0.35f * later && later > 0.6f * before, "A hit on the Duck By channel pushes the others down and lets them come back");

    r.set(ID::duck, 0.0f);
    const auto clean = playPad(r, 1, 40);
    r.set(ID::busGlue, 1.0f);
    playPad(r, 1, 40);
    check(r.p.getMasterGR() > 3.0f, "Glue compresses");
    r.set(ID::busGlue, 0.0f);
    r.set(ID::busDrive, 1.0f);
    playPad(r, 1, 20);
    const auto driven = playPad(r, 1, 40);
    const auto rms = [](const juce::AudioBuffer<float>& b) { return b.getRMSLevel(0, 9600, 4800) / b.getMagnitude(0, 9600, 4800); };
    check(rms(driven) > rms(clean) * 1.08f, "Drive flattens the peaks");
    r.set(ID::busDrive, 0.0f);
    playPad(r, 1, 40);
    const auto again = playPad(r, 1, 40);
    check(std::abs(again.getRMSLevel(0, 9600, 4800) - clean.getRMSLevel(0, 9600, 4800)) < 1.0e-3f, "At zero the master section changes nothing");
}

static void testMorph() {
    using namespace Params;
    Rig r;
    soloKit(r);
    const auto file = makeTone(1.0, 440.0, 48000.0, 1);
    r.p.loadSample(0, file);
    file.deleteFile();
    r.set(vid(0, V::tune), 12.0f);
    r.p.captureMorphTarget();
    r.set(vid(0, V::tune), 0.0f);
    const auto pitch = [&] { return risingZeros(playPad(r, 0, 60), 4800, 19200); };
    r.set(ID::morph, 0.0f);
    check(std::abs(pitch() - 440.0) < 5.0, "Morph at 0%: the knobs");
    r.set(ID::morph, 1.0f);
    check(std::abs(pitch() - 880.0) < 8.0, "Morph at 100%: the target");
    r.set(ID::morph, 0.5f);
    check(std::abs(pitch() - 622.0) < 8.0, "Halfway: in between");
    check(std::abs(r.get(vid(0, V::tune))) < 0.01f, "The knobs don't move");

    juce::MemoryBlock state;
    r.p.getStateInformation(state);
    Rig s;
    s.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(s.p.hasMorphTarget() && s.p.getMorphTarget() == r.p.getMorphTarget(), "A project keeps the target");
    r.set(ID::morph, 0.0f);
    r.p.swapMorphTarget();
    check(std::abs(r.get(vid(0, V::tune)) - 12.0f) < 0.02f && std::abs(pitch() - 880.0) < 8.0, "Swap exchanges knobs and target");
    r.p.clearMorphTarget();
    check(!r.p.hasMorphTarget(), "Clear forgets it");
    r.p.getUndoManager().undo();
    check(r.p.hasMorphTarget(), "Undo brings it back");
}

// Voices, channels and effects stop working once they have rung out: the next hit must sound as it did
static void testRest() {
    Rig r;
    r.host.playing = false;
    const auto hit = [&r] {
        float peak = 0.0f, tail = 0.0f;
        for (int i = 0; i < 100; ++i) {
            juce::MidiBuffer midi;
            if (i == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 36, 1.0f), 0);
            r.p.processBlock(r.buffer, midi);
            (i < 20 ? peak : tail) = std::max(i < 20 ? peak : tail, r.buffer.getMagnitude(0, Rig::kBlock));
        }
        return std::pair { peak, tail };
    };
    const auto first = hit();
    r.play(60.0); // half a minute of nothing
    check(r.buffer.getMagnitude(0, Rig::kBlock) == 0.0f, "Nothing sounds after half a minute");
    const auto second = hit();
    check(first.first > 0.05f && std::abs(second.first / first.first - 1.0f) < 0.1f, "A hit after a long rest is as loud as the first");
    check(second.second > 0.0f && std::abs(second.second / first.second - 1.0f) < 0.3f, "and rings the same");
}

static void testOldProject() {
    Rig r;
    juce::MemoryBlock state;
    r.p.getStateInformation(state);
    auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    auto newer = Params::newerIds();
    newer.add(ID::morph);
    for (const auto& id : newer) xml->removeChildElement(xml->getChildByAttribute("id", id), true);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);
    Rig s;
    s.set(ID::busGlue, 0.8f);
    s.set(Params::vid(2, Params::V::flam), 25.0f);
    s.p.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    check(s.get(ID::busGlue) < 0.001f && s.get(Params::vid(2, Params::V::flam)) < 0.001f, "An older project opens with the new controls off");
}

static void testTypedValues() {
    Rig r;
    int wrong = 0;
    for (auto* param : r.p.getParameters())
        for (const float at : { 0.0f, 0.21f, 0.5f, 0.83f, 1.0f }) {
            const auto text = param->getText(at, 64);
            const float back = param->getValueForText(text);
            if (param->getText(back, 64) != text && std::abs(back - at) > 0.012f) {
                if (++wrong < 5) std::cout << "  " << param->getName(64) << ": " << text << " became " << param->getText(back, 64) << std::endl;
            }
        }
    check(wrong == 0, "Every value can be typed the way it is shown");
    check(std::abs(r.p.getAPVTS().getParameter(ID::gridsChaos)->getValueForText("50%") - 0.5f) < 0.006f, "50% is half, not all");
}

static void testEditor() {
    Rig r;
    std::unique_ptr<juce::AudioProcessorEditor> e(r.p.createEditor());
    check(e->getWidth() == 1240, "The window opens at full size");
    e->setSize(1550, 1000);
    juce::MemoryBlock state;
    r.p.getStateInformation(state);
    e.reset();
    Rig s;
    s.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    e.reset(s.p.createEditor());
    check(e->getWidth() == 1550 && e->getHeight() == 1000, "The window keeps its size with the project");
    for (const float scale : { 0.75f, 1.0f, 2.0f }) {
        e->setSize(juce::roundToInt(1240 * scale), juce::roundToInt(800 * scale));
        const auto shot = e->createComponentSnapshot(e->getLocalBounds());
        check(shot.getWidth() == e->getWidth(), "The window draws");
    }
    e.reset(); // before its plugin, which is destroyed first here because it was made last
}

static void testPresetBrowser() {
    using PM = PresetManager;
    Rig r;
    auto& pm = r.p.getPresetManager();
    const auto save = [&](const char* name, const char* category) { auto d = r.p.captureState(); d.name = name; d.category = category; return pm.saveUserPreset(d); };
    const auto current = [&] { return pm.getCurrentPresetIndex(); };
    check(save("Test Kit", "Test Shelf") && pm.getIndicesForCategory(PM::kOwn).size() == 1 && pm.getIndicesForCategory(PM::kLastUsed).front() == current(), "Own presets have a group and are among the last used");
    pm.toggleFavourite(current());
    check(pm.renamePreset(current(), "Test Kit Two", "Other Shelf") && pm.isFavourite(current()) && pm.getIndicesForCategory("Test Shelf").empty()
              && pm.getIndicesForCategory("Other Shelf").size() == 1, "A renamed preset keeps its star");
    save("Test Kit", "Test Shelf");
    check(!pm.renamePreset(current(), "Test Kit Two", ""), "It can't take another preset's name");
    save("Test Kit", "Third Shelf");
    check(pm.getIndicesForCategory(PM::kOwn).size() == 2, "Saved again under another category, it's still one preset");
    juce::MemoryBlock project;
    r.p.loadPreset(current());
    r.p.getStateInformation(project);

    const auto category = pm.getAllPresets()[3].category;
    const auto inside = pm.getIndicesForCategory(category);
    pm.setGroup(category);
    r.p.loadPreset(inside.front());
    bool within = inside.size() > 1;
    for (size_t i = 1; i <= inside.size(); ++i) { r.p.loadPreset(pm.stepIndex(1)); within = within && current() == inside[i % inside.size()]; }
    within = within && pm.stepIndex(-1) == inside.back();
    for (int i = 0; i < 20; ++i) { const int next = pm.randomIndex(); within = within && next != current() && pm.getAllPresets()[static_cast<size_t>(next)].category == category; r.p.loadPreset(next); }
    check(within, "The arrows and Random stay within the group");

    // The first of the two goes: a project still finds the second one, by its name
    for (int i = 0; i < static_cast<int>(pm.getAllPresets().size()); ++i)
        if (pm.getAllPresets()[static_cast<size_t>(i)].name == "Test Kit Two") { check(pm.deletePreset(i), "A preset of your own can be deleted"); break; }
    Rig s;
    s.p.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
    check(s.p.getPresetManager().getCurrentPreset().name == "Test Kit", "A project finds its preset by name");
    check(pm.deletePreset(pm.getIndicesForCategory(PM::kOwn).front()) && pm.getIndicesForCategory(PM::kOwn).empty() && pm.getIndicesForCategory(PM::kFavourites).empty(), "Deleted presets leave nothing behind");
}

int main() {
    const juce::ScopedJuceInitialiser_GUI init;
    testPatternText();
    testLockedTiming();
    testCapture();
    testSwingCapture();
    testFill();
    testSamples();
    testFlam();
    testMaster();
    testMorph();
    testRest();
    testOldProject();
    testTypedValues();
    testEditor();
    testPresetBrowser();
    check(testUndoStraightAfterChange<MutadrumsAudioProcessor>() == 0, "Undo takes back the change just made");
    std::cout << passed << " passed, " << failed << " failed" << std::endl;
    return failed == 0 ? 0 : 1;
}
