/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* VORSPIEL as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h), the
 * parameters of both parts and the global ones for the host (automation, saved with the project), the factory programs
 * and the player's own as the host's programs (a program loads into the part the panel edits), MIDI in (notes,
 * velocity, aftertouch, bend, mod wheel, sustain, MPE), the plugin's own MIDI learn. */
#pragma once
#include <array>
#include <atomic>
#include <vector>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Presets.h"
#include "SwtdMidiLearn.h"

class VorspielProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;                /* (the editor's drawn parts, freed with the last window) */
    swtd::MidiLearn midiLearn;
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }

    VorspielProcessor();
    ~VorspielProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VORSPIEL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 24.0; }

    /* the host sees a fixed number of program slots (VST3 hosts size the list once) */
    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return vs::NFACTORY + (int)userPrograms.size(); }
    int getCurrentProgram() override { return program[editPart()]; }
    int partProgram(int part) const { return program[part & 1]; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int part, int p) const { return params[part & 1][p]; }
    juce::RangedAudioParameter *gparam(int g) const { return gparams[g]; }
    int value(int part, int p) const;
    void setValue(int part, int p, int v);
    int gvalue(int g) const;
    void setGlobal(int g, int v);
    int editPart() const { return gvalue(vs::G_EDIT) & 1; }

    /* the panel's commands to the engine (any thread; done at the next block) */
    enum Cmd { C_PANIC };
    void command(Cmd c, int v = 0);

    /* what the engine shows */
    std::atomic<float> meter{0.0f}, reduction{0.0f}, hostBpm{0.0f};   /* (hostBpm 0: no host tempo, TEMPO counts) */
    std::atomic<float> scope[vs::NSCOPE] = {};   /* (the last of the sound, for the display) */
    std::atomic<int> scopeW{0};
    std::atomic<float> wheelNow[2] = {};         /* (pitch -1..1, mod 0..1: as last heard, from the keyboard or the panel) */
    void wheel(bool mod, float v)                /* the panel's own wheels, played like a keyboard's */
    {
        auto m = mod ? juce::MidiMessage::controllerEvent(1, 1, juce::jlimit(0, 127, (int)std::lround(v * 127.0f)))
                     : juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, 8192 + (int)std::lround(v * 8191.0f)));
        m.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
        uiMidi.addMessageToQueue(m);
    }
    juce::MidiKeyboardState keyboardState;
    juce::MidiMessageCollector uiMidi;
    std::atomic<float> uiScale{0.9f};
    std::atomic<bool> uiScaleSet{false};
    std::atomic<bool> mpeOn{false};

    /* the programs: names; the player's own in Documents/swtdr34mz/VORSPIEL */
    juce::String programName(int part) const;
    void setProgramName(int part, const juce::String &);
    vs::Program currentProgram(int part) const;
    std::vector<vs::Program> userPrograms;
    std::vector<juce::String> userCategories;
    std::vector<juce::File> userFiles;
    static juce::File programFolder();
    void loadUserPrograms();
    int writeProgram(int part, const juce::String &name);   /* the part as it is, saved: its program number */
    bool edited(int part) const;

private:
    vs::Engine engine;
    juce::RangedAudioParameter *params[2][vs::NPARAM] = {};
    juce::RangedAudioParameter *gparams[vs::NGLOBAL] = {};
    int16_t sent[2][vs::NPARAM] = {};
    int sentG[vs::NGLOBAL] = {};
    bool sentAny = false;
    int program[2] = {0, 0};
    bool held[128] = {};
    int nHeld = 0;
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};
    mutable juce::SpinLock progLock;
    vs::Program live[2];                         /* (names) */
    struct Command { int c, v; };
    juce::AbstractFifo fifo{64};
    std::array<Command, 64> cmds;

    void handleMidi(const juce::MidiMessage &m);
    void clearHeld();
    void applyProgram(int part, const vs::Program &p);
    void applyLayer(const vs::Program &p);    /* a program loaded into MAIN: its SUB timbre, type, split and balance with it */
    bool bFromLayer = false;                    /* B came with A's layer/split program (compare edits with layerB) */
    vs::Program layerB;
    const vs::Program &storedProgram(int index) const;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static void programToXml(const vs::Program &p, juce::XmlElement &x);
    static bool programFromXml(const juce::XmlElement &x, vs::Program &p);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VorspielProcessor)
};
