#include "SamplerEngine.h"

#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/vst/vstparameters.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/base/ibstream.h"
#include "base/source/fstreamer.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace Kortex;

static const FUID kKortexProcessorUID(0x4B4F5254, 0x45584E4D, 0x36585354, 0x00010100);
static constexpr int32 kStateMagic = 0x4B525432; // "KRT2"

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

        addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo);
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

        return kResultTrue;
    }

    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* inputs, int32 numIns,
                                          SpeakerArrangement* outputs, int32 numOuts) SMTG_OVERRIDE {
        if (numIns == 0 && numOuts == 1 && outputs[0] == SpeakerArr::kStereo) {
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
            case kCtrlAllSoundOff:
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

        if (data.numSamples <= 0 || data.numOutputs <= 0 || data.outputs[0].numChannels < 2) {
            return kResultTrue;
        }

        float* outL = data.outputs[0].channelBuffers32[0];
        float* outR = data.outputs[0].channelBuffers32[1];
        if (outL && outR) {
            engine.processBlock(outL, outR, data.numSamples);
            data.outputs[0].silenceFlags = 0;
        }

        return kResultTrue;
    }

    tresult PLUGIN_API getState(IBStream* state) SMTG_OVERRIDE {
        if (!state) return kResultFalse;
        IBStreamer streamer(state, kLittleEndian);
        streamer.writeInt32(kStateMagic);
        streamer.writeInt32(static_cast<int32>(kParamCount));
        for (uint32_t i = 0; i < kParamCount; ++i) {
            streamer.writeFloat(engine.getParameter(i));
        }

        auto files = engine.getLoadedFileList();
        streamer.writeInt32(static_cast<int32>(files.size()));
        for (const auto& item : files) {
            streamer.writeInt32(static_cast<int32>(item.second));
            int32 len = static_cast<int32>(item.first.size());
            streamer.writeInt32(len);
            if (len > 0) {
                int32 written = 0;
                state->write(const_cast<char*>(item.first.data()), len, &written);
            }
        }
        return kResultTrue;
    }

    tresult PLUGIN_API setState(IBStream* state) SMTG_OVERRIDE {
        if (!state) return kResultFalse;
        IBStreamer streamer(state, kLittleEndian);
        int32 magic = 0;
        if (!streamer.readInt32(magic) || magic != kStateMagic) return kResultFalse;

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

        int32 fileCount = 0;
        if (streamer.readInt32(fileCount) && fileCount > 0 && fileCount < 4096) {
            std::vector<std::pair<std::string, int>> toLoad;
            for (int32 i = 0; i < fileCount; ++i) {
                int32 art = 0, len = 0;
                if (!streamer.readInt32(art) || !streamer.readInt32(len)) break;
                if (len > 0 && len < 4096) {
                    std::string p(static_cast<size_t>(len), '\0');
                    int32 numRead = 0;
                    if (state->read(&p[0], len, &numRead) == kResultTrue && numRead == len) {
                        toLoad.emplace_back(std::move(p), art);
                    }
                }
            }
            if (!toLoad.empty()) {
                engine.clearAllZones();
                for (int art = 0; art < kNumArticulations; ++art) {
                    std::vector<std::string> artFiles;
                    for (const auto& item : toLoad) {
                        if (item.second == art) artFiles.push_back(item.first);
                    }
                    if (!artFiles.empty()) {
                        engine.loadFilesSync(artFiles, art, false);
                    }
                }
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

END_FACTORY_DEF
