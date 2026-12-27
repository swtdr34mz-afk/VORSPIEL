/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
#include "PluginProcessor.h"
#include "SwtdFolder.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include "SwtdWelcome.h"

using namespace vs;

namespace
{
juce::String pid(int part, int p) { return part == 0 ? juce::String(PARAMS[p].id) : "S_" + juce::String(PARAMS[p].id); }
}

juce::AudioProcessorValueTreeState::ParameterLayout VorspielProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int part = 0; part < 2; part++)
        for (int p = 0; p < NPARAM; p++) {
            const ParamDef &d = PARAMS[p];
            layout.add(std::make_unique<juce::AudioParameterInt>(
                juce::ParameterID{pid(part, p), 1}, (part ? "Sub " : "") + juce::String(d.name), d.lo, d.hi, d.def,
                juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                    char t[32];
                    valueText(PARAMS[p], v, t, sizeof t);
                    return juce::String(t);
                })));
        }
    for (int g = 0; g < NGLOBAL; g++) {
        const ParamDef &d = GLOBALS[g];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([g](int v, int) {
                char t[32];
                valueText(GLOBALS[g], v, t, sizeof t);
                return juce::String(t);
            })));
    }
    /* VOICE LIMIT (not part of a sound: kept with the project; at the end of the list, so older projects and automation stay) */
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{ "voice_limit", 1 }, "Voice Limit", 1, MAXV, MAXV,
                                                         juce::AudioParameterIntAttributes().withStringFromValueFunction(
                                                             [](int v, int) { return v >= MAXV ? juce::String("Off") : juce::String(v); })));
    return layout;
}

VorspielProcessor::VorspielProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "VORSPIEL", createLayout())
{
    makeFactory();
    for (int part = 0; part < 2; part++)
        for (int p = 0; p < NPARAM; p++)
            params[part][p] = apvts.getParameter(pid(part, p));
    for (int g = 0; g < NGLOBAL; g++)
        gparams[g] = apvts.getParameter(GLOBALS[g].id);
    welcome::firstRun("VORSPIEL", false);   /* (a new plugin: everyone gets the welcome card once) */
    loadUserPrograms();
    for (int part = 0; part < 2; part++)
        applyProgram(part, FACTORY[part == 0 ? 0 : 2]);   /* (MAIN: INIT, SUB: the pad - SUB ON is heard right away) */
    program[0] = 0;
    program[1] = 2;
}

int VorspielProcessor::value(int part, int p) const
{
    auto *q = params[part & 1][p];
    return (int)std::lround(q->convertFrom0to1(q->getValue()));
}
void VorspielProcessor::setValue(int part, int p, int v)
{
    auto *q = params[part & 1][p];
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}
int VorspielProcessor::gvalue(int g) const
{
    auto *q = gparams[g];
    return (int)std::lround(q->convertFrom0to1(q->getValue()));
}
void VorspielProcessor::setGlobal(int g, int v)
{
    auto *q = gparams[g];
    v = juce::jlimit(GLOBALS[g].lo, GLOBALS[g].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}

void VorspielProcessor::command(Cmd c, int v)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, v};
    fifo.finishedWrite(n1);
}

/* ---------------------------------------------------------------- programs --- */
const Program &VorspielProcessor::storedProgram(int index) const
{
    if (index >= NFACTORY && index - NFACTORY < (int)userPrograms.size())
        return userPrograms[(size_t)(index - NFACTORY)];
    return FACTORY[juce::jlimit(0, NFACTORY - 1, index)];
}

void VorspielProcessor::applyProgram(int part, const Program &p)
{
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        live[part & 1] = p;
    }
    for (int i = 0; i < NPARAM; i++)
        setValue(part, i, p.p[i]);
}

void VorspielProcessor::applyLayer(const Program &p)
{
    setGlobal(G_SUB, p.sub);
    if (!p.sub)
        return;
    setGlobal(G_TYPE, p.type);
    setGlobal(G_SPLIT, p.split);
    setGlobal(G_BALANCE, p.balance);
    programInit(layerB);
    std::memcpy(layerB.name, p.bName, sizeof layerB.name);
    std::memcpy(layerB.p, p.b, sizeof layerB.p);
    applyProgram(1, layerB);
    bFromLayer = true;
}

void VorspielProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())
        return;
    int part = editPart();
    program[part] = index;
    applyProgram(part, storedProgram(index));
    if (part == 0)
        applyLayer(storedProgram(index));
    else
        bFromLayer = false;
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String VorspielProcessor::getProgramName(int index)
{
    if (index < 0 || index >= programCount())
        return {};
    return juce::String(storedProgram(index).name);
}

juce::String VorspielProcessor::programName(int part) const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live[part & 1].name);
}
void VorspielProcessor::setProgramName(int part, const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live[part & 1].name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}

