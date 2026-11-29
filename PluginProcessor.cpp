#include "SamplerEngine.h"

#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/vst/vstparameters.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/base/ibstream.h"
#include "base/source/fstreamer.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace Kortex;

static const FUID kKortexProcessorUID(0x4B4F5254, 0x45584E4D, 0x36585354, 0x00010100);
static constexpr int32 kStateMagicV2 = 0x4B525432; // "KRT2"
static constexpr int32 kStateMagicV3 = 0x4B525433; // "KRT3"

static inline void writeStringToStream(IBStream* state, IBStreamer& streamer, const std::string& s) {
    int32 len = static_cast<int32>(s.size());
    streamer.writeInt32(len);
    if (len > 0) {
        int32 written = 0;
        state->write(const_cast<char*>(s.data()), len, &written);
    }
}

static inline bool readStringFromStream(IBStream* state, IBStreamer& streamer, std::string& out) {
    int32 len = 0;
    if (!streamer.readInt32(len) || len < 0 || len > 8192) return false;
    out.assign(static_cast<size_t>(len), '\0');
    if (len > 0) {
        int32 numRead = 0;
        if (state->read(&out[0], len, &numRead) != kResultTrue || numRead != len) return false;
    }
    return true;
}

class KortexProcessor : public SingleComponentEffect, public IMidiMapping {
public:
    KortexProcessor() = default;
    ~KortexProcessor() SMTG_OVERRIDE = default;

    static FUnknown* createInstance(void*) {
        return static_cast<IAudioProcessor*>(new KortexProcessor());
    }

    OBJ_METHODS(KortexProcessor, SingleComponentEffect)
    DEFINE_INTERFACES
        DEF_INTERFACE(IMidiMapping)
    END_DEFINE_INTERFACES(SingleComponentEffect)
    REFCOUNT_METHODS(SingleComponentEffect)