Program VorspielProcessor::currentProgram(int part) const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live[part & 1];
    }
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)value(part, i);
    p.sub = 0;
    if (part == 0 && gvalue(G_SUB)) {            /* MAIN carries the SUB timbre with it */
        p.sub = 1;
        p.type = (int8_t)gvalue(G_TYPE);
        p.split = (int8_t)gvalue(G_SPLIT);
        p.balance = (int16_t)gvalue(G_BALANCE);
        juce::SpinLock::ScopedLockType lock(progLock);
        std::memcpy(p.bName, live[1].name, sizeof p.bName);
        for (int i = 0; i < NPARAM; i++)
            p.b[i] = (int16_t)value(1, i);
    }
    return p;
}

bool VorspielProcessor::edited(int part) const
{
    const Program &s = (part & 1) && bFromLayer ? layerB : storedProgram(program[part & 1]);
    if (!(part & 1)) {                           /* MAIN: its SUB timbre's settings count too */
        const int on = gvalue(G_SUB);
        if (on != s.sub || (on && (gvalue(G_TYPE) != s.type || gvalue(G_SPLIT) != s.split || gvalue(G_BALANCE) != s.balance)))
            return true;
    }
    for (int i = 0; i < NPARAM; i++)
        if (value(part, i) != s.p[i])
            return true;
    return false;
}

juce::File VorspielProcessor::programFolder() { return swtd::folder::of("VORSPIEL").getChildFile("Programs"); }

void VorspielProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, p.p[i]);
    x.setAttribute("sub", p.sub);
    if (p.sub) {                                 /* the SUB timbre inside */
        x.setAttribute("type", p.type);
        x.setAttribute("split", p.split);
        x.setAttribute("balance", p.balance);
        auto *bx = x.createNewChildElement("SUB");
        bx->setAttribute("name", juce::String(p.bName));
        for (int i = 0; i < NPARAM; i++)
            bx->setAttribute(PARAMS[i].id, p.b[i]);
    }
}