    tresult PLUGIN_API initialize(FUnknown* context) SMTG_OVERRIDE {
        tresult res = SingleComponentEffect::initialize(context);
        if (res != kResultTrue) return res;

        // 8 Stereo Output Buses (St. 1 Main + St. 2..8 Multi-Out Aux)
        addAudioOutput(STR16("St. 1 (Main)"), SpeakerArr::kStereo, BusTypes::kMain, BusInfo::kDefaultActive);
        addAudioOutput(STR16("St. 2"),        SpeakerArr::kStereo, BusTypes::kAux,  BusInfo::kDefaultActive);
        addAudioOutput(STR16("St. 3"),        SpeakerArr::kStereo, BusTypes::kAux,  BusInfo::kDefaultActive);
        addAudioOutput(STR16("St. 4"),        SpeakerArr::kStereo, BusTypes::kAux,  BusInfo::kDefaultActive);
        addAudioOutput(STR16("St. 5"),        SpeakerArr::kStereo, BusTypes::kAux,  BusInfo::kDefaultActive);
        addAudioOutput(STR16("St. 6"),        SpeakerArr::kStereo, BusTypes::kAux,  BusInfo::kDefaultActive);
        addAudioOutput(STR16("St. 7"),        SpeakerArr::kStereo, BusTypes::kAux,  BusInfo::kDefaultActive);
        addAudioOutput(STR16("St. 8"),        SpeakerArr::kStereo, BusTypes::kAux,  BusInfo::kDefaultActive);
        addEventInput(STR16("MIDI In"), 1);

        parameters.addParameter(STR16("Dynamics"), STR16("%"), 0, 0.85, ParameterInfo::kCanAutomate, kParamDynamics);
        parameters.addParameter(STR16("Expression"), STR16("%"), 0, 1.00, ParameterInfo::kCanAutomate, kParamExpression);
        parameters.addParameter(STR16("Super Dial"), STR16("%"), 0, 0.50, ParameterInfo::kCanAutomate, kParamSuperDial);
        parameters.addParameter(STR16("Tightness"), STR16("ms"), 0, 0.00, ParameterInfo::kCanAutomate, kParamTightness);
        parameters.addParameter(STR16("Release"), STR16("ms"), 0, 0.30, ParameterInfo::kCanAutomate, kParamRelease);
        parameters.addParameter(STR16("Tune"), STR16("ct"), 0, 0.50, ParameterInfo::kCanAutomate, kParamTune);
        parameters.addParameter(STR16("Master Pan"), STR16(""), 0, 0.50, ParameterInfo::kCanAutomate, kParamMasterPan);
        parameters.addParameter(STR16("Master Vol"), STR16("dB"), 0, 0.75, ParameterInfo::kCanAutomate, kParamMasterVol);
        parameters.addParameter(STR16("Articulation"), STR16(""), kNumArticulations - 1, 0.0, ParameterInfo::kCanAutomate, kParamArticulation);

        parameters.addParameter(STR16("Eco Mode"), STR16(""), 1, 0.0, ParameterInfo::kCanAutomate, kParamEcoMode);
        parameters.addParameter(STR16("Purge"), STR16(""), 1, 0.0, ParameterInfo::kNoFlags, kParamPurge);
        parameters.addParameter(STR16("Panic"), STR16(""), 1, 0.0, ParameterInfo::kNoFlags, kParamPanic);
        parameters.addParameter(STR16("Fake RR"), STR16(""), 1, 1.0, ParameterInfo::kCanAutomate, kParamFakeRR);
        parameters.addParameter(STR16("Fake Velocity"), STR16(""), 1, 1.0, ParameterInfo::kCanAutomate, kParamFakeVel);
        parameters.addParameter(STR16("One-Shot"), STR16(""), 1, 0.0, ParameterInfo::kCanAutomate, kParamOneShot);
        parameters.addParameter(STR16("Cubic Interp"), STR16(""), 1, 1.0, ParameterInfo::kCanAutomate, kParamCubicInterp);

        parameters.addParameter(STR16("Mic C Close"), STR16(""), 0, 0.85, ParameterInfo::kCanAutomate, kParamMicC);
        parameters.addParameter(STR16("Mic T Tree"), STR16(""), 0, 0.70, ParameterInfo::kCanAutomate, kParamMicT);
        parameters.addParameter(STR16("Mic A Ambient"), STR16(""), 0, 0.45, ParameterInfo::kCanAutomate, kParamMicA);
        parameters.addParameter(STR16("Mic O Outrig"), STR16(""), 0, 0.35, ParameterInfo::kCanAutomate, kParamMicO);
        parameters.addParameter(STR16("Mic C On"), STR16(""), 1, 1.0, ParameterInfo::kCanAutomate, kParamMicCOn);
        parameters.addParameter(STR16("Mic T On"), STR16(""), 1, 1.0, ParameterInfo::kCanAutomate, kParamMicTOn);
        parameters.addParameter(STR16("Mic A On"), STR16(""), 1, 1.0, ParameterInfo::kCanAutomate, kParamMicAOn);
        parameters.addParameter(STR16("Mic O On"), STR16(""), 1, 0.0, ParameterInfo::kCanAutomate, kParamMicOOn);
        parameters.addParameter(STR16("Easy Mix"), STR16("%"), 0, 0.25, ParameterInfo::kCanAutomate, kParamEasyMix);

        parameters.addParameter(STR16("EQ On"), STR16(""), 1, 0.0, ParameterInfo::kCanAutomate, kParamEqOn);
        parameters.addParameter(STR16("EQ Low"), STR16("dB"), 0, 0.50, ParameterInfo::kCanAutomate, kParamEqLow);
        parameters.addParameter(STR16("EQ Mid"), STR16("dB"), 0, 0.50, ParameterInfo::kCanAutomate, kParamEqMid);
        parameters.addParameter(STR16("EQ Air"), STR16("dB"), 0, 0.50, ParameterInfo::kCanAutomate, kParamEqAir);

        parameters.addParameter(STR16("Width On"), STR16(""), 1, 0.0, ParameterInfo::kCanAutomate, kParamWidthOn);
        parameters.addParameter(STR16("Width Amt"), STR16("%"), 0, 0.35, ParameterInfo::kCanAutomate, kParamWidthAmt);
        parameters.addParameter(STR16("Bass Safe"), STR16("%"), 0, 0.75, ParameterInfo::kCanAutomate, kParamBassSafe);

        parameters.addParameter(STR16("Punch On"), STR16(""), 1, 0.0, ParameterInfo::kCanAutomate, kParamPunchOn);
        parameters.addParameter(STR16("Tape Drive"), STR16("%"), 0, 0.25, ParameterInfo::kCanAutomate, kParamTapeDrive);
        parameters.addParameter(STR16("Punch Amt"), STR16("%"), 0, 0.25, ParameterInfo::kCanAutomate, kParamPunchAmt);

        parameters.addParameter(STR16("Reverb On"), STR16(""), 1, 1.0, ParameterInfo::kCanAutomate, kParamReverbOn);
        parameters.addParameter(STR16("Reverb Size"), STR16("%"), 0, 0.55, ParameterInfo::kCanAutomate, kParamRevSize);
        parameters.addParameter(STR16("Reverb PreDelay"), STR16("%"), 0, 0.20, ParameterInfo::kCanAutomate, kParamRevPreDelay);
        parameters.addParameter(STR16("Reverb Damp"), STR16("%"), 0, 0.40, ParameterInfo::kCanAutomate, kParamRevDamp);
        parameters.addParameter(STR16("Reverb Mix"), STR16("%"), 0, 0.22, ParameterInfo::kCanAutomate, kParamRevMix);

        parameters.addParameter(STR16("Env Attack"), STR16("s"), 0, 0.03, ParameterInfo::kCanAutomate, kParamEnvAttack);
        parameters.addParameter(STR16("Env Hold"), STR16("s"), 0, 0.00, ParameterInfo::kCanAutomate, kParamEnvHold);
        parameters.addParameter(STR16("Env Decay"), STR16("s"), 0, 0.25, ParameterInfo::kCanAutomate, kParamEnvDecay);
        parameters.addParameter(STR16("Env Sustain"), STR16("%"), 0, 1.00, ParameterInfo::kCanAutomate, kParamEnvSustain);
        parameters.addParameter(STR16("Playback Mode"), STR16(""), 2, 0.0, ParameterInfo::kCanAutomate, kParamPlaybackMode);
        parameters.addParameter(STR16("Choke Group"), STR16(""), 4, 0.0, ParameterInfo::kCanAutomate, kParamChokeGroup);
        parameters.addParameter(STR16("Glide"), STR16("ms"), 0, 0.15, ParameterInfo::kCanAutomate, kParamGlideMs);
        parameters.addParameter(STR16("Fake RR Depth"), STR16("%"), 0, 0.65, ParameterInfo::kCanAutomate, kParamFakeRrDepth);
        parameters.addParameter(STR16("Vel Punch"), STR16("%"), 0, 0.55, ParameterInfo::kCanAutomate, kParamVelPunchAmt);

        // v1.2.0 parameters
        parameters.addParameter(STR16("Tone"), STR16("%"), 0, 0.50, ParameterInfo::kCanAutomate, kParamTone);
        parameters.addParameter(STR16("Multi-Out"), STR16(""), 1, 0.00, ParameterInfo::kCanAutomate, kParamMultiOutOn);
        parameters.addParameter(STR16("Vel Curve"), STR16("%"), 0, 0.50, ParameterInfo::kCanAutomate, kParamVelCurve);
        parameters.addParameter(STR16("Vel S-Curve"), STR16(""), 1, 0.00, ParameterInfo::kCanAutomate, kParamVelSCurve);
        parameters.addParameter(STR16("RR Mode"), STR16(""), 2, 0.50, ParameterInfo::kCanAutomate, kParamRrMode);
        parameters.addParameter(STR16("Ostinato Arp"), STR16(""), 1, 0.00, ParameterInfo::kCanAutomate, kParamArpOn);
        parameters.addParameter(STR16("Arp Rate"), STR16(""), 2, 0.50, ParameterInfo::kCanAutomate, kParamArpRate);
        parameters.addParameter(STR16("Arp Swing"), STR16("%"), 0, 0.00, ParameterInfo::kCanAutomate, kParamArpSwing);
        parameters.addParameter(STR16("Arp Oct"), STR16(""), 1, 0.00, ParameterInfo::kCanAutomate, kParamArpOct);
        parameters.addParameter(STR16("Arp Scale"), STR16(""), 3, 0.00, ParameterInfo::kCanAutomate, kParamArpScale);
        parameters.addParameter(STR16("Poly Limit"), STR16(""), 3, 1.00, ParameterInfo::kCanAutomate, kParamPolyLimit);

        return kResultTrue;
    }

    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* inputs, int32 numIns,
                                          SpeakerArrangement* outputs, int32 numOuts) SMTG_OVERRIDE {
        if (numIns == 0 && numOuts >= 1 && numOuts <= kMaxOutputBuses) {
            for (int32 i = 0; i < numOuts; ++i) {
                if (outputs[i] != SpeakerArr::kStereo) return kResultFalse;
            }
            return SingleComponentEffect::setBusArrangements(inputs, numIns, outputs, numOuts);
        }
        return kResultFalse;
    }

    tresult PLUGIN_API setupProcessing(ProcessSetup& setup) SMTG_OVERRIDE {
        engine.prepare(setup.sampleRate);
        return SingleComponentEffect::setupProcessing(setup);
    }

    tresult PLUGIN_API setActive(TBool state) SMTG_OVERRIDE {
        if (!state) engine.panicAllVoices();
        return SingleComponentEffect::setActive(state);
    }

    tresult PLUGIN_API setParamNormalized(ParamID tag, ParamValue value) SMTG_OVERRIDE {
        engine.setParameter(tag, static_cast<float>(value));
        return SingleComponentEffect::setParamNormalized(tag, value);
    }

    tresult PLUGIN_API getMidiControllerAssignment(int32 /*busIndex*/, int16 /*channel*/,
                                                   CtrlNumber midiControllerNumber,
                                                   ParamID& id) SMTG_OVERRIDE {
        switch (midiControllerNumber) {
            case kCtrlModWheel:   id = kParamDynamics;   return kResultTrue;
            case kCtrlExpression: id = kParamExpression; return kResultTrue;
            case kCtrlVolume:     id = kParamMasterVol;  return kResultTrue;
            case kCtrlPan:        id = kParamMasterPan;  return kResultTrue;
            case kCtrlAllNotesOff:
                id = kParamPanic;
                return kResultTrue;
            default:
                return kResultFalse;
        }
    }

    tresult PLUGIN_API process(ProcessData& data) SMTG_OVERRIDE {
        engine.flushPendingPanic();

        if (data.inputParameterChanges) {
            int32 numParamsChanged = data.inputParameterChanges->getParameterCount();
            for (int32 i = 0; i < numParamsChanged; ++i) {
                if (IParamValueQueue* queue = data.inputParameterChanges->getParameterData(i)) {
                    ParamValue value = 0.0;
                    int32 sampleOffset = 0;
                    int32 numPoints = queue->getPointCount();
                    if (numPoints > 0 && queue->getPoint(numPoints - 1, sampleOffset, value) == kResultTrue) {
                        engine.setParameter(queue->getParameterId(), static_cast<float>(value));
                    }
                }
            }
        }

        if (data.inputEvents) {
            int32 numEvents = data.inputEvents->getEventCount();
            for (int32 i = 0; i < numEvents; ++i) {
                Event e{};
                if (data.inputEvents->getEvent(i, e) == kResultTrue) {
                    if (e.type == Event::kNoteOnEvent) {
                        if (e.noteOn.velocity > 0.0f) engine.noteOn(e.noteOn.pitch, e.noteOn.velocity);
                        else engine.noteOff(e.noteOn.pitch);
                    } else if (e.type == Event::kNoteOffEvent) {
                        engine.noteOff(e.noteOff.pitch);
                    }
                }
            }
        }

        if (data.numSamples <= 0 || data.numOutputs <= 0) {
            return kResultTrue;
        }

        double tempoBpm = 120.0;
        if (data.processContext && (data.processContext->state & ProcessContext::kTempoValid)) {
            tempoBpm = data.processContext->tempo;
        }

        float* outL[kMaxOutputBuses]{};
        float* outR[kMaxOutputBuses]{};
        int buses = std::min<int>(kMaxOutputBuses, data.numOutputs);
        for (int b = 0; b < buses; ++b) {
            if (data.outputs[b].numChannels >= 2 && data.outputs[b].channelBuffers32) {
                outL[b] = data.outputs[b].channelBuffers32[0];
                outR[b] = data.outputs[b].channelBuffers32[1];
                data.outputs[b].silenceFlags = 0;
            }
        }

        if (outL[0] && outR[0]) {
            engine.processBlockMulti(outL, outR, buses, data.numSamples, tempoBpm);
        }

        return kResultTrue;
    }

    tresult PLUGIN_API getState(IBStream* state) SMTG_OVERRIDE {
        if (!state) return kResultFalse;
        IBStreamer streamer(state, kLittleEndian);
        streamer.writeInt32(kStateMagicV3);
        streamer.writeInt32(static_cast<int32>(kParamCount));
        for (uint32_t i = 0; i < kParamCount; ++i) {
            streamer.writeFloat(engine.getParameter(i));
        }

        for (int a = 0; a < kNumArticulations; ++a) streamer.writeInt32(engine.getArtOutputBus(a));
        for (int m = 0; m < 4; ++m) {
            streamer.writeInt32(engine.getMicOutputBus(m));
            streamer.writeInt32(engine.getMicMute(m) ? 1 : 0);
            streamer.writeInt32(engine.getMicSolo(m) ? 1 : 0);
        }
        for (int s = 0; s < 16; ++s) streamer.writeFloat(engine.getArpStep(s));

        DesignLayoutState ds = engine.getDesignState();
        streamer.writeInt32(ds.templateId);
        writeStringToStream(state, streamer, ds.libraryTitle);
        writeStringToStream(state, streamer, ds.customSkinPath);
        streamer.writeFloat(ds.skinOpacity);
        for (int w = 0; w < 8; ++w) streamer.writeInt32(ds.widgetVisible[w] ? 1 : 0);
        for (int w = 0; w < 6; ++w) {
            streamer.writeFloat(ds.widgetDx[w]);
            streamer.writeFloat(ds.widgetDy[w]);
        }

        auto snap = engine.getZoneSnapshot();
        int32 zCount = snap ? static_cast<int32>(snap->zones.size()) : 0;
        streamer.writeInt32(zCount);
        if (snap) {
            for (const auto& z : snap->zones) {
                writeStringToStream(state, streamer, z->filePath);
                streamer.writeInt32(z->articulation);
                streamer.writeInt32(z->rootKey);
                streamer.writeInt32(z->lowKey);
                streamer.writeInt32(z->highKey);
                streamer.writeInt32(z->lowVel);
                streamer.writeInt32(z->highVel);
                streamer.writeInt32(z->rrIndex);
                streamer.writeInt32(z->chokeGroup);
                streamer.writeInt32(z->outputBus);
                streamer.writeFloat(z->gainDb);
                streamer.writeFloat(z->pan);
                streamer.writeFloat(z->tuneCents);
                streamer.writeInt32(z->reverse ? 1 : 0);
                streamer.writeInt32(z->phaseInvert ? 1 : 0);
                streamer.writeInt32(z->releaseTrigger ? 1 : 0);
                streamer.writeInt32(z->velXfade ? 1 : 0);
                streamer.writeInt32(z->loopMode);
                streamer.writeInt32(static_cast<int32>(z->startOffsetFrames));
                streamer.writeInt32(static_cast<int32>(z->startModFrames));
                streamer.writeInt32(static_cast<int32>(z->endOffsetFrames));
                streamer.writeInt32(static_cast<int32>(z->loopStart));
                streamer.writeInt32(static_cast<int32>(z->loopEnd));
            }
        }
        return kResultTrue;
    }

    tresult PLUGIN_API setState(IBStream* state) SMTG_OVERRIDE {
        if (!state) return kResultFalse;
        IBStreamer streamer(state, kLittleEndian);
        int32 magic = 0;
        if (!streamer.readInt32(magic)) return kResultFalse;
        if (magic != kStateMagicV2 && magic != kStateMagicV3) return kResultFalse;

        int32 pCount = 0;
        if (!streamer.readInt32(pCount)) return kResultFalse;
        for (int32 i = 0; i < pCount; ++i) {
            float val = 0.0f;
            if (streamer.readFloat(val) && i < static_cast<int32>(kParamCount)) {
                if (i != kParamPurge && i != kParamPanic) {
                    engine.setParameter(static_cast<uint32_t>(i), val);
                    SingleComponentEffect::setParamNormalized(static_cast<ParamID>(i), val);
                }
            }
        }

        if (magic == kStateMagicV2) {
            int32 fileCount = 0;
            if (streamer.readInt32(fileCount) && fileCount > 0 && fileCount < 4096) {
                std::vector<std::pair<std::string, int>> toLoad;
                for (int32 i = 0; i < fileCount; ++i) {
                    int32 art = 0;
                    std::string p;
                    if (!streamer.readInt32(art) || !readStringFromStream(state, streamer, p)) break;
                    if (!p.empty()) toLoad.emplace_back(std::move(p), art);
                }
                if (!toLoad.empty()) {
                    engine.clearAllZones();
                    for (int art = 0; art < kNumArticulations; ++art) {
                        std::vector<std::string> artFiles;
                        for (const auto& item : toLoad) {
                            if (item.second == art) artFiles.push_back(item.first);
                        }
                        if (!artFiles.empty()) engine.loadFilesSync(artFiles, art, false);
                    }
                }
            }
            return kResultTrue;
        }

        // V3 full state restore
        for (int a = 0; a < kNumArticulations; ++a) {
            int32 b = 0;
            if (streamer.readInt32(b)) engine.setArtOutputBus(a, b);
        }
        for (int m = 0; m < 4; ++m) {
            int32 b = 0, mu = 0, so = 0;
            if (streamer.readInt32(b)) engine.setMicOutputBus(m, b);
            if (streamer.readInt32(mu)) engine.setMicMute(m, mu != 0);
            if (streamer.readInt32(so)) engine.setMicSolo(m, so != 0);
        }
        for (int s = 0; s < 16; ++s) {
            float sv = 0.7f;
            if (streamer.readFloat(sv)) engine.setArpStep(s, sv);
        }

        DesignLayoutState ds;
        int32 tmpl = 0;
        if (streamer.readInt32(tmpl)) ds.templateId = std::max(0, std::min(2, tmpl));
        readStringFromStream(state, streamer, ds.libraryTitle);
        readStringFromStream(state, streamer, ds.customSkinPath);
        streamer.readFloat(ds.skinOpacity);
        for (int w = 0; w < 8; ++w) {
            int32 v = 1;
            if (streamer.readInt32(v)) ds.widgetVisible[w] = (v != 0);
        }
        for (int w = 0; w < 6; ++w) {
            streamer.readFloat(ds.widgetDx[w]);
            streamer.readFloat(ds.widgetDy[w]);
        }
        engine.setDesignState(ds);

        int32 zCount = 0;
        if (streamer.readInt32(zCount) && zCount > 0 && zCount < 4096) {
            std::vector<std::shared_ptr<SampleZone>> restored;
            for (int32 i = 0; i < zCount; ++i) {
                std::string fp;
                if (!readStringFromStream(state, streamer, fp)) break;
                int32 art = 0, rk = 60, lk = 0, hk = 127, lv = 1, hv = 127, rr = 1, ch = 0, ob = -1;
                float gd = 0.0f, pn = 0.0f, tc = 0.0f;
                int32 rv = 0, ph = 0, rt = 0, vx = 0, lm = 0, so = 0, sm = 0, eo = 0, ls = 0, le = 0;
                if (!streamer.readInt32(art) || !streamer.readInt32(rk) || !streamer.readInt32(lk) ||
                    !streamer.readInt32(hk)  || !streamer.readInt32(lv) || !streamer.readInt32(hv) ||
                    !streamer.readInt32(rr)  || !streamer.readInt32(ch) || !streamer.readInt32(ob) ||
                    !streamer.readFloat(gd)  || !streamer.readFloat(pn) || !streamer.readFloat(tc) ||
                    !streamer.readInt32(rv)  || !streamer.readInt32(ph) || !streamer.readInt32(rt) ||
                    !streamer.readInt32(vx)  || !streamer.readInt32(lm) || !streamer.readInt32(so) ||
                    !streamer.readInt32(sm)  || !streamer.readInt32(eo) || !streamer.readInt32(ls) ||
                    !streamer.readInt32(le)) {
                    break;
                }
                if (auto z = loadWavZone(fp, art)) {
                    z->articulation = art;
                    z->rootKey = rk; z->lowKey = lk; z->highKey = hk;
                    z->lowVel = lv; z->highVel = hv; z->rrIndex = rr;
                    z->chokeGroup = ch; z->outputBus = ob;
                    z->gainDb = gd; z->pan = pn; z->tuneCents = tc;
                    z->reverse = (rv != 0); z->phaseInvert = (ph != 0);
                    z->releaseTrigger = (rt != 0); z->velXfade = (vx != 0);
                    z->loopMode = lm; z->hasLoop = (lm != kLoopOff);
                    z->startOffsetFrames = static_cast<uint32_t>(std::max<int32>(0, so));
                    z->startModFrames = static_cast<uint32_t>(std::max<int32>(0, sm));
                    if (eo > 0 && static_cast<uint32_t>(eo) <= z->totalFrames) z->endOffsetFrames = static_cast<uint32_t>(eo);
                    z->loopStart = static_cast<uint32_t>(std::max<int32>(0, ls));
                    z->loopEnd = std::min(z->totalFrames - 1, static_cast<uint32_t>(std::max<int32>(0, le)));
                    restored.push_back(z);
                }
            }
            if (!restored.empty()) {
                engine.mutateZones([&](std::vector<std::shared_ptr<SampleZone>>& zs) {
                    zs = std::move(restored);
                }, "Restored DAW session zones.");
            }
        }
        return kResultTrue;
    }

    IPlugView* PLUGIN_API createView(FIDString name) SMTG_OVERRIDE {
        if (FIDStringsEqual(name, ViewType::kEditor)) {
            return createKortexEditor(this, &engine);
        }
        return nullptr;
    }

private:
    SamplerEngine engine;
};

BEGIN_FACTORY_DEF("Noise Mu6ix Studio",
                  "https://noisemu6ix.studio",
                  "mailto:studio@noisemu6ix.studio")

    DEF_CLASS2(INLINE_UID_FROM_FUID(kKortexProcessorUID),
               PClassInfo::kManyInstances,
               kVstAudioEffectClass,
               "Kortex",
               0,
               Vst::PlugType::kInstrumentSampler,
               KORTEX_VERSION_STR,
               kVstVersionString,
               KortexProcessor::createInstance)

END_FACTORY