bool VorspielProcessor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int i = 0; i < NPARAM; i++)   /* (a parameter the file lacks keeps the basic program's value) */
        p.p[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, x.getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    auto *bx = x.getChildByName("SUB");
    if (x.getIntAttribute("sub") != 0 && bx != nullptr) {
        p.sub = 1;
        p.type = (int8_t)juce::jlimit(0, 2, x.getIntAttribute("type"));
        p.split = (int8_t)juce::jlimit(24, 96, x.getIntAttribute("split", 60));
        p.balance = (int16_t)juce::jlimit(0, 127, x.getIntAttribute("balance", 64));
        std::snprintf(p.bName, NAME_LEN, "%s", bx->getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
        for (int i = 0; i < NPARAM; i++)
            p.b[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, bx->getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    }
    return true;
}

void VorspielProcessor::loadUserPrograms()
{
    userPrograms.clear();
    userCategories.clear();
    userFiles.clear();
    for (auto &e : swtd::presets::scan(programFolder(), "*.vorspiel")) {
        if (auto x = juce::XmlDocument::parse(e.file)) {
            Program p;
            if (programFromXml(*x, p)) {
                userPrograms.push_back(p);
                userCategories.push_back(e.category);
                userFiles.push_back(e.file);
            }
        }
    }
}

int VorspielProcessor::writeProgram(int part, const juce::String &name)
{
    Program p = currentProgram(part);
    std::snprintf(p.name, NAME_LEN, "%s", name.substring(0, NAME_LEN - 1).toRawUTF8());
    auto dir = programFolder();
    dir.createDirectory();
    juce::XmlElement x("VORSPIELPROGRAM");
    programToXml(p, x);
    auto f = dir.getChildFile(juce::File::createLegalFileName(name.isEmpty() ? "Program" : name) + ".vorspiel");
    if (!x.writeTo(f))
        return -1;
    setProgramName(part, name);
    loadUserPrograms();
    for (size_t i = 0; i < userFiles.size(); i++)
        if (userFiles[i] == f) {
            program[part & 1] = NFACTORY + (int)i;
            break;
        }
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
    return program[part & 1];
}

/* ------------------------------------------------------------------- audio --- */
bool VorspielProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void VorspielProcessor::prepareToPlay(double sampleRate, int)
{
    engine.prepare(sampleRate);
    sentAny = false;
    clearHeld();
}

void VorspielProcessor::clearHeld()
{
    for (bool &h : held)
        h = false;
    nHeld = 0;
    for (int &c : mpeHeld)
        c = 0;
}

void VorspielProcessor::handleMidi(const juce::MidiMessage &m)
{
    if (midiLearn.handle(m, *this, mpeOn && m.getChannel() >= 2))
        return;
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message, or notes held on two member channels at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    const bool member = mpeOn.load() && ch >= 2;
    engine.setMpe(mpeOn.load());
    if (m.isNoteOn()) {
        int n = m.getNoteNumber();
        if (!held[n]) { held[n] = true; nHeld++; }
        engine.noteChannel(ch);
        engine.noteOn(n, m.getFloatVelocity());
        engine.noteChannel(0);
    } else if (m.isNoteOff()) {
        int n = m.getNoteNumber();
        if (held[n]) { held[n] = false; nHeld--; }
        engine.noteOff(n);
    } else if (m.isPitchWheel()) {
        float v = (float)(m.getPitchWheelValue() - 8192) / 8192.0f;
        if (member) engine.mpeBend(ch, v); else engine.bend(v);
    } else if (m.isChannelPressure()) {
        float v = (float)m.getChannelPressureValue() / 127.0f;
        if (member) engine.mpePressure(ch, v); else engine.pressure(v);
    } else if (m.isAftertouch())
        engine.pressure((float)m.getAfterTouchValue() / 127.0f);
    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
        engine.sustain(m.isSustainPedalOn());
    else if (m.isController()) {
        int cc = m.getControllerNumber();
        float v = (float)m.getControllerValue() / 127.0f;
        if (cc == 74 && member) { engine.mpeSlide(ch, v); return; }
        switch (cc) {
        case 1: engine.modWheel(v); break;
        case 120: engine.panic(); clearHeld(); break;
        case 123: engine.allOff(); clearHeld(); break;
        case 121: engine.bend(0.0f); engine.modWheel(0.0f); engine.pressure(0.0f); engine.sustain(false); break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
        engine.allOff();
        clearHeld();
    }
}

void VorspielProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    /* the parameters into the engine (only what changed) */
    for (int g = 0; g < NGLOBAL; g++) {
        int v = gvalue(g);
        if (!sentAny || v != sentG[g]) {
            engine.setGlobal(g, v);
            sentG[g] = v;
        }
    }
    for (int part = 0; part < 2; part++)
        for (int p = 0; p < NPARAM; p++) {
            int v = value(part, p);
            if (!sentAny || v != sent[part][p]) {
                engine.setParam(part, p, v);
                sent[part][p] = (int16_t)v;
            }
        }
    sentAny = true;
    /* the panel's commands */
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            if (c.c == C_PANIC) {
                engine.panic();
                clearHeld();
            }
        };
        for (int i = 0; i < n1; i++) run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++) run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }
    {   /* the clock: the host's, else the TEMPO knob */
        double bpm = 0.0, ppq = 0.0;
        bool runs = false;
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition()) {
                if (auto b = pos->getBpm()) bpm = *b;
                if (auto q = pos->getPpqPosition()) {
                    ppq = *q;
                    runs = pos->getIsPlaying();
                }
            }
        if (wrapperType == wrapperType_Standalone)
            bpm = 0.0;
        hostBpm.store((float)bpm);
        engine.setVoiceLimit((int)std::lround(apvts.getRawParameterValue("voice_limit")->load()));
        engine.clock(bpm > 0.0 ? bpm : (double)gvalue(G_TEMPO), runs && bpm > 0.0, ppq);
    }
    buffer.clear();
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(1);
    int pos = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) {
            engine.render(L + pos, R + pos, at - pos);
            pos = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > pos)
        engine.render(L + pos, R + pos, n - pos);
    meter.store(engine.meter());
    reduction.store(engine.reduction());
    int w = 0;
    const float *sb = engine.scope(w);
    for (int i = 0; i < NSCOPE; i++)
        scope[i].store(sb[i], std::memory_order_relaxed);
    scopeW.store(w);
}

/* ------------------------------------------------------------------- state --- */
void VorspielProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    for (int part = 0; part < 2; part++) {
        juce::String pre = part ? "b_" : "a_";
        state.setProperty(pre + "name", programName(part), nullptr);
        state.setProperty(pre + "program", program[part], nullptr);
    }
    state.setProperty("bFromLayer", bFromLayer, nullptr);
    state.setProperty("uiScale", uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("mpe", mpeOn.load(), nullptr);
    midiLearn.save(state, *this);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void VorspielProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml(*xml);
    apvts.replaceState(state);
    for (int part = 0; part < 2; part++) {
        juce::String pre = part ? "b_" : "a_";
        juce::SpinLock::ScopedLockType lock(progLock);
        std::snprintf(live[part].name, NAME_LEN, "%s", state.getProperty(pre + "name", "Program").toString().substring(0, NAME_LEN - 1).toRawUTF8());
        program[part] = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty(pre + "program", part ? 2 : 1));
    }
    bFromLayer = (bool)state.getProperty("bFromLayer", false);
    if (bFromLayer) {                            /* B as it came with A's program: what it is now counts as unedited */
        juce::SpinLock::ScopedLockType lock(progLock);
        layerB = live[1];
        for (int i = 0; i < NPARAM; i++)
            layerB.p[i] = (int16_t)value(1, i);
    }
    if (state.hasProperty("uiScale")) {
        uiScale.store((float)state.getProperty("uiScale"));
        uiScaleSet.store((bool)state.getProperty("uiScaleSet", true));
    }
    mpeOn.store((bool)state.getProperty("mpe", false));
    midiLearn.load(state, *this);
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new VorspielProcessor(); }
