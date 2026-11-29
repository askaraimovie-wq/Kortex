#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#ifndef KORTEX_VERSION_STR
#define KORTEX_VERSION_STR "1.2.0"
#endif

namespace Steinberg {
class IPlugView;
namespace Vst {
class EditController;
}
}

namespace Kortex {

static constexpr double kPi = 3.14159265358979323846;
static constexpr int kMaxVoices = 64;
static constexpr int kEcoMaxVoices = 24;
static constexpr int kNumArticulations = 6;
static constexpr int kMaxOutputBuses = 8;
static constexpr uint32_t kPreloadFrames = 32768;     // ~64 KB mono / ~128 KB stereo in 16-bit
static constexpr uint32_t kLoopCacheFrames = 8192;    // Dedicated click-free loop wrap cache
static constexpr uint32_t kStreamChunkFrames = 8192;  // 8192 frames reduces Windows disk I/O overhead

enum LoopMode : int {
    kLoopOff = 0,
    kLoopForward = 1,
    kLoopPingPong = 2,
    kLoopUntilRelease = 3
};

enum ParamIDs : uint32_t {
    // Main Page Core Controls
    kParamDynamics = 0,     // CC1 ModWheel -> Dynamics + Fake Velocity/Timbre
    kParamExpression = 1,   // CC11 -> Instrument Expression (0-100%)
    kParamSuperDial = 2,    // Center Hero Dial (Blend / Macro / Expression)
    kParamTightness = 3,    // Sample Start Offset (0 - 120ms, 0% CPU)
    kParamRelease = 4,      // Release time (15ms - 4000ms)
    kParamTune = 5,         // Fine Tune (-100 to +100 cents, 0.5 = 0.00)
    kParamMasterPan = 6,    // Stereo Pan (0.5 = Center)
    kParamMasterVol = 7,    // 0 dB centered (0.75 = 0.0 dB, 1.0 = +6 dB)
    kParamArticulation = 8, // 0..5: Long, Short, Pizz, Col, C.Sord, Trem

    // Pro Engine Toggles
    kParamEcoMode = 9,      // 0 = Normal, 1 = Eco (24 voices + Fast Linear)
    kParamPurge = 10,       // Trigger: Purge unused articulations from RAM
    kParamPanic = 11,       // Trigger: Kill all active voices
    kParamFakeRR = 12,      // Pro Fake RR (Neighbor + EQ + Phase/Start)
    kParamFakeVel = 13,     // Pro Fake Velocity (Harmonics + Filter + Pitch Punch)
    kParamOneShot = 14,     // Universal One-Shot mode (Percussion / Foley)
    kParamCubicInterp = 15, // 4-Point Cubic Hermite Interpolation toggle

    // Mix Page: Stage Mic Mixer (C, T, A, O) + Easy Mix
    kParamMicC = 16,
    kParamMicT = 17,
    kParamMicA = 18,
    kParamMicO = 19,
    kParamMicCOn = 20,
    kParamMicTOn = 21,
    kParamMicAOn = 22,
    kParamMicOOn = 23,
    kParamEasyMix = 24,     // Close <-> Far link (0..1)

    // Mix Page: Studio FX Rack (Auto-Bypass when OFF / 0)
    kParamEqOn = 25,
    kParamEqLow = 26,       // 0.5 = 0 dB (-9..+9 dB)
    kParamEqMid = 27,       // 0.5 = 0 dB (-9..+9 dB)
    kParamEqAir = 28,       // 0.5 = 0 dB (-9..+9 dB)

    kParamWidthOn = 29,
    kParamWidthAmt = 30,    // Stereo Width (0..1)
    kParamBassSafe = 31,    // Bass-Safe mono anchor (0..1)

    kParamPunchOn = 32,
    kParamTapeDrive = 33,   // Analog Tape Warmth (0..1)
    kParamPunchAmt = 34,    // Transient / Velocity Punch (0..1)

    kParamReverbOn = 35,
    kParamRevSize = 36,     // Scoring Stage Size (0..1)
    kParamRevPreDelay = 37, // Pre-delay (0..1)
    kParamRevDamp = 38,     // High-freq damping (0..1)
    kParamRevMix = 39,      // Wet mix (0..1)

    // Edit Page: Envelope, Playback & Pro Fake Engine Tuning
    kParamEnvAttack = 40,   // Attack (1ms..1500ms)
    kParamEnvHold = 41,     // Hold (0ms..500ms)
    kParamEnvDecay = 42,    // Decay (5ms..2000ms)
    kParamEnvSustain = 43,  // Sustain level (0..1)
    kParamPlaybackMode = 44,// 0 = DFD Loop, 1 = One-Shot, 2 = Legato Glide
    kParamChokeGroup = 45,  // 0 = Off, 1..4 = Choke Group ID
    kParamGlideMs = 46,     // Legato pitch glide (5ms..300ms)
    kParamFakeRrDepth = 47, // Fake RR intensity (0..1)
    kParamVelPunchAmt = 48, // Velocity pitch/timbre punch (0..1)

    // v1.2.0 Additions (Musical Main Controls, Multi-Out, Velocity Curve, RR Mode, Arp/Ostinato, Polyphony)
    kParamTone = 49,        // 0.5 = flat, <0.5 warm, >0.5 bright (Tilt EQ)
    kParamMultiOutOn = 50,  // 0 = Stereo Master Only, 1 = Multi-Out St. 1-8
    kParamVelCurve = 51,    // 0.0 = Soft, 0.5 = Linear, 1.0 = Hard
    kParamVelSCurve = 52,   // 0 = Power curve, 1 = Musical S-Curve
    kParamRrMode = 53,      // 0 = Cycle, 1 = Random No-Repeat, 2 = Auto Fake-RR
    kParamArpOn = 54,       // 0 = Off (0% CPU), 1 = 16-Step Ostinato/Arp ON
    kParamArpRate = 55,     // 0 = 1/8, 0.5 = 1/16, 1.0 = 1/16T
    kParamArpSwing = 56,    // 0..1 swing amount
    kParamArpOct = 57,      // 0 = 1 Oct, 1 = 2 Oct
    kParamArpScale = 58,    // 0=Chrom, 0.33=Major, 0.66=Minor, 1.0=Carnatic
    kParamPolyLimit = 59,   // 0=16, 0.33=24, 0.66=32, 1.0=64

    kParamCount = 60
};

inline const char* getArticulationName(int idx) {
    static constexpr const char* kNames[kNumArticulations] = {
        "Long", "Short", "Pizz", "Col", "C.Sord", "Trem"
    };
    if (idx < 0 || idx >= kNumArticulations) return "Long";
    return kNames[idx];
}

inline const char* getLoopModeName(int m) {
    switch (m) {
        case kLoopForward:      return "FWD";
        case kLoopPingPong:     return "PING-PONG";
        case kLoopUntilRelease: return "UNTIL-REL";
        default:                return "OFF";
    }
}

inline std::filesystem::path utf8ToPath(const std::string& utf8) {
#if defined(_WIN32)
    return std::filesystem::u8path(utf8);
#else
    return std::filesystem::path(utf8);
#endif
}

inline std::string pathToUtf8(const std::filesystem::path& p) {
#if defined(_WIN32)
    return p.u8string();
#else
    return p.string();
#endif
}

inline float normToMasterGain(float norm) {
    if (norm <= 0.0005f) return 0.0f;
    float dB = (norm <= 0.75f)
        ? (-48.0f + (norm / 0.75f) * 48.0f)
        : ((norm - 0.75f) / 0.25f) * 6.0f;
    return std::pow(10.0f, dB / 20.0f);
}

inline float normToMasterDb(float norm) {
    if (norm <= 0.0005f) return -96.0f;
    return (norm <= 0.75f)
        ? (-48.0f + (norm / 0.75f) * 48.0f)
        : ((norm - 0.75f) / 0.25f) * 6.0f;
}

inline float normToFaderGain(float norm) {
    if (norm <= 0.002f) return 0.0f;
    float dB = -60.0f + std::pow(norm, 0.65f) * 66.0f;
    return std::pow(10.0f, dB / 20.0f);
}

inline float normToFaderDb(float norm) {
    if (norm <= 0.002f) return -100.0f;
    return -60.0f + std::pow(norm, 0.65f) * 66.0f;
}

inline float shapeVelocityCurve(float rawVel, float curveNorm, bool sCurve) {
    float v = std::max(0.01f, std::min(1.0f, rawVel));
    if (sCurve) {
        float s = v * v * (3.0f - 2.0f * v);
        float blend = 0.55f + 0.45f * std::fabs(curveNorm - 0.5f) * 2.0f;
        v = v * (1.0f - blend) + s * blend;
    }
    // curveNorm: 0.0 -> exp=0.45 (soft touch loud), 0.5 -> 1.0 (linear), 1.0 -> 2.2 (hard touch)
    float expVal = std::pow(2.2f, (curveNorm - 0.5f) * 2.0f);
    return std::max(0.01f, std::min(1.0f, std::pow(v, expVal)));
}

// Visual UI Design Customizer state (persisted in .kortex preset & DAW state)
struct DesignLayoutState {
    int templateId = 0; // 0 = Orchestral Hero, 1 = Drum/Perc Pads, 2 = Minimal Modern
    std::string libraryTitle = "KORTEX";
    std::string customSkinPath;
    float skinOpacity = 0.35f;
    // 0:Dynamics, 1:Expression, 2:SuperDial, 3:Meter, 4:Articulations, 5:Tight/Rel, 6:Tone/Rev, 7:Ostinato
    std::array<bool, 8> widgetVisible{ true, true, true, true, true, true, true, true };
    // Drag & Place offsets (-120..+120 px) for 6 main movable groups:
    // 0:Dynamics, 1:Expression, 2:SuperDial, 3:Meter, 4:Articulations, 5:RightControls
    std::array<float, 6> widgetDx{ 0, 0, 0, 0, 0, 0 };
    std::array<float, 6> widgetDy{ 0, 0, 0, 0, 0, 0 };
};

struct SampleZone {
    std::string filePath;
    std::string displayName;

    int articulation = 0; // 0..5
    int rootKey = 60;
    int lowKey = 0;
    int highKey = 127;
    int lowVel = 1;
    int highVel = 127;
    int rrIndex = 1;
    int chokeGroup = 0;
    int outputBus = -1;   // -1 = follow articulation bus, 0..7 = explicit St. 1..8

    // Per-zone inspector parameters
    float gainDb = 0.0f;        // -18..+12 dB
    float pan = 0.0f;           // -1..+1
    float tuneCents = 0.0f;     // -100..+100 cents
    bool reverse = false;
    bool phaseInvert = false;
    bool releaseTrigger = false;
    bool velXfade = false;

    uint32_t sampleRate = 44100;
    uint16_t numChannels = 1;
    uint16_t bitsPerSample = 16;
    uint16_t audioFormat = 1;
    uint32_t dataOffset = 0;
    uint32_t totalFrames = 0;

    // Non-destructive wave editor markers (frames)
    uint32_t startOffsetFrames = 0;
    uint32_t startModFrames = 0;    // Velocity sample start modulation range
    uint32_t endOffsetFrames = 0;   // 0 or totalFrames means full end
    uint32_t fadeInFrames = 0;
    uint32_t fadeOutFrames = 0;

    // Edison smpl loop points + 4 loop modes + click-free loop wrap cache
    int loopMode = kLoopOff;        // 0=Off, 1=Fwd, 2=Ping-Pong, 3=Until-Release
    bool hasLoop = false;
    uint32_t loopStart = 0;
    uint32_t loopEnd = 0;
    uint32_t loopXfadeFrames = 1024;
    uint32_t loopCacheFrames = 0;
    std::vector<int16_t> loopCacheData;

    // DFD Preload buffer (16-bit interleaved int16_t)
    bool isPurged = false;
    bool isFullyInRam = false;
    uint32_t preloadedFrames = 0;
    std::vector<int16_t> preloadData;

    // 16 KB Peak Cache (4096 int16 min/max pairs = 16,384 bytes)
    std::vector<int16_t> peakCache16K;
    std::array<uint8_t, 128> miniPeaks{};

    size_t ramBytes() const {
        return (preloadData.size() + loopCacheData.size() + peakCache16K.size()) * sizeof(int16_t) + miniPeaks.size();
    }
};

struct ZoneSnapshot {
    std::vector<std::shared_ptr<SampleZone>> zones;
};

struct ParamSmoother {
    float cur = 0.0f;
    float coeff = 0.995f;

    void setSampleRate(double sr, float smoothMs = 15.0f) {
        float samples = std::max(1.0f, static_cast<float>(sr * (smoothMs * 0.001)));
        coeff = std::exp(-1.0f / samples);
    }

    void snap(float v) { cur = v; }

    inline float step(float target) {
        cur = target + coeff * (cur - target) + 1e-20f;
        return cur;
    }
};

struct SimpleSVF {
    float ic1eq = 0.0f;
    float ic2eq = 0.0f;

    void reset() { ic1eq = ic2eq = 0.0f; }

    inline void process(float v0, float g, float k, float& low, float& high) {
        float a1 = 1.0f / (1.0f + g * (g + k));
        float a2 = g * a1;
        float a3 = g * a2;
        float v3 = v0 - ic2eq;
        float v1 = a1 * ic1eq + a2 * v3;
        float v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = 2.0f * v1 - ic1eq + 1e-20f;
        ic2eq = 2.0f * v2 - ic2eq + 1e-20f;
        low = v2;
        high = v0 - k * v1 - v2;
    }
};

class ThreeBandEQ {
public:
    void prepare(double sr) {
        sampleRate = std::max(8000.0, sr);
        reset();
    }
    void reset() {
        lowSVF[0].reset(); lowSVF[1].reset();
        midSVF[0].reset(); midSVF[1].reset();
        airSVF[0].reset(); airSVF[1].reset();
    }
    inline void processSample(float& l, float& r, float lowDb, float midDb, float airDb) {
        if (std::fabs(lowDb) < 0.05f && std::fabs(midDb) < 0.05f && std::fabs(airDb) < 0.05f) return;
        float gLow = std::tan(static_cast<float>(kPi) * std::min(0.45f, 140.0f / static_cast<float>(sampleRate)));
        float gMid = std::tan(static_cast<float>(kPi) * std::min(0.45f, 1400.0f / static_cast<float>(sampleRate)));
        float gAir = std::tan(static_cast<float>(kPi) * std::min(0.45f, 8500.0f / static_cast<float>(sampleRate)));

        float lowGain = std::pow(10.0f, lowDb / 20.0f) - 1.0f;
        float midGain = std::pow(10.0f, midDb / 20.0f) - 1.0f;
        float airGain = std::pow(10.0f, airDb / 20.0f) - 1.0f;

        float lpL, hpL, lpR, hpR;
        lowSVF[0].process(l, gLow, 1.3f, lpL, hpL);
        lowSVF[1].process(r, gLow, 1.3f, lpR, hpR);
        l += lpL * lowGain;
        r += lpR * lowGain;

        float mLpL, mHpL, mLpR, mHpR;
        midSVF[0].process(l, gMid, 0.9f, mLpL, mHpL);
        midSVF[1].process(r, gMid, 0.9f, mLpR, mHpR);
        float bpL = l - mLpL - 0.9f * (mLpL - mHpL);
        float bpR = r - mLpR - 0.9f * (mLpR - mHpR);
        l += bpL * midGain;
        r += bpR * midGain;

        float aLpL, aHpL, aLpR, aHpR;
        airSVF[0].process(l, gAir, 1.3f, aLpL, aHpL);
        airSVF[1].process(r, gAir, 1.3f, aLpR, aHpR);
        l += aHpL * airGain;
        r += aHpR * airGain;
    }
private:
    double sampleRate = 44100.0;
    SimpleSVF lowSVF[2], midSVF[2], airSVF[2];
};

// Stage Mic Bus (C = Close, T = Tree, A = Ambient, O = Outriggers) with Multi-Out splits
class ProFakeMicBus {
public:
    void prepare(double sr) {
        sampleRate = std::max(8000.0, sr);
        int maxDel = std::max(256, static_cast<int>(sr * 0.065));
        delT_L.assign(maxDel, 0.0f); delT_R.assign(maxDel, 0.0f);
        delA_L.assign(maxDel, 0.0f); delA_R.assign(maxDel, 0.0f);
        delO_L.assign(maxDel, 0.0f); delO_R.assign(maxDel, 0.0f);
        idx = 0;
        reset();
    }

    void reset() {
        std::fill(delT_L.begin(), delT_L.end(), 0.0f);
        std::fill(delT_R.begin(), delT_R.end(), 0.0f);
        std::fill(delA_L.begin(), delA_L.end(), 0.0f);
        std::fill(delA_R.begin(), delA_R.end(), 0.0f);
        std::fill(delO_L.begin(), delO_L.end(), 0.0f);
        std::fill(delO_R.begin(), delO_R.end(), 0.0f);
        closeWarmSVF[0].reset(); closeWarmSVF[1].reset();
        ambAirSVF[0].reset();   ambAirSVF[1].reset();
        bassAnchorL = bassAnchorR = 0.0f;
    }

    inline void processSplit(float inL, float inR,
                             float gC, float gT, float gA, float gO,
                             float& cOutL, float& cOutR,
                             float& tOutL, float& tOutR,
                             float& aOutL, float& aOutR,
                             float& oOutL, float& oOutR) {
        int bufLen = static_cast<int>(delT_L.size());
        if (bufLen <= 2) {
            cOutL = inL * gC; cOutR = inR * gC;
            tOutL = tOutR = aOutL = aOutR = oOutL = oOutR = 0.0f;
            return;
        }

        int dT = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.011)));
        int dA = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.028)));
        int dOL = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.016)));
        int dOR = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.021)));

        int rT = (idx - dT + bufLen) % bufLen;
        int rA = (idx - dA + bufLen) % bufLen;
        int rOL = (idx - dOL + bufLen) % bufLen;
        int rOR = (idx - dOR + bufLen) % bufLen;

        float tL = delT_L[rT] * 0.72f + delT_R[rT] * 0.28f;
        float tR = delT_R[rT] * 0.72f + delT_L[rT] * 0.28f;
        float aL = delA_L[rA];
        float aR = delA_R[rA];
        float oL = delO_L[rOL];
        float oR = delO_R[rOR];

        delT_L[idx] = inL + 1e-20f; delT_R[idx] = inR + 1e-20f;
        delA_L[idx] = inL + 1e-20f; delA_R[idx] = inR + 1e-20f;
        delO_L[idx] = inL + 1e-20f; delO_R[idx] = inR + 1e-20f;
        if (++idx >= bufLen) idx = 0;

        float cL = inL, cR = inR;
        if (gC > 0.0001f) {
            float gW = std::tan(static_cast<float>(kPi) * std::min(0.45f, 190.0f / static_cast<float>(sampleRate)));
            float lpL, hpL, lpR, hpR;
            closeWarmSVF[0].process(inL, gW, 1.3f, lpL, hpL);
            closeWarmSVF[1].process(inR, gW, 1.3f, lpR, hpR);
            cL = inL + lpL * 0.22f;
            cR = inR + lpR * 0.22f;
        }

        if (gA > 0.0001f) {
            float gAir = std::tan(static_cast<float>(kPi) * std::min(0.45f, 6200.0f / static_cast<float>(sampleRate)));
            float lpL, hpL, lpR, hpR;
            ambAirSVF[0].process(aL, gAir, 1.41f, lpL, hpL);
            ambAirSVF[1].process(aR, gAir, 1.41f, lpR, hpR);
            aL = lpL;
            aR = lpR;
        }

        cOutL = cL * gC; cOutR = cR * gC;
        tOutL = tL * gT; tOutR = tR * gT;
        aOutL = aL * gA; aOutR = aR * gA;
        oOutL = oL * gO; oOutR = oR * gO;
    }

    inline void applyBassSafe(float& mixL, float& mixR, float bassSafe) {
        if (bassSafe <= 0.01f) return;
        float gSub = std::min(0.25f, 160.0f / static_cast<float>(sampleRate));
        bassAnchorL += gSub * (mixL - bassAnchorL);
        bassAnchorR += gSub * (mixR - bassAnchorR);
        float subMono = (bassAnchorL + bassAnchorR) * 0.5f;
        mixL += (subMono - bassAnchorL) * bassSafe;
        mixR += (subMono - bassAnchorR) * bassSafe;
    }

private:
    double sampleRate = 44100.0;
    std::vector<float> delT_L, delT_R, delA_L, delA_R, delO_L, delO_R;
    int idx = 0;
    SimpleSVF closeWarmSVF[2], ambAirSVF[2];
    float bassAnchorL = 0.0f, bassAnchorR = 0.0f;
};

class FdnScoringReverb {
public:
    void prepare(double sr) {
        sampleRate = std::max(8000.0, sr);
        double scale = sampleRate / 44100.0;
        static constexpr int kDelays[8] = { 1087, 1259, 1451, 1663, 1901, 2153, 2423, 2719 };
        int maxPre = std::max(32, static_cast<int>(sampleRate * 0.12));
        preBufL.assign(maxPre, 0.0f);
        preBufR.assign(maxPre, 0.0f);
        preIdx = 0;

        for (int i = 0; i < 8; ++i) {
            int len = std::max(64, static_cast<int>(kDelays[i] * scale));
            line[i].assign(len, 0.0f);
            pos[i] = 0;
            lpState[i] = 0.0f;
        }
    }

    void reset() {
        std::fill(preBufL.begin(), preBufL.end(), 0.0f);
        std::fill(preBufR.begin(), preBufR.end(), 0.0f);
        for (int i = 0; i < 8; ++i) {
            std::fill(line[i].begin(), line[i].end(), 0.0f);
            lpState[i] = 0.0f;
        }
    }

    inline void processSample(float inL, float inR, float& outL, float& outR,
                              float sizeNorm, float preDelayNorm, float dampNorm) {
        int preLen = static_cast<int>(preBufL.size());
        int preSamples = std::min(preLen - 1, std::max(0, static_cast<int>(preDelayNorm * 0.08 * sampleRate)));
        int rPre = (preIdx - preSamples + preLen) % preLen;
        float pdL = preBufL[rPre];
        float pdR = preBufR[rPre];
        preBufL[preIdx] = inL + 1e-20f;
        preBufR[preIdx] = inR + 1e-20f;
        if (++preIdx >= preLen) preIdx = 0;

        float monoIn = (pdL + pdR) * 0.12f;
        float fb = 0.68f + sizeNorm * 0.24f;
        float damp = 0.15f + dampNorm * 0.65f;

        float y[8];
        for (int i = 0; i < 8; ++i) {
            int sz = static_cast<int>(line[i].size());
            float dOut = line[i][pos[i]];
            lpState[i] = lpState[i] * damp + dOut * (1.0f - damp);
            y[i] = lpState[i];
            if (++pos[i] >= sz) pos[i] = 0;
        }

        float w[8];
        w[0] = (y[0] + y[1] + y[2] + y[3] + y[4] + y[5] + y[6] + y[7]) * 0.35355339f;
        w[1] = (y[0] - y[1] + y[2] - y[3] + y[4] - y[5] + y[6] - y[7]) * 0.35355339f;
        w[2] = (y[0] + y[1] - y[2] - y[3] + y[4] + y[5] - y[6] - y[7]) * 0.35355339f;
        w[3] = (y[0] - y[1] - y[2] + y[3] + y[4] - y[5] - y[6] + y[7]) * 0.35355339f;
        w[4] = (y[0] + y[1] + y[2] + y[3] - y[4] - y[5] - y[6] - y[7]) * 0.35355339f;
        w[5] = (y[0] - y[1] + y[2] - y[3] - y[4] + y[5] - y[6] + y[7]) * 0.35355339f;
        w[6] = (y[0] + y[1] - y[2] - y[3] - y[4] - y[5] + y[6] + y[7]) * 0.35355339f;
        w[7] = (y[0] - y[1] - y[2] + y[3] - y[4] + y[5] + y[6] - y[7]) * 0.35355339f;

        for (int i = 0; i < 8; ++i) {
            int pPrev = (pos[i] == 0) ? (static_cast<int>(line[i].size()) - 1) : (pos[i] - 1);
            line[i][pPrev] = monoIn + w[i] * fb + 1e-20f;
        }

        outL = (w[0] + w[2] + w[4] + w[6]) * 0.55f;
        outR = (w[1] + w[3] + w[5] + w[7]) * 0.55f;
    }

private:
    double sampleRate = 44100.0;
    std::vector<float> preBufL, preBufR;
    int preIdx = 0;
    std::vector<float> line[8];
    int pos[8]{};
    float lpState[8]{};
};

inline uint16_t readU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}
inline uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0] | (static_cast<uint32_t>(p[1]) << 8) |
                                 (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24));
}

inline void decodeWavBytesToInt16(const uint8_t* src, int16_t* dst, uint32_t numFrames,
                                  uint16_t channels, uint16_t bits, uint16_t fmt) {
    uint32_t totalSamples = numFrames * channels;
    if (fmt == 1 && bits == 16) {
        std::memcpy(dst, src, totalSamples * sizeof(int16_t));
    } else if (fmt == 1 && bits == 24) {
        for (uint32_t i = 0; i < totalSamples; ++i) {
            int32_t v = (static_cast<int32_t>(src[i * 3]) << 8) |
                        (static_cast<int32_t>(src[i * 3 + 1]) << 16) |
                        (static_cast<int32_t>(src[i * 3 + 2]) << 24);
            dst[i] = static_cast<int16_t>(v >> 16);
        }
    } else if (fmt == 1 && bits == 8) {
        for (uint32_t i = 0; i < totalSamples; ++i) {
            dst[i] = static_cast<int16_t>((static_cast<int>(src[i]) - 128) << 8);
        }
    } else if (fmt == 3 && bits == 32) {
        for (uint32_t i = 0; i < totalSamples; ++i) {
            float f = 0.0f;
            std::memcpy(&f, src + i * 4, 4);
            f = std::max(-1.0f, std::min(1.0f, f));
            dst[i] = static_cast<int16_t>(f * 32767.0f);
        }
    } else {
        std::memset(dst, 0, totalSamples * sizeof(int16_t));
    }
}

struct ParsedFilename {
    int articulation = -1;
    int rootKey = -1;
    int rrIndex = 1;
    int velIndex = 0; // 1..4 if V1..V4 found
};

inline ParsedFilename parseFilenameMetadata(const std::string& path) {
    ParsedFilename res;
    size_t slash = path.find_last_of("/\\");
    std::string fname = (slash == std::string::npos) ? path : path.substr(slash + 1);
    std::string lower = fname;
    for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    if (lower.find("long") != std::string::npos || lower.find("sus") != std::string::npos) res.articulation = 0;
    else if (lower.find("short") != std::string::npos || lower.find("spic") != std::string::npos || lower.find("stac") != std::string::npos) res.articulation = 1;
    else if (lower.find("pizz") != std::string::npos) res.articulation = 2;
    else if (lower.find("col") != std::string::npos) res.articulation = 3;
    else if (lower.find("sord") != std::string::npos) res.articulation = 4;
    else if (lower.find("trem") != std::string::npos) res.articulation = 5;

    size_t rrPos = lower.find("rr");
    if (rrPos != std::string::npos && rrPos + 2 < lower.size() && std::isdigit(static_cast<unsigned char>(lower[rrPos + 2]))) {
        res.rrIndex = std::max(1, lower[rrPos + 2] - '0');
    }

    std::vector<std::string> tokens;
    std::string cur;
    for (char c : fname) {
        if (c == '_' || c == '-' || c == ' ' || c == '.') {
            if (!cur.empty()) { tokens.push_back(cur); cur.clear(); }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) tokens.push_back(cur);

    // Check V1..V4 / vel1..vel4
    for (const auto& t : tokens) {
        std::string lt = t;
        for (auto& c : lt) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lt.size() == 2 && lt[0] == 'v' && lt[1] >= '1' && lt[1] <= '4') {
            res.velIndex = lt[1] - '0';
        } else if (lt.size() == 4 && lt.rfind("vel", 0) == 0 && lt[3] >= '1' && lt[3] <= '4') {
            res.velIndex = lt[3] - '0';
        }
    }

    for (const auto& t : tokens) {
        if (t.size() == 3 && std::isdigit(static_cast<unsigned char>(t[0])) &&
            std::isdigit(static_cast<unsigned char>(t[1])) && std::isdigit(static_cast<unsigned char>(t[2]))) {
            int num = std::stoi(t);
            if (num >= 0 && num <= 127) {
                res.rootKey = num;
                break;
            }
        }
    }

    if (res.rootKey < 0) {
        for (const auto& t : tokens) {
            if (t.size() < 2 || t.size() > 4) continue;
            char noteChar = static_cast<char>(std::toupper(static_cast<unsigned char>(t[0])));
            int semitone = -1;
            switch (noteChar) {
                case 'C': semitone = 0; break;
                case 'D': semitone = 2; break;
                case 'E': semitone = 4; break;
                case 'F': semitone = 5; break;
                case 'G': semitone = 7; break;
                case 'A': semitone = 9; break;
                case 'B': semitone = 11; break;
                default: break;
            }
            if (semitone < 0) continue;
            size_t idx = 1;
            if (idx < t.size() && (t[idx] == '#' || t[idx] == 's' || t[idx] == 'S')) {
                semitone += 1;
                idx++;
            } else if (idx < t.size() && (t[idx] == 'b' || t[idx] == 'B')) {
                semitone -= 1;
                idx++;
            }
            if (idx >= t.size()) continue;
            bool neg = false;
            if (t[idx] == '-') { neg = true; idx++; }
            if (idx < t.size() && std::isdigit(static_cast<unsigned char>(t[idx])) && idx + 1 == t.size()) {
                int octave = t[idx] - '0';
                if (neg) octave = -octave;
                int midi = (octave + 1) * 12 + semitone;
                if (midi >= 0 && midi <= 127) {
                    res.rootKey = midi;
                    break;
                }
            }
        }
    }
    return res;
}

inline std::string midiNoteToString(int note) {
    static constexpr const char* kNotes[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    int n = std::max(0, std::min(127, note));
    int oct = (n / 12) - 1;
    return std::string(kNotes[n % 12]) + std::to_string(oct);
}

inline std::shared_ptr<SampleZone> loadWavZone(const std::string& path, int defaultArticulation) {
    std::ifstream f(utf8ToPath(path), std::ios::binary);
    if (!f.is_open()) return nullptr;

    uint8_t riff[12];
    if (!f.read(reinterpret_cast<char*>(riff), 12)) return nullptr;
    if (std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0) return nullptr;

    auto zone = std::make_shared<SampleZone>();
    zone->filePath = path;
    size_t slash = path.find_last_of("/\\");
    zone->displayName = (slash == std::string::npos) ? path : path.substr(slash + 1);

    int smplUnityNote = -1;
    bool foundFmt = false;
    bool foundData = false;
    uint32_t dataSize = 0;

    while (f.good()) {
        uint8_t hdr[8];
        if (!f.read(reinterpret_cast<char*>(hdr), 8)) break;
        uint32_t chunkSize = readU32(hdr + 4);
        std::streampos chunkStart = f.tellg();

        if (std::memcmp(hdr, "fmt ", 4) == 0 && chunkSize >= 16) {
            uint8_t fmtBuf[16];
            if (f.read(reinterpret_cast<char*>(fmtBuf), 16)) {
                zone->audioFormat = readU16(fmtBuf + 0);
                zone->numChannels = std::max<uint16_t>(1, std::min<uint16_t>(2, readU16(fmtBuf + 2)));
                zone->sampleRate = std::max<uint32_t>(8000, readU32(fmtBuf + 4));
                zone->bitsPerSample = readU16(fmtBuf + 14);
                foundFmt = (zone->audioFormat == 1 || zone->audioFormat == 3);
            }
        } else if (std::memcmp(hdr, "data", 4) == 0) {
            zone->dataOffset = static_cast<uint32_t>(chunkStart);
            dataSize = chunkSize;
            foundData = true;
        } else if (std::memcmp(hdr, "smpl", 4) == 0 && chunkSize >= 36) {
            std::vector<uint8_t> smpl(std::min<uint32_t>(chunkSize, 128));
            if (f.read(reinterpret_cast<char*>(smpl.data()), smpl.size())) {
                uint32_t unity = readU32(smpl.data() + 12);
                if (unity <= 127) smplUnityNote = static_cast<int>(unity);
                uint32_t numLoops = readU32(smpl.data() + 28);
                if (numLoops > 0 && smpl.size() >= 60) {
                    uint32_t lStart = readU32(smpl.data() + 44);
                    uint32_t lEnd = readU32(smpl.data() + 48);
                    if (lEnd > lStart + 64) {
                        zone->hasLoop = true;
                        zone->loopMode = kLoopForward;
                        zone->loopStart = lStart;
                        zone->loopEnd = lEnd;
                    }
                }
            }
        }

        uint32_t advance = chunkSize + (chunkSize & 1u);
        f.clear();
        f.seekg(chunkStart + static_cast<std::streamoff>(advance));
    }

    if (!foundFmt || !foundData || zone->bitsPerSample == 0) return nullptr;

    uint32_t bytesPerFrame = zone->numChannels * (zone->bitsPerSample / 8);
    if (bytesPerFrame == 0) return nullptr;
    zone->totalFrames = dataSize / bytesPerFrame;
    if (zone->totalFrames == 0) return nullptr;
    zone->endOffsetFrames = zone->totalFrames;

    if (zone->hasLoop) {
        if (zone->loopEnd >= zone->totalFrames) zone->loopEnd = zone->totalFrames - 1;
        if (zone->loopStart + 64 >= zone->loopEnd) {
            zone->hasLoop = false;
            zone->loopMode = kLoopOff;
        } else {
            uint32_t loopLen = zone->loopEnd - zone->loopStart;
            zone->loopXfadeFrames = std::min<uint32_t>(1024, loopLen / 4);
        }
    }

    ParsedFilename meta = parseFilenameMetadata(path);
    zone->articulation = (meta.articulation >= 0) ? meta.articulation : std::max(0, std::min(kNumArticulations - 1, defaultArticulation));
    zone->rrIndex = meta.rrIndex;
    if (meta.rootKey >= 0) zone->rootKey = meta.rootKey;
    else if (smplUnityNote >= 0) zone->rootKey = smplUnityNote;
    else zone->rootKey = 60;

    if (meta.velIndex >= 1 && meta.velIndex <= 4) {
        static constexpr int kVelLow[4]  = { 1, 33, 65, 97 };
        static constexpr int kVelHigh[4] = { 32, 64, 96, 127 };
        zone->lowVel = kVelLow[meta.velIndex - 1];
        zone->highVel = kVelHigh[meta.velIndex - 1];
    }

    // 1. Preload DFD start buffer
    uint32_t framesToPreload = std::min(zone->totalFrames, kPreloadFrames);
    zone->preloadedFrames = framesToPreload;
    zone->isFullyInRam = (framesToPreload >= zone->totalFrames);
    zone->preloadData.resize(framesToPreload * zone->numChannels);

    std::vector<uint8_t> raw(framesToPreload * bytesPerFrame);
    f.clear();
    f.seekg(zone->dataOffset);
    if (f.read(reinterpret_cast<char*>(raw.data()), raw.size())) {
        decodeWavBytesToInt16(raw.data(), zone->preloadData.data(), framesToPreload,
                              zone->numChannels, zone->bitsPerSample, zone->audioFormat);
    }

    // 2. Loop wrap RAM cache
    if (zone->hasLoop && !zone->isFullyInRam) {
        uint32_t availFromLoop = zone->totalFrames - zone->loopStart;
        uint32_t lFrames = std::min<uint32_t>(kLoopCacheFrames, availFromLoop);
        zone->loopCacheFrames = lFrames;
        zone->loopCacheData.resize(lFrames * zone->numChannels);
        std::vector<uint8_t> loopRaw(lFrames * bytesPerFrame);
        f.clear();
        f.seekg(static_cast<std::streamoff>(zone->dataOffset) +
                static_cast<std::streamoff>(zone->loopStart) * bytesPerFrame);
        if (f.read(reinterpret_cast<char*>(loopRaw.data()), loopRaw.size())) {
            decodeWavBytesToInt16(loopRaw.data(), zone->loopCacheData.data(), lFrames,
                                  zone->numChannels, zone->bitsPerSample, zone->audioFormat);
        }
    }

    // 3. Build 16 KB Peak Cache (4096 min/max pairs)
    static constexpr int kPeakPairs = 4096;
    zone->peakCache16K.resize(kPeakPairs * 2, 0);
    if (zone->isFullyInRam) {
        uint32_t step = std::max<uint32_t>(1, zone->totalFrames / kPeakPairs);
        for (int b = 0; b < kPeakPairs; ++b) {
            uint32_t f0 = std::min(zone->totalFrames - 1, static_cast<uint32_t>(b) * step);
            uint32_t f1 = std::min(zone->totalFrames, f0 + step);
            int16_t mn = 32767, mx = -32768;
            for (uint32_t fr = f0; fr < f1; ++fr) {
                int16_t s = zone->preloadData[fr * zone->numChannels];
                if (s < mn) mn = s;
                if (s > mx) mx = s;
            }
            zone->peakCache16K[b * 2] = mn;
            zone->peakCache16K[b * 2 + 1] = mx;
        }
    } else {
        uint32_t strides = 64;
        uint32_t strideFrames = std::max<uint32_t>(1, zone->totalFrames / strides);
        std::vector<uint8_t> sRaw(std::min<uint32_t>(strideFrames, 2048) * bytesPerFrame);
        std::vector<int16_t> sDec;
        for (uint32_t st = 0; st < strides; ++st) {
            uint32_t startF = st * strideFrames;
            uint32_t readF = std::min<uint32_t>(static_cast<uint32_t>(sRaw.size() / bytesPerFrame),
                                                  zone->totalFrames - startF);
            if (readF == 0) break;
            f.clear();
            f.seekg(static_cast<std::streamoff>(zone->dataOffset) +
                    static_cast<std::streamoff>(startF) * bytesPerFrame);
            if (!f.read(reinterpret_cast<char*>(sRaw.data()), readF * bytesPerFrame)) break;
            sDec.resize(readF * zone->numChannels);
            decodeWavBytesToInt16(sRaw.data(), sDec.data(), readF,
                                  zone->numChannels, zone->bitsPerSample, zone->audioFormat);

            int bStart = (st * kPeakPairs) / strides;
            int bEnd = ((st + 1) * kPeakPairs) / strides;
            for (int b = bStart; b < bEnd; ++b) {
                uint32_t l0 = ((b - bStart) * readF) / std::max(1, bEnd - bStart);
                uint32_t l1 = std::max(l0 + 1, (((b - bStart) + 1) * readF) / std::max(1, bEnd - bStart));
                l1 = std::min(l1, readF);
                int16_t mn = 32767, mx = -32768;
                for (uint32_t fr = l0; fr < l1; ++fr) {
                    int16_t s = sDec[fr * zone->numChannels];
                    if (s < mn) mn = s;
                    if (s > mx) mx = s;
                }
                zone->peakCache16K[b * 2] = mn;
                zone->peakCache16K[b * 2 + 1] = mx;
            }
        }
    }

    for (int i = 0; i < 128; ++i) {
        int bIdx = (i * kPeakPairs) / 128;
        int peak = std::max(std::abs(static_cast<int>(zone->peakCache16K[bIdx * 2])),
                            std::abs(static_cast<int>(zone->peakCache16K[bIdx * 2 + 1])));
        zone->miniPeaks[i] = static_cast<uint8_t>(std::min(255, peak >> 7));
    }

    return zone;
}

struct Voice {
    bool active = false;
    bool releasing = false;
    bool oneShot = false;
    bool isArpVoice = false;
    int midiNote = 60;
    int chokeGroup = 0;
    int targetBus = 0;
    int playDir = 1; // +1 forward, -1 backward (reverse or ping-pong)
    float velocity = 1.0f;
    float xfadeWeight = 1.0f;
    uint64_t age = 0;

    std::shared_ptr<SampleZone> zone;
    double playPos = 0.0;
    double basePitchRatio = 1.0;

    // Legato glide state
    double curPitchMul = 1.0;
    double targetPitchMul = 1.0;
    double glideCoeff = 1.0;

    // Velocity pitch punch envelope
    float velPitchSemis = 0.0f;
    float velPitchDecay = 0.995f;

    // AHDSR envelope state
    int envStage = 0;
    float envGain = 0.0f;
    float attackInc = 0.01f;
    uint32_t holdSamplesRemaining = 0;
    float decayTarget = 1.0f;
    float decayCoeff = 0.999f;

    // Per-voice zone gain/pan/phase + Pro Fake RR micro variations
    float zoneGainL = 1.0f;
    float zoneGainR = 1.0f;
    float rrCutoffMul = 1.0f;

    SimpleSVF filterL;
    SimpleSVF filterR;

    // Lock-free double-buffered DFD stream (8192 frames)
    std::array<int16_t, kStreamChunkFrames * 2> streamBuf[2]{};
    std::atomic<uint32_t> chunkStart[2]{ 0, 0 };
    std::atomic<uint32_t> chunkValidFrames[2]{ 0, 0 };
    std::atomic<bool> chunkReady[2]{ false, false };
    std::atomic<bool> chunkRequested[2]{ false, false };
    std::atomic<uint32_t> reqStartFrame[2]{ 0, 0 };

    void resetStreamState() {
        for (int b = 0; b < 2; ++b) {
            chunkReady[b].store(false, std::memory_order_release);
            chunkRequested[b].store(false, std::memory_order_release);
            chunkValidFrames[b].store(0, std::memory_order_release);
        }
    }
};

class SamplerEngine {
public:
    SamplerEngine() : voices(std::make_unique<Voice[]>(kMaxVoices)) {
        params[kParamDynamics].store(0.85f);
        params[kParamExpression].store(1.00f);
        params[kParamSuperDial].store(0.50f);
        params[kParamTightness].store(0.00f);
        params[kParamRelease].store(0.30f);
        params[kParamTune].store(0.50f);
        params[kParamMasterPan].store(0.50f);
        params[kParamMasterVol].store(0.75f);
        params[kParamArticulation].store(0.0f);

        params[kParamEcoMode].store(0.0f);
        params[kParamPurge].store(0.0f);
        params[kParamPanic].store(0.0f);
        params[kParamFakeRR].store(1.0f);
        params[kParamFakeVel].store(1.0f);
        params[kParamOneShot].store(0.0f);
        params[kParamCubicInterp].store(1.0f);

        params[kParamMicC].store(0.85f);
        params[kParamMicT].store(0.70f);
        params[kParamMicA].store(0.45f);
        params[kParamMicO].store(0.35f);
        params[kParamMicCOn].store(1.0f);
        params[kParamMicTOn].store(1.0f);
        params[kParamMicAOn].store(1.0f);
        params[kParamMicOOn].store(0.0f);
        params[kParamEasyMix].store(0.25f);

        params[kParamEqOn].store(0.0f);
        params[kParamEqLow].store(0.50f);
        params[kParamEqMid].store(0.50f);
        params[kParamEqAir].store(0.50f);

        params[kParamWidthOn].store(0.0f);
        params[kParamWidthAmt].store(0.35f);
        params[kParamBassSafe].store(0.75f);

        params[kParamPunchOn].store(0.0f);
        params[kParamTapeDrive].store(0.25f);
        params[kParamPunchAmt].store(0.25f);

        params[kParamReverbOn].store(1.0f);
        params[kParamRevSize].store(0.55f);
        params[kParamRevPreDelay].store(0.20f);
        params[kParamRevDamp].store(0.40f);
        params[kParamRevMix].store(0.22f);

        params[kParamEnvAttack].store(0.03f);
        params[kParamEnvHold].store(0.00f);
        params[kParamEnvDecay].store(0.25f);
        params[kParamEnvSustain].store(1.00f);
        params[kParamPlaybackMode].store(0.0f);
        params[kParamChokeGroup].store(0.0f);
        params[kParamGlideMs].store(0.15f);
        params[kParamFakeRrDepth].store(0.65f);
        params[kParamVelPunchAmt].store(0.55f);

        // v1.2.0 defaults
        params[kParamTone].store(0.50f);
        params[kParamMultiOutOn].store(0.0f);
        params[kParamVelCurve].store(0.50f);
        params[kParamVelSCurve].store(0.0f);
        params[kParamRrMode].store(0.50f);   // Random No-Repeat
        params[kParamArpOn].store(0.0f);
        params[kParamArpRate].store(0.50f);  // 1/16
        params[kParamArpSwing].store(0.0f);
        params[kParamArpOct].store(0.0f);
        params[kParamArpScale].store(0.0f);  // Chromatic
        params[kParamPolyLimit].store(1.0f); // 64 voices

        for (int i = 0; i < kNumArticulations; ++i) artOutputBus[i].store(i % kMaxOutputBuses);
        for (int m = 0; m < 4; ++m) {
            micOutputBus[m].store(m);
            micMute[m].store(false);
            micSolo[m].store(false);
        }
        // Musical default 16-step ostinato accent pattern
        static constexpr float kDefSteps[16] = {
            1.0f, 0.55f, 0.70f, 0.50f, 0.90f, 0.55f, 0.75f, 0.50f,
            1.0f, 0.55f, 0.70f, 0.60f, 0.92f, 0.60f, 0.80f, 0.65f
        };
        for (int s = 0; s < 16; ++s) arpSteps[s].store(kDefSteps[s]);
        for (int n = 0; n < 128; ++n) {
            lastRrZoneIdx[n] = -1;
            heldNoteVel[n] = 0.0f;
        }

        currentSnapshot = std::make_shared<ZoneSnapshot>();
        audioCachedSnapshot = currentSnapshot;
        startDfdThread();
    }

    ~SamplerEngine() {
        stopDfdThread();
    }

    void prepare(double sampleRate) {
        hostSampleRate = std::max(8000.0, sampleRate);
        fakeMicBus.prepare(hostSampleRate);
        threeBandEq.prepare(hostSampleRate);
        fdnReverb.prepare(hostSampleRate);
        toneTiltSVF[0].reset();
        toneTiltSVF[1].reset();

        for (uint32_t i = 0; i < kParamCount; ++i) {
            smoothers[i].setSampleRate(hostSampleRate, 15.0f);
            smoothers[i].snap(getParameter(i));
        }

        for (int b = 0; b < kMaxOutputBuses; ++b) {
            dcPrevInL[b] = dcPrevOutL[b] = dcPrevInR[b] = dcPrevOutR[b] = 0.0f;
        }
        tapeLpL = tapeLpR = 0.0f;
        arpSampleAccum = 0.0;
        arpStepIdx = 0;
        arpActiveNote = -1;
        for (int i = 0; i < kMaxVoices; ++i) {
            voices[i].active = false;
            voices[i].resetStreamState();
        }
        panicPending.store(false, std::memory_order_release);
        activeNoteMask[0].store(0, std::memory_order_relaxed);
        activeNoteMask[1].store(0, std::memory_order_relaxed);
    }

    void flushPendingPanic() {
        if (panicPending.exchange(false, std::memory_order_acquire)) {
            for (int i = 0; i < kMaxVoices; ++i) {
                voices[i].active = false;
                voices[i].resetStreamState();
            }
            fakeMicBus.reset();
            threeBandEq.reset();
            fdnReverb.reset();
            toneTiltSVF[0].reset();
            toneTiltSVF[1].reset();
            tapeLpL = tapeLpR = 0.0f;
            arpActiveNote = -1;
        }
    }

    void setParameter(uint32_t id, float normValue) {
        if (id >= kParamCount) return;
        normValue = std::max(0.0f, std::min(1.0f, normValue));
        params[id].store(normValue, std::memory_order_relaxed);
        if (id == kParamPanic && normValue > 0.5f) {
            panicAllVoices();
        } else if (id == kParamPurge && normValue > 0.5f) {
            purgeUnusedArticulations();
        }
    }

    float getParameter(uint32_t id) const {
        if (id >= kParamCount) return 0.0f;
        return params[id].load(std::memory_order_relaxed);
    }

    int getActiveArticulation() const {
        float v = params[kParamArticulation].load(std::memory_order_relaxed);
        int idx = static_cast<int>(std::round(v * (kNumArticulations - 1)));
        return std::max(0, std::min(kNumArticulations - 1, idx));
    }

    void setActiveArticulation(int idx) {
        idx = std::max(0, std::min(kNumArticulations - 1, idx));
        params[kParamArticulation].store(static_cast<float>(idx) / static_cast<float>(kNumArticulations - 1),
                                         std::memory_order_relaxed);
    }

    // Multi-Out, Mic Mute/Solo & Arp Step accessors
    void setArtOutputBus(int art, int bus) {
        if (art >= 0 && art < kNumArticulations)
            artOutputBus[art].store(std::max(0, std::min(kMaxOutputBuses - 1, bus)), std::memory_order_relaxed);
    }
    int getArtOutputBus(int art) const {
        if (art < 0 || art >= kNumArticulations) return 0;
        return artOutputBus[art].load(std::memory_order_relaxed);
    }

    void setMicOutputBus(int mic, int bus) {
        if (mic >= 0 && mic < 4)
            micOutputBus[mic].store(std::max(0, std::min(kMaxOutputBuses - 1, bus)), std::memory_order_relaxed);
    }
    int getMicOutputBus(int mic) const {
        if (mic < 0 || mic >= 4) return 0;
        return micOutputBus[mic].load(std::memory_order_relaxed);
    }

    void setMicMute(int mic, bool m) { if (mic >= 0 && mic < 4) micMute[mic].store(m, std::memory_order_relaxed); }
    bool getMicMute(int mic) const { return (mic >= 0 && mic < 4) ? micMute[mic].load(std::memory_order_relaxed) : false; }

    void setMicSolo(int mic, bool s) { if (mic >= 0 && mic < 4) micSolo[mic].store(s, std::memory_order_relaxed); }
    bool getMicSolo(int mic) const { return (mic >= 0 && mic < 4) ? micSolo[mic].load(std::memory_order_relaxed) : false; }

    void setArpStep(int step, float vel) {
        if (step >= 0 && step < 16)
            arpSteps[step].store(std::max(0.0f, std::min(1.0f, vel)), std::memory_order_relaxed);
    }
    float getArpStep(int step) const {
        if (step < 0 || step >= 16) return 0.0f;
        return arpSteps[step].load(std::memory_order_relaxed);
    }
    int getCurrentArpStep() const { return currentArpStepMeter.load(std::memory_order_relaxed); }

    // Design Customizer Layout state (thread-safe via zoneMutex)
    DesignLayoutState getDesignState() const {
        std::lock_guard<std::mutex> lock(zoneMutex);
        return designState;
    }
    void setDesignState(const DesignLayoutState& ds) {
        std::lock_guard<std::mutex> lock(zoneMutex);
        designState = ds;
    }

    // Zone Editing & Batch Tools (copy-on-write snapshot for lock-free audio thread!)
    template <typename Fn>
    void mutateZones(Fn&& fn, const std::string& statusMsg = "") {
        std::lock_guard<std::mutex> lock(zoneMutex);
        auto next = std::make_shared<ZoneSnapshot>();
        if (currentSnapshot) {
            next->zones.reserve(currentSnapshot->zones.size());
            for (const auto& z : currentSnapshot->zones) {
                next->zones.push_back(std::make_shared<SampleZone>(*z));
            }
        }
        fn(next->zones);
        retireSnapshotLocked(currentSnapshot);
        currentSnapshot = next;
        snapshotGen.fetch_add(1, std::memory_order_release);
        recalculateRamStats(next);
        if (!statusMsg.empty()) lastStatusMessage = statusMsg;
    }

    void autoMapActiveArticulation() {
        int art = getActiveArticulation();
        mutateZones([this, art](std::vector<std::shared_ptr<SampleZone>>& zones) {
            recalculateKeyRanges(zones, art);
        }, "Auto-Mapped key ranges for " + std::string(getArticulationName(art)));
    }

    void autoSplitVelocityForZone(int zoneIdx) {
        mutateZones([zoneIdx](std::vector<std::shared_ptr<SampleZone>>& zones) {
            if (zoneIdx < 0 || zoneIdx >= static_cast<int>(zones.size())) return;
            int targetArt = zones[zoneIdx]->articulation;
            int targetRoot = zones[zoneIdx]->rootKey;
            std::vector<int> group;
            for (int i = 0; i < static_cast<int>(zones.size()); ++i) {
                if (zones[i]->articulation == targetArt && zones[i]->rootKey == targetRoot) {
                    group.push_back(i);
                }
            }
            int n = static_cast<int>(group.size());
            if (n <= 1) return;
            for (int k = 0; k < n; ++k) {
                int lo = (k * 127) / n + 1;
                int hi = ((k + 1) * 127) / n;
                if (k == 0) lo = 1;
                if (k == n - 1) hi = 127;
                zones[group[k]]->lowVel = lo;
                zones[group[k]]->highVel = hi;
            }
        }, "Auto-Split velocity layers evenly!");
    }

    void fillKeyGapsActiveArticulation() {
        int art = getActiveArticulation();
        mutateZones([this, art](std::vector<std::shared_ptr<SampleZone>>& zones) {
            recalculateKeyRanges(zones, art);
        }, "Filled key range gaps across keyboard!");
    }

    uint32_t findZeroCrossingInZone(const SampleZone& z, uint32_t targetFrame) const {
        if (z.preloadData.empty() || z.preloadedFrames < 4) return targetFrame;
        if (targetFrame >= z.preloadedFrames - 2) return targetFrame;
        uint32_t searchLo = (targetFrame > 256) ? (targetFrame - 256) : 1;
        uint32_t searchHi = std::min(z.preloadedFrames - 2, targetFrame + 256);
        uint32_t bestFrame = targetFrame;
        uint32_t bestDist = 100000;
        for (uint32_t fr = searchLo; fr < searchHi; ++fr) {
            int16_t a = z.preloadData[(fr - 1) * z.numChannels];
            int16_t b = z.preloadData[fr * z.numChannels];
            if ((a <= 0 && b >= 0) || (a >= 0 && b <= 0)) {
                uint32_t dist = (fr > targetFrame) ? (fr - targetFrame) : (targetFrame - fr);
                if (dist < bestDist) {
                    bestDist = dist;
                    bestFrame = fr;
                }
            }
        }
        return bestFrame;
    }

    void autoTrimZone(int zoneIdx) {
        mutateZones([this, zoneIdx](std::vector<std::shared_ptr<SampleZone>>& zones) {
            if (zoneIdx < 0 || zoneIdx >= static_cast<int>(zones.size())) return;
            auto& z = *zones[zoneIdx];
            if (z.preloadData.empty() || z.preloadedFrames < 64) return;
            constexpr int16_t kThresh = 160; // ~ -46 dB
            uint32_t found = 0;
            for (uint32_t fr = 0; fr < z.preloadedFrames; ++fr) {
                if (std::abs(static_cast<int>(z.preloadData[fr * z.numChannels])) >= kThresh) {
                    found = (fr > 8) ? (fr - 8) : 0;
                    break;
                }
            }
            z.startOffsetFrames = findZeroCrossingInZone(z, found);
        }, "Auto-Trimmed leading silence (Zero-Cross)!");
    }

    void autoNormalizeZone(int zoneIdx) {
        mutateZones([zoneIdx](std::vector<std::shared_ptr<SampleZone>>& zones) {
            if (zoneIdx < 0 || zoneIdx >= static_cast<int>(zones.size())) return;
            auto& z = *zones[zoneIdx];
            int peak = 1;
            for (int16_t s : z.peakCache16K) {
                int a = std::abs(static_cast<int>(s));
                if (a > peak) peak = a;
            }
            float peakNorm = static_cast<float>(peak) / 32768.0f;
            if (peakNorm > 0.001f) {
                float targetDb = -0.5f - 20.0f * std::log10(peakNorm);
                z.gainDb = std::max(-18.0f, std::min(12.0f, targetDb));
            }
        }, "Normalized zone gain to -0.5 dB (Non-Destructive)!");
    }

    void auditionZone(int zoneIdx) {
        auto snap = getZoneSnapshot();
        if (!snap || zoneIdx < 0 || zoneIdx >= static_cast<int>(snap->zones.size())) return;
        const auto& z = snap->zones[zoneIdx];
        setActiveArticulation(z->articulation);
        int midVel = (z->lowVel + z->highVel) / 2;
        noteOn(z->rootKey, std::max(0.1f, static_cast<float>(midVel) / 127.0f));
    }

    void loadFilesAsync(const std::vector<std::string>& paths, bool replaceCurrentArt = false, int dropKey = -1) {
        int targetArt = getActiveArticulation();
        std::thread([this, paths, targetArt, replaceCurrentArt, dropKey]() {
            loadFilesSync(paths, targetArt, replaceCurrentArt, dropKey);
        }).detach();
    }

    void loadFilesSync(const std::vector<std::string>& paths, int defaultArt, bool replaceArt = false, int dropKey = -1) {
        std::vector<std::shared_ptr<SampleZone>> newZones;
        for (const auto& p : paths) {
            if (p.size() < 4) continue;
            std::string ext = p.substr(p.size() - 4);
            for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".wav") continue;
            if (auto z = loadWavZone(p, defaultArt)) {
                if (dropKey >= 0 && dropKey <= 127 && paths.size() == 1) {
                    z->rootKey = dropKey;
                    z->lowKey = dropKey;
                    z->highKey = dropKey;
                }
                newZones.push_back(z);
            }
        }
        if (newZones.empty()) return;

        std::lock_guard<std::mutex> lock(zoneMutex);
        auto next = std::make_shared<ZoneSnapshot>();
        if (currentSnapshot) {
            for (const auto& existing : currentSnapshot->zones) {
                if (replaceArt && existing->articulation == defaultArt) continue;
                next->zones.push_back(existing);
            }
        }
        for (auto& z : newZones) {
            next->zones.push_back(z);
        }

        if (dropKey < 0 || paths.size() > 1) {
            for (int art = 0; art < kNumArticulations; ++art) {
                recalculateKeyRanges(next->zones, art);
            }
        }

        retireSnapshotLocked(currentSnapshot);
        currentSnapshot = next;
        snapshotGen.fetch_add(1, std::memory_order_release);
        recalculateRamStats(next);
        lastStatusMessage = "Loaded " + std::to_string(newZones.size()) + " WAV(s) -> Auto-Mapped!";
    }

    void clearAllZones() {
        panicAllVoices();
        std::lock_guard<std::mutex> lock(zoneMutex);
        retireSnapshotLocked(currentSnapshot);
        currentSnapshot = std::make_shared<ZoneSnapshot>();
        snapshotGen.fetch_add(1, std::memory_order_release);
        fileCacheGen.fetch_add(1, std::memory_order_release);
        recalculateRamStats(currentSnapshot);
        lastStatusMessage = "Cleared all samples.";
    }

    void purgeUnusedArticulations() {
        int activeArt = getActiveArticulation();
        std::lock_guard<std::mutex> lock(zoneMutex);
        if (!currentSnapshot) return;

        auto next = std::make_shared<ZoneSnapshot>();
        for (const auto& z : currentSnapshot->zones) {
            if (z->articulation != activeArt && !z->isPurged) {
                auto copy = std::make_shared<SampleZone>(*z);
                copy->preloadData.clear();
                copy->preloadData.shrink_to_fit();
                copy->loopCacheData.clear();
                copy->loopCacheData.shrink_to_fit();
                copy->preloadedFrames = 0;
                copy->loopCacheFrames = 0;
                copy->isPurged = true;
                next->zones.push_back(copy);
            } else if (z->articulation == activeArt && z->isPurged) {
                if (auto reloaded = loadWavZone(z->filePath, z->articulation)) {
                    copyZoneMetadata(*z, *reloaded);
                    next->zones.push_back(reloaded);
                } else {
                    next->zones.push_back(z);
                }
            } else {
                next->zones.push_back(z);
            }
        }
        retireSnapshotLocked(currentSnapshot);
        currentSnapshot = next;
        snapshotGen.fetch_add(1, std::memory_order_release);
        fileCacheGen.fetch_add(1, std::memory_order_release);
        recalculateRamStats(next);
        lastStatusMessage = "Purged unused articulations!";
    }

    // Save preset (collectAssets = true copies WAVs & Skin into ./Samples/ and ./Skins/)
    bool saveKortexPreset(const std::string& presetPathUtf8, bool collectAssets = false) {
        std::filesystem::path pPath = utf8ToPath(presetPathUtf8);
        std::filesystem::path baseDir = pPath.parent_path();
        if (baseDir.empty()) baseDir = std::filesystem::current_path();

        std::filesystem::path samplesDir = baseDir / "Samples";
        std::filesystem::path skinsDir = baseDir / "Skins";
        std::error_code ec;
        if (collectAssets) {
            std::filesystem::create_directories(samplesDir, ec);
        }

        std::ofstream out(pPath, std::ios::out | std::ios::trunc);
        if (!out.is_open()) return false;

        out << "KORTEX_PRESET_V3\n";
        out << "version=" << KORTEX_VERSION_STR << "\n";
        for (uint32_t i = 0; i < kParamCount; ++i) {
            if (i == kParamPurge || i == kParamPanic) continue;
            out << "param." << i << "=" << getParameter(i) << "\n";
        }

        for (int a = 0; a < kNumArticulations; ++a) out << "artBus." << a << "=" << getArtOutputBus(a) << "\n";
        for (int m = 0; m < 4; ++m) {
            out << "micBus." << m << "=" << getMicOutputBus(m) << "\n";
            out << "micMute." << m << "=" << (getMicMute(m) ? 1 : 0) << "\n";
            out << "micSolo." << m << "=" << (getMicSolo(m) ? 1 : 0) << "\n";
        }
        for (int s = 0; s < 16; ++s) out << "arpStep." << s << "=" << getArpStep(s) << "\n";

        DesignLayoutState ds = getDesignState();
        std::string skinStore = ds.customSkinPath;
        if (collectAssets && !ds.customSkinPath.empty()) {
            std::filesystem::create_directories(skinsDir, ec);
            auto srcSkin = utf8ToPath(ds.customSkinPath);
            auto dstSkin = skinsDir / srcSkin.filename();
            std::filesystem::copy_file(srcSkin, dstSkin, std::filesystem::copy_options::overwrite_existing, ec);
            if (!ec) skinStore = "REL:Skins/" + pathToUtf8(srcSkin.filename());
        } else if (!ds.customSkinPath.empty()) {
            auto rel = std::filesystem::relative(utf8ToPath(ds.customSkinPath), baseDir, ec);
            if (!ec && !rel.empty() && rel.string().rfind("..", 0) != 0) skinStore = "REL:" + pathToUtf8(rel);
        }

        out << "design.template=" << ds.templateId << "\n";
        out << "design.title=" << ds.libraryTitle << "\n";
        out << "design.skin=" << skinStore << "\n";
        out << "design.skinOpacity=" << ds.skinOpacity << "\n";
        for (int w = 0; w < 8; ++w) out << "design.vis." << w << "=" << (ds.widgetVisible[w] ? 1 : 0) << "\n";
        for (int w = 0; w < 6; ++w) {
            out << "design.dx." << w << "=" << ds.widgetDx[w] << "\n";
            out << "design.dy." << w << "=" << ds.widgetDy[w] << "\n";
        }

        auto snap = getZoneSnapshot();
        if (snap) {
            for (const auto& z : snap->zones) {
                std::string storePath = z->filePath;
                if (collectAssets) {
                    auto srcWav = utf8ToPath(z->filePath);
                    auto dstWav = samplesDir / srcWav.filename();
                    std::filesystem::copy_file(srcWav, dstWav, std::filesystem::copy_options::overwrite_existing, ec);
                    if (!ec) storePath = "REL:Samples/" + pathToUtf8(srcWav.filename());
                } else {
                    auto rel = std::filesystem::relative(utf8ToPath(z->filePath), baseDir, ec);
                    if (!ec && !rel.empty() && rel.string().rfind("..", 0) != 0) storePath = "REL:" + pathToUtf8(rel);
                }

                // zone=art|root|loK|hiK|loV|hiV|rr|choke|outBus|gain|pan|tune|rev|phase|relTrig|vXfade|loopMode|sOff|sMod|eOff|lStart|lEnd|path
                out << "zone=" << z->articulation << "|" << z->rootKey << "|" << z->lowKey << "|" << z->highKey
                    << "|" << z->lowVel << "|" << z->highVel << "|" << z->rrIndex << "|" << z->chokeGroup
                    << "|" << z->outputBus << "|" << z->gainDb << "|" << z->pan << "|" << z->tuneCents
                    << "|" << (z->reverse ? 1 : 0) << "|" << (z->phaseInvert ? 1 : 0)
                    << "|" << (z->releaseTrigger ? 1 : 0) << "|" << (z->velXfade ? 1 : 0)
                    << "|" << z->loopMode << "|" << z->startOffsetFrames << "|" << z->startModFrames
                    << "|" << z->endOffsetFrames << "|" << z->loopStart << "|" << z->loopEnd
                    << "|" << storePath << "\n";
            }
        }

        std::lock_guard<std::mutex> lock(zoneMutex);
        lastStatusMessage = (collectAssets ? "Collected & Saved pack: " : "Saved preset: ") + pathToUtf8(pPath.filename());
        return true;
    }

    bool loadKortexPreset(const std::string& presetPathUtf8) {
        std::filesystem::path pPath = utf8ToPath(presetPathUtf8);
        std::filesystem::path baseDir = pPath.parent_path();
        std::ifstream in(pPath);
        if (!in.is_open()) return false;

        std::string line;
        if (!std::getline(in, line) || line.find("KORTEX_PRESET") == std::string::npos) return false;

        DesignLayoutState ds;
        std::vector<std::shared_ptr<SampleZone>> loadedZones;
        std::vector<std::pair<std::string, int>> legacyFiles;

        auto resolvePath = [&](const std::string& raw) -> std::string {
            if (raw.rfind("REL:", 0) == 0) return pathToUtf8(baseDir / utf8ToPath(raw.substr(4)));
            return raw;
        };

        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("param.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) {
                    uint32_t pid = static_cast<uint32_t>(std::stoul(line.substr(6, eq - 6)));
                    float val = std::stof(line.substr(eq + 1));
                    if (pid < kParamCount && pid != kParamPurge && pid != kParamPanic) setParameter(pid, val);
                }
            } else if (line.rfind("artBus.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) setArtOutputBus(std::stoi(line.substr(7, eq - 7)), std::stoi(line.substr(eq + 1)));
            } else if (line.rfind("micBus.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) setMicOutputBus(std::stoi(line.substr(7, eq - 7)), std::stoi(line.substr(eq + 1)));
            } else if (line.rfind("micMute.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) setMicMute(std::stoi(line.substr(8, eq - 8)), std::stoi(line.substr(eq + 1)) != 0);
            } else if (line.rfind("micSolo.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) setMicSolo(std::stoi(line.substr(8, eq - 8)), std::stoi(line.substr(eq + 1)) != 0);
            } else if (line.rfind("arpStep.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) setArpStep(std::stoi(line.substr(8, eq - 8)), std::stof(line.substr(eq + 1)));
            } else if (line.rfind("design.template=", 0) == 0) {
                ds.templateId = std::max(0, std::min(2, std::stoi(line.substr(16))));
            } else if (line.rfind("design.title=", 0) == 0) {
                ds.libraryTitle = line.substr(13);
            } else if (line.rfind("design.skin=", 0) == 0) {
                std::string sp = line.substr(12);
                ds.customSkinPath = sp.empty() ? "" : resolvePath(sp);
            } else if (line.rfind("design.skinOpacity=", 0) == 0) {
                ds.skinOpacity = std::max(0.0f, std::min(1.0f, std::stof(line.substr(19))));
            } else if (line.rfind("design.vis.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) {
                    int w = std::stoi(line.substr(11, eq - 11));
                    if (w >= 0 && w < 8) ds.widgetVisible[w] = (std::stoi(line.substr(eq + 1)) != 0);
                }
            } else if (line.rfind("design.dx.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) {
                    int w = std::stoi(line.substr(10, eq - 10));
                    if (w >= 0 && w < 6) ds.widgetDx[w] = std::stof(line.substr(eq + 1));
                }
            } else if (line.rfind("design.dy.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) {
                    int w = std::stoi(line.substr(10, eq - 10));
                    if (w >= 0 && w < 6) ds.widgetDy[w] = std::stof(line.substr(eq + 1));
                }
            } else if (line.rfind("zone=", 0) == 0) {
                std::vector<std::string> parts;
                std::stringstream ss(line.substr(5));
                std::string tok;
                while (std::getline(ss, tok, '|')) parts.push_back(tok);
                if (parts.size() >= 23) {
                    std::string wavPath = resolvePath(parts[22]);
                    int art = std::stoi(parts[0]);
                    if (auto z = loadWavZone(wavPath, art)) {
                        z->articulation = art;
                        z->rootKey = std::stoi(parts[1]);
                        z->lowKey = std::stoi(parts[2]);
                        z->highKey = std::stoi(parts[3]);
                        z->lowVel = std::stoi(parts[4]);
                        z->highVel = std::stoi(parts[5]);
                        z->rrIndex = std::stoi(parts[6]);
                        z->chokeGroup = std::stoi(parts[7]);
                        z->outputBus = std::stoi(parts[8]);
                        z->gainDb = std::stof(parts[9]);
                        z->pan = std::stof(parts[10]);
                        z->tuneCents = std::stof(parts[11]);
                        z->reverse = (std::stoi(parts[12]) != 0);
                        z->phaseInvert = (std::stoi(parts[13]) != 0);
                        z->releaseTrigger = (std::stoi(parts[14]) != 0);
                        z->velXfade = (std::stoi(parts[15]) != 0);
                        z->loopMode = std::stoi(parts[16]);
                        z->hasLoop = (z->loopMode != kLoopOff);
                        z->startOffsetFrames = static_cast<uint32_t>(std::stoul(parts[17]));
                        z->startModFrames = static_cast<uint32_t>(std::stoul(parts[18]));
                        uint32_t eOff = static_cast<uint32_t>(std::stoul(parts[19]));
                        if (eOff > 0 && eOff <= z->totalFrames) z->endOffsetFrames = eOff;
                        z->loopStart = static_cast<uint32_t>(std::stoul(parts[20]));
                        z->loopEnd = static_cast<uint32_t>(std::stoul(parts[21]));
                        if (z->loopEnd >= z->totalFrames) z->loopEnd = z->totalFrames - 1;
                        loadedZones.push_back(z);
                    }
                }
            } else if (line.rfind("sample=", 0) == 0) {
                std::string rest = line.substr(7);
                size_t bar = rest.find('|');
                if (bar != std::string::npos) {
                    legacyFiles.emplace_back(resolvePath(rest.substr(bar + 1)), std::stoi(rest.substr(0, bar)));
                }
            }
        }

        setDesignState(ds);
        clearAllZones();

        if (!loadedZones.empty()) {
            std::lock_guard<std::mutex> lock(zoneMutex);
            auto next = std::make_shared<ZoneSnapshot>();
            next->zones = std::move(loadedZones);
            retireSnapshotLocked(currentSnapshot);
            currentSnapshot = next;
            snapshotGen.fetch_add(1, std::memory_order_release);
            recalculateRamStats(next);
            lastStatusMessage = "Loaded preset: " + pathToUtf8(pPath.filename());
        } else if (!legacyFiles.empty()) {
            for (int art = 0; art < kNumArticulations; ++art) {
                std::vector<std::string> artFiles;
                for (const auto& item : legacyFiles) {
                    if (item.second == art) artFiles.push_back(item.first);
                }
                if (!artFiles.empty()) loadFilesSync(artFiles, art, false);
            }
        }
        return true;
    }

    void panicAllVoices() {
        panicPending.store(true, std::memory_order_release);
        activeNoteMask[0].store(0, std::memory_order_relaxed);
        activeNoteMask[1].store(0, std::memory_order_relaxed);
        for (int n = 0; n < 128; ++n) heldNoteVel[n] = 0.0f;
    }

    void noteOn(int midiNote, float rawVelocity) {
        flushPendingPanic();
        if (midiNote < 0 || midiNote > 127) return;
        setNoteBit(midiNote, true);
        heldNoteVel[midiNote] = rawVelocity;

        lastMidiNoteMeter.store(midiNote, std::memory_order_relaxed);
        lastMidiVelMeter.store(std::max(1, std::min(127, static_cast<int>(rawVelocity * 127.0f))), std::memory_order_relaxed);

        // Keyswitches: C0 (24) to F0 (29)
        if (midiNote >= 24 && midiNote < 24 + kNumArticulations) {
            setActiveArticulation(midiNote - 24);
            return;
        }

        // If Ostinato / Arp is ON, Arp engine drives note triggers from held keys
        if (getParameter(kParamArpOn) > 0.5f) {
            return;
        }

        triggerNoteInternal(midiNote, rawVelocity, false, false);
    }

    void noteOff(int midiNote) {
        if (midiNote < 0 || midiNote > 127) return;
        float origVel = heldNoteVel[midiNote];
        heldNoteVel[midiNote] = 0.0f;
        setNoteBit(midiNote, false);

        for (int i = 0; i < kMaxVoices; ++i) {
            if (voices[i].active && !voices[i].releasing && !voices[i].oneShot && voices[i].midiNote == midiNote) {
                voices[i].releasing = true;
                voices[i].envStage = 3;
            }
        }

        // Release Trigger support (plays release-trigger zones on Note-Off!)
        if (origVel > 0.01f && getParameter(kParamArpOn) <= 0.5f) {
            triggerNoteInternal(midiNote, origVel, true, false);
        }
    }

    // Backwards-compatible stereo entry point
    void processBlock(float* outL, float* outR, int numSamples, double hostTempoBpm = 120.0) {
        float* lArr[kMaxOutputBuses]{ outL, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
        float* rArr[kMaxOutputBuses]{ outR, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
        processBlockMulti(lArr, rArr, 1, numSamples, hostTempoBpm);
    }

    // Full 8-Stereo-Bus Multi-Out processBlock
    void processBlockMulti(float* outL[kMaxOutputBuses], float* outR[kMaxOutputBuses],
                           int numBuses, int numSamples, double hostTempoBpm = 120.0) {
        if (numSamples <= 0 || numBuses <= 0 || !outL[0] || !outR[0]) return;
        auto t0 = std::chrono::steady_clock::now();

        flushPendingPanic();
        refreshAudioSnapshotNonBlocking();

        int validBuses = std::min(kMaxOutputBuses, numBuses);
        for (int b = 0; b < validBuses; ++b) {
            if (outL[b] && outR[b]) {
                std::memset(outL[b], 0, sizeof(float) * numSamples);
                std::memset(outR[b], 0, sizeof(float) * numSamples);
            }
        }

        // 16-Step Ostinato / Arp Engine (0% CPU when OFF!)
        if (getParameter(kParamArpOn) > 0.5f) {
            processArpForBlock(numSamples, hostTempoBpm);
        } else if (arpActiveNote >= 0) {
            for (int i = 0; i < kMaxVoices; ++i) {
                if (voices[i].active && voices[i].isArpVoice) {
                    voices[i].releasing = true;
                    voices[i].envStage = 3;
                }
            }
            arpActiveNote = -1;
        }

        const bool ecoMode = (getParameter(kParamEcoMode) > 0.5f);
        const bool useCubic = (!ecoMode) && (getParameter(kParamCubicInterp) > 0.5f);
        const bool useFakeVel = (getParameter(kParamFakeVel) > 0.5f);
        const bool multiOutOn = (getParameter(kParamMultiOutOn) > 0.5f) && (validBuses > 1);

        float dyn = smoothers[kParamDynamics].step(getParameter(kParamDynamics));
        float expr = smoothers[kParamExpression].step(getParameter(kParamExpression));
        float superD = smoothers[kParamSuperDial].step(getParameter(kParamSuperDial));
        float relParam = smoothers[kParamRelease].step(getParameter(kParamRelease));
        float tuneNorm = smoothers[kParamTune].step(getParameter(kParamTune));
        float panNorm = smoothers[kParamMasterPan].step(getParameter(kParamMasterPan));
        float masterGain = normToMasterGain(smoothers[kParamMasterVol].step(getParameter(kParamMasterVol)));
        float toneNorm = smoothers[kParamTone].step(getParameter(kParamTone));

        float superScale = 0.70f + superD * 0.60f;
        float totalGain = expr * masterGain * superScale;

        float relSec = 0.015f + relParam * relParam * 3.985f;
        float relCoeff = std::exp(-6.9f / std::max(64.0f, static_cast<float>(hostSampleRate * relSec)));

        double fineCents = (static_cast<double>(tuneNorm) - 0.5) * 200.0;
        double finePitchMul = std::pow(2.0, fineCents / 1200.0);

        float dynGain = 0.16f + 0.84f * dyn * dyn;
        float dynBaseCutoff = 450.0f * std::pow(42.0f, dyn);

        int activeCount = 0;
        float latestPlayhead = -1.0f;

        for (int vIdx = 0; vIdx < kMaxVoices; ++vIdx) {
            Voice& v = voices[vIdx];
            if (!v.active || !v.zone || v.zone->isPurged) continue;
            ++activeCount;

            const SampleZone& z = *v.zone;
            const uint16_t ch = z.numChannels;
            const uint32_t startF = std::min(z.totalFrames - 1, z.startOffsetFrames);
            const uint32_t endF = (z.endOffsetFrames > startF + 32 && z.endOffsetFrames <= z.totalFrames)
                                  ? z.endOffsetFrames : z.totalFrames;

            const int lMode = z.loopMode;
            const bool loopValid = (lMode != kLoopOff) && !v.oneShot && !z.reverse && (z.loopEnd > z.loopStart + 64);
            const uint32_t xfadeLen = (loopValid && lMode != kLoopPingPong) ? z.loopXfadeFrames : 0;

            float velGain = useFakeVel ? (0.18f + 0.82f * v.velocity * v.velocity) : (0.35f + 0.65f * v.velocity);
            float velCutoffMul = useFakeVel ? (0.55f + 0.85f * v.velocity) : 1.0f;
            float velDrive = useFakeVel ? (1.0f + std::max(0.0f, v.velocity - 0.55f) * 2.4f) : 1.0f;

            float voiceGainScale = velGain * dynGain * v.xfadeWeight;
            float vCutoff = std::min(19800.0f, dynBaseCutoff * v.rrCutoffMul * velCutoffMul);
            float dynG = std::tan(static_cast<float>(kPi) * std::min(0.45f, vCutoff / static_cast<float>(hostSampleRate)));

            int dstBus = multiOutOn ? v.targetBus : 0;
            if (dstBus < 0 || dstBus >= validBuses || !outL[dstBus] || !outR[dstBus]) dstBus = 0;
            float* busL = outL[dstBus];
            float* busR = outR[dstBus];

            for (int n = 0; n < numSamples; ++n) {
                if (v.playPos < static_cast<double>(startF)) {
                    if (z.reverse) {
                        v.active = false;
                        break;
                    }
                    v.playPos = static_cast<double>(startF);
                }

                uint32_t idx0 = static_cast<uint32_t>(v.playPos);
                if (idx0 >= endF - 1) {
                    if (loopValid && (lMode == kLoopForward || (lMode == kLoopUntilRelease && !v.releasing))) {
                        v.playPos = static_cast<double>(z.loopStart);
                        idx0 = z.loopStart;
                    } else if (loopValid && lMode == kLoopPingPong) {
                        v.playPos = static_cast<double>(std::min(endF - 2, z.loopEnd));
                        v.playDir = -1;
                        idx0 = static_cast<uint32_t>(v.playPos);
                    } else {
                        v.active = false;
                        break;
                    }
                }

                float frac = static_cast<float>(v.playPos - static_cast<double>(idx0));
                float sL = 0.0f, sR = 0.0f;
                readVoiceSample(v, z, idx0, frac, useCubic, sL, sR);

                // Loop boundary handling for Forward, Ping-Pong, and Until-Release
                bool shouldLoopNow = loopValid && (lMode != kLoopUntilRelease || !v.releasing);
                if (shouldLoopNow) {
                    if (lMode == kLoopPingPong) {
                        if (v.playDir > 0 && idx0 >= z.loopEnd) {
                            v.playDir = -1;
                            v.playPos = static_cast<double>(z.loopEnd);
                        } else if (v.playDir < 0 && idx0 <= z.loopStart) {
                            v.playDir = 1;
                            v.playPos = static_cast<double>(z.loopStart);
                        }
                    } else {
                        if (xfadeLen > 0 && idx0 >= z.loopEnd - xfadeLen && idx0 < z.loopEnd) {
                            uint32_t fadePos = idx0 - (z.loopEnd - xfadeLen);
                            float t = static_cast<float>(fadePos) / static_cast<float>(xfadeLen);
                            float wOld = std::cos(t * static_cast<float>(kPi) * 0.5f);
                            float wNew = std::sin(t * static_cast<float>(kPi) * 0.5f);
                            float wrapL = 0.0f, wrapR = 0.0f;
                            readLoopWrapSample(z, z.loopStart + fadePos, frac, useCubic, wrapL, wrapR);
                            sL = sL * wOld + wrapL * wNew;
                            sR = sR * wOld + wrapR * wNew;
                        }
                        if (idx0 >= z.loopEnd) {
                            v.playPos = static_cast<double>(z.loopStart) + (v.playPos - static_cast<double>(z.loopEnd));
                        }
                    }
                }

                // Non-destructive fade-in / fade-out shaping
                if (z.fadeInFrames > 0 && idx0 >= startF && idx0 < startF + z.fadeInFrames) {
                    float fIn = static_cast<float>(idx0 - startF) / static_cast<float>(z.fadeInFrames);
                    sL *= fIn; sR *= fIn;
                }
                if (z.fadeOutFrames > 0 && idx0 + z.fadeOutFrames >= endF && idx0 < endF) {
                    float fOut = static_cast<float>(endF - idx0) / static_cast<float>(z.fadeOutFrames);
                    sL *= fOut; sR *= fOut;
                }

                if (velDrive > 1.02f) {
                    sL = std::tanh(sL * velDrive) / std::tanh(velDrive);
                    sR = std::tanh(sR * velDrive) / std::tanh(velDrive);
                }

                if (dyn < 0.98f || (useFakeVel && v.velocity < 0.85f)) {
                    float hp = 0.0f;
                    v.filterL.process(sL, dynG, 1.3f, sL, hp);
                    if (ch == 2) v.filterR.process(sR, dynG, 1.3f, sR, hp);
                    else sR = sL;
                }

                // AHDSR Envelope (Until-Release holds gentle level during natural tail if releasing!)
                if (v.releasing) {
                    if (lMode == kLoopUntilRelease && loopValid) {
                        // Gentle fade only near endF, let natural recorded release tail ring!
                        v.envGain *= 0.99992f;
                        if (v.envGain < 0.0005f) { v.active = false; break; }
                    } else {
                        v.envGain *= relCoeff;
                        if (v.envGain < 0.0002f) { v.active = false; break; }
                    }
                } else if (v.envStage == 0) {
                    v.envGain += v.attackInc;
                    if (v.envGain >= 1.0f) { v.envGain = 1.0f; v.envStage = 1; }
                } else if (v.envStage == 1) {
                    if (v.holdSamplesRemaining > 0) --v.holdSamplesRemaining;
                    else v.envStage = 2;
                } else {
                    v.envGain = v.decayTarget + v.decayCoeff * (v.envGain - v.decayTarget);
                }

                float g = v.envGain * voiceGainScale;
                busL[n] += sL * g * v.zoneGainL;
                busR[n] += sR * g * v.zoneGainR;

                v.curPitchMul = v.targetPitchMul + v.glideCoeff * (v.curPitchMul - v.targetPitchMul);
                double punchMul = 1.0;
                if (std::fabs(v.velPitchSemis) > 1e-4f) {
                    punchMul = std::pow(2.0, static_cast<double>(v.velPitchSemis) / 12.0);
                    v.velPitchSemis *= v.velPitchDecay;
                }
                double step = v.basePitchRatio * v.curPitchMul * finePitchMul * punchMul;
                v.playPos += (v.playDir >= 0) ? step : -step;
            }

            if (v.active && z.totalFrames > 0) {
                latestPlayhead = static_cast<float>(v.playPos / static_cast<double>(z.totalFrames));
            }
        }

        playheadNormMeter.store(latestPlayhead, std::memory_order_relaxed);

        // Master Pan
        float panAngle = (panNorm - 0.5f) * static_cast<float>(kPi) * 0.5f;
        float panGainL = std::cos(panAngle + static_cast<float>(kPi) * 0.25f) * 1.4142135f;
        float panGainR = std::sin(panAngle + static_cast<float>(kPi) * 0.25f) * 1.4142135f;

        // Stage Mic Mixer (C, T, A, O) with Mute/Solo & Multi-Out Splits
        float easyMix = smoothers[kParamEasyMix].step(getParameter(kParamEasyMix));
        bool anySolo = getMicSolo(0) || getMicSolo(1) || getMicSolo(2) || getMicSolo(3);
        auto micAudible = [&](int m, uint32_t onId) -> bool {
            if (getParameter(onId) <= 0.5f) return false;
            if (getMicMute(m)) return false;
            if (anySolo && !getMicSolo(m)) return false;
            return true;
        };

        float gC = micAudible(0, kParamMicCOn) ? normToFaderGain(smoothers[kParamMicC].step(getParameter(kParamMicC))) * (1.0f - easyMix * 0.55f) : 0.0f;
        float gT = micAudible(1, kParamMicTOn) ? normToFaderGain(smoothers[kParamMicT].step(getParameter(kParamMicT))) : 0.0f;
        float gA = micAudible(2, kParamMicAOn) ? normToFaderGain(smoothers[kParamMicA].step(getParameter(kParamMicA))) * (0.65f + easyMix * 0.75f) : 0.0f;
        float gO = micAudible(3, kParamMicOOn) ? normToFaderGain(smoothers[kParamMicO].step(getParameter(kParamMicO))) * (0.70f + easyMix * 0.50f) : 0.0f;
        bool useStageMics = (gC > 0.0001f || gT > 0.0001f || gA > 0.0001f || gO > 0.0001f);

        int mBus[4]{ 0, 0, 0, 0 };
        if (multiOutOn) {
            for (int m = 0; m < 4; ++m) {
                int b = getMicOutputBus(m);
                mBus[m] = (b >= 0 && b < validBuses && outL[b] && outR[b]) ? b : 0;
            }
        }

        // Studio FX Rack toggles (0% CPU when OFF!)
        bool eqOn = getParameter(kParamEqOn) > 0.5f;
        float eqLowDb = (smoothers[kParamEqLow].step(getParameter(kParamEqLow)) - 0.5f) * 18.0f;
        float eqMidDb = (smoothers[kParamEqMid].step(getParameter(kParamEqMid)) - 0.5f) * 18.0f;
        float eqAirDb = (smoothers[kParamEqAir].step(getParameter(kParamEqAir)) - 0.5f) * 18.0f;

        bool widthOn = getParameter(kParamWidthOn) > 0.5f;
        float widthAmt = smoothers[kParamWidthAmt].step(getParameter(kParamWidthAmt));
        float bassSafe = smoothers[kParamBassSafe].step(getParameter(kParamBassSafe));

        bool punchOn = getParameter(kParamPunchOn) > 0.5f;
        float tapeDrive = smoothers[kParamTapeDrive].step(getParameter(kParamTapeDrive));
        float punchAmt = smoothers[kParamPunchAmt].step(getParameter(kParamPunchAmt));

        bool revOn = getParameter(kParamReverbOn) > 0.5f;
        float revSize = smoothers[kParamRevSize].step(getParameter(kParamRevSize));
        float revPre = smoothers[kParamRevPreDelay].step(getParameter(kParamRevPreDelay));
        float revDamp = smoothers[kParamRevDamp].step(getParameter(kParamRevDamp));
        float revMix = smoothers[kParamRevMix].step(getParameter(kParamRevMix)) * (0.6f + easyMix * 0.6f);
        revMix = std::min(0.85f, revMix);

        float tiltAmount = (toneNorm - 0.5f) * 2.0f; // -1..+1
        float gTilt = std::tan(static_cast<float>(kPi) * std::min(0.45f, 1100.0f / static_cast<float>(hostSampleRate)));

        float blockPeakL = 0.0f;
        float blockPeakR = 0.0f;

        for (int n = 0; n < numSamples; ++n) {
            float l = outL[0][n] * panGainL;
            float r = outR[0][n] * panGainR;

            if (useStageMics) {
                float cL, cR, tL, tR, aL, aR, oL, oR;
                fakeMicBus.processSplit(l, r, gC, gT, gA, gO, cL, cR, tL, tR, aL, aR, oL, oR);
                l = 0.0f; r = 0.0f;
                if (mBus[0] == 0) { l += cL; r += cR; } else { outL[mBus[0]][n] += cL; outR[mBus[0]][n] += cR; }
                if (mBus[1] == 0) { l += tL; r += tR; } else { outL[mBus[1]][n] += tL; outR[mBus[1]][n] += tR; }
                if (mBus[2] == 0) { l += aL; r += aR; } else { outL[mBus[2]][n] += aL; outR[mBus[2]][n] += aR; }
                if (mBus[3] == 0) { l += oL; r += oR; } else { outL[mBus[3]][n] += oL; outR[mBus[3]][n] += oR; }
                fakeMicBus.applyBassSafe(l, r, bassSafe);
            }

            // Main Page Musical Tone Tilt EQ (0% CPU when centered at 0.5)
            if (std::fabs(tiltAmount) > 0.015f) {
                float lpL, hpL, lpR, hpR;
                toneTiltSVF[0].process(l, gTilt, 1.41f, lpL, hpL);
                toneTiltSVF[1].process(r, gTilt, 1.41f, lpR, hpR);
                float boost = tiltAmount * 0.55f;
                l = l + hpL * boost - lpL * (boost * 0.5f);
                r = r + hpR * boost - lpR * (boost * 0.5f);
            }

            if (eqOn) {
                threeBandEq.processSample(l, r, eqLowDb, eqMidDb, eqAirDb);
            }

            if (widthOn && widthAmt > 0.005f) {
                float mid = (l + r) * 0.5f;
                float side = (l - r) * 0.5f * (1.0f + widthAmt * 1.35f);
                float sub = (l + r) * 0.25f;
                l = mid + side * (1.0f - bassSafe * 0.35f) + sub * (bassSafe * 0.35f);
                r = mid - side * (1.0f - bassSafe * 0.35f) + sub * (bassSafe * 0.35f);
            }

            if (punchOn && (tapeDrive > 0.01f || punchAmt > 0.01f)) {
                float drive = 1.0f + tapeDrive * 3.0f + punchAmt * 1.5f;
                float satL = std::tanh(l * drive) / std::tanh(drive);
                float satR = std::tanh(r * drive) / std::tanh(drive);
                float lpCoeff = 0.15f + (1.0f - tapeDrive) * 0.70f;
                tapeLpL += lpCoeff * (satL - tapeLpL) + 1e-20f;
                tapeLpR += lpCoeff * (satR - tapeLpR) + 1e-20f;
                l = satL * (1.0f - tapeDrive * 0.35f) + tapeLpL * (tapeDrive * 0.35f);
                r = satR * (1.0f - tapeDrive * 0.35f) + tapeLpR * (tapeDrive * 0.35f);
            }

            if (revOn && revMix > 0.003f) {
                float fxL = 0.0f, fxR = 0.0f;
                fdnReverb.processSample(l, r, fxL, fxR, revSize, revPre, revDamp);
                l = l * (1.0f - revMix * 0.4f) + fxL * (revMix * 1.4f);
                r = r * (1.0f - revMix * 0.4f) + fxR * (revMix * 1.4f);
            }

            l *= totalGain;
            r *= totalGain;

            float dcL = l - dcPrevInL[0] + 0.997f * dcPrevOutL[0];
            dcPrevInL[0] = l; dcPrevOutL[0] = dcL;
            float dcR = r - dcPrevInR[0] + 0.997f * dcPrevOutR[0];
            dcPrevInR[0] = r; dcPrevOutR[0] = dcR;

            float finalL = softClip(dcL);
            float finalR = softClip(dcR);
            outL[0][n] = finalL;
            outR[0][n] = finalR;

            float absL = std::fabs(finalL);
            float absR = std::fabs(finalR);
            if (absL > blockPeakL) blockPeakL = absL;
            if (absR > blockPeakR) blockPeakR = absR;

            // Process Aux Multi-Out Buses (St. 2 .. St. 8) cleanly with DC blocker + safe limiter
            if (multiOutOn) {
                for (int b = 1; b < validBuses; ++b) {
                    if (!outL[b] || !outR[b]) continue;
                    float al = outL[b][n] * totalGain;
                    float ar = outR[b][n] * totalGain;
                    float adL = al - dcPrevInL[b] + 0.997f * dcPrevOutL[b];
                    dcPrevInL[b] = al; dcPrevOutL[b] = adL;
                    float adR = ar - dcPrevInR[b] + 0.997f * dcPrevOutR[b];
                    dcPrevInR[b] = ar; dcPrevOutR[b] = adR;
                    outL[b][n] = softClip(adL);
                    outR[b][n] = softClip(adR);
                }
            }
        }

        float prevL = meterPeakL.load(std::memory_order_relaxed);
        float prevR = meterPeakR.load(std::memory_order_relaxed);
        meterPeakL.store(blockPeakL > prevL ? blockPeakL : prevL * 0.86f, std::memory_order_relaxed);
        meterPeakR.store(blockPeakR > prevR ? blockPeakR : prevR * 0.86f, std::memory_order_relaxed);

        activeVoicesMeter.store(activeCount, std::memory_order_relaxed);
        auto t1 = std::chrono::steady_clock::now();
        double elapsedSec = std::chrono::duration<double>(t1 - t0).count();
        double blockSec = static_cast<double>(numSamples) / hostSampleRate;
        float instantCpu = static_cast<float>((elapsedSec / std::max(1e-6, blockSec)) * 100.0);
        float prevCpu = cpuPercentMeter.load(std::memory_order_relaxed);
        cpuPercentMeter.store(prevCpu * 0.92f + instantCpu * 0.08f, std::memory_order_relaxed);
    }

    // Telemetry getters
    int getActiveVoices() const { return activeVoicesMeter.load(std::memory_order_relaxed); }
    int getMaxVoicesLimit() const {
        if (getParameter(kParamEcoMode) > 0.5f) return kEcoMaxVoices;
        float p = getParameter(kParamPolyLimit);
        if (p < 0.2f) return 16;
        if (p < 0.5f) return 24;
        if (p < 0.8f) return 32;
        return kMaxVoices;
    }
    float getCpuPercent() const { return cpuPercentMeter.load(std::memory_order_relaxed); }
    float getRamMegabytes() const { return ramMegabytesMeter.load(std::memory_order_relaxed); }
    float getPeakL() const { return meterPeakL.load(std::memory_order_relaxed); }
    float getPeakR() const { return meterPeakR.load(std::memory_order_relaxed); }
    int getLastMidiNote() const { return lastMidiNoteMeter.load(std::memory_order_relaxed); }
    int getLastMidiVel() const { return lastMidiVelMeter.load(std::memory_order_relaxed); }
    float getPlayheadNorm() const { return playheadNormMeter.load(std::memory_order_relaxed); }

    bool isMidiNoteHeld(int note) const {
        if (note < 0 || note > 127) return false;
        uint64_t mask = activeNoteMask[note >> 6].load(std::memory_order_relaxed);
        return ((mask >> (note & 63)) & 1ULL) != 0;
    }

    std::shared_ptr<ZoneSnapshot> getZoneSnapshot() const {
        std::lock_guard<std::mutex> lock(zoneMutex);
        return currentSnapshot;
    }

    std::string getStatusMessage() const {
        std::lock_guard<std::mutex> lock(zoneMutex);
        return lastStatusMessage;
    }

    std::vector<std::pair<std::string, int>> getLoadedFileList() const {
        std::lock_guard<std::mutex> lock(zoneMutex);
        std::vector<std::pair<std::string, int>> list;
        if (currentSnapshot) {
            for (const auto& z : currentSnapshot->zones) {
                list.emplace_back(z->filePath, z->articulation);
            }
        }
        return list;
    }

private:
    static void copyZoneMetadata(const SampleZone& src, SampleZone& dst) {
        dst.articulation = src.articulation;
        dst.rootKey = src.rootKey;
        dst.lowKey = src.lowKey;
        dst.highKey = src.highKey;
        dst.lowVel = src.lowVel;
        dst.highVel = src.highVel;
        dst.rrIndex = src.rrIndex;
        dst.chokeGroup = src.chokeGroup;
        dst.outputBus = src.outputBus;
        dst.gainDb = src.gainDb;
        dst.pan = src.pan;
        dst.tuneCents = src.tuneCents;
        dst.reverse = src.reverse;
        dst.phaseInvert = src.phaseInvert;
        dst.releaseTrigger = src.releaseTrigger;
        dst.velXfade = src.velXfade;
        dst.loopMode = src.loopMode;
        dst.hasLoop = src.hasLoop;
        dst.startOffsetFrames = src.startOffsetFrames;
        dst.startModFrames = src.startModFrames;
        dst.endOffsetFrames = src.endOffsetFrames;
        dst.loopStart = src.loopStart;
        dst.loopEnd = src.loopEnd;
    }

    int quantizeNoteToScale(int note, int scaleMode) const {
        if (scaleMode == 0) return note;
        // Scale pitch-class masks (C-based): 1=Major, 2=Minor, 3=Carnatic Mayamalavagowla/Raga-friendly
        static constexpr uint16_t kMasks[4] = {
            0x0FFF, // Chromatic
            0x0AB5, // Major (C D E F G A B)
            0x05AD, // Natural Minor (C D D# F G G# A#)
            0x09B3  // Mayamalavagowla (C Db E F G Ab B)
        };
        uint16_t mask = kMasks[std::max(0, std::min(3, scaleMode))];
        int pc = note % 12;
        if ((mask >> pc) & 1) return note;
        if (((mask >> ((pc + 1) % 12)) & 1) && note < 127) return note + 1;
        return std::max(0, note - 1);
    }

    void processArpForBlock(int numSamples, double bpm) {
        int heldNotes[16];
        int heldCount = 0;
        for (int n = 30; n < 128 && heldCount < 16; ++n) {
            if (isMidiNoteHeld(n)) heldNotes[heldCount++] = n;
        }
        if (heldCount == 0) {
            if (arpActiveNote >= 0) {
                for (int i = 0; i < kMaxVoices; ++i) {
                    if (voices[i].active && voices[i].isArpVoice) {
                        voices[i].releasing = true;
                        voices[i].envStage = 3;
                    }
                }
                arpActiveNote = -1;
            }
            arpSampleAccum = 0.0;
            arpStepIdx = 0;
            return;
        }

        double safeBpm = std::max(40.0, std::min(260.0, bpm));
        float rateP = getParameter(kParamArpRate);
        double stepsPerBeat = (rateP < 0.33f) ? 2.0 : ((rateP < 0.66f) ? 4.0 : 6.0); // 1/8, 1/16, 1/16T
        double baseStepSamples = (hostSampleRate * 60.0) / (safeBpm * stepsPerBeat);
        double swing = static_cast<double>(getParameter(kParamArpSwing)) * 0.35;
        double curStepLen = baseStepSamples * ((arpStepIdx % 2 == 0) ? (1.0 + swing) : (1.0 - swing));

        arpSampleAccum += static_cast<double>(numSamples);
        if (arpSampleAccum >= curStepLen || arpActiveNote < 0) {
            if (arpSampleAccum >= curStepLen) arpSampleAccum -= curStepLen;

            // Release previous arp voice
            for (int i = 0; i < kMaxVoices; ++i) {
                if (voices[i].active && voices[i].isArpVoice) {
                    voices[i].releasing = true;
                    voices[i].envStage = 3;
                }
            }

            float stepVel = getArpStep(arpStepIdx);
            currentArpStepMeter.store(arpStepIdx, std::memory_order_relaxed);
            if (stepVel > 0.05f) {
                bool twoOct = getParameter(kParamArpOct) > 0.5f;
                int totalChoices = heldCount * (twoOct ? 2 : 1);
                int pick = arpStepIdx % totalChoices;
                int note = heldNotes[pick % heldCount] + ((pick >= heldCount) ? 12 : 0);
                int scaleMode = static_cast<int>(std::round(getParameter(kParamArpScale) * 3.0f));
                note = std::min(127, quantizeNoteToScale(note, scaleMode));
                arpActiveNote = note;
                triggerNoteInternal(note, stepVel, false, true);
            } else {
                arpActiveNote = -1;
            }
            arpStepIdx = (arpStepIdx + 1) & 15;
        }
    }

    void triggerNoteInternal(int midiNote, float rawVelocity, bool isReleaseTrig, bool isArp) {
        refreshAudioSnapshotNonBlocking();
        if (!audioCachedSnapshot || audioCachedSnapshot->zones.empty()) return;

        float shapedVel = shapeVelocityCurve(rawVelocity, getParameter(kParamVelCurve),
                                             getParameter(kParamVelSCurve) > 0.5f);
        int activeArt = getActiveArticulation();
        int velInt = std::max(1, std::min(127, static_cast<int>(shapedVel * 127.0f)));
        constexpr int kVelXfadeMargin = 12;

        struct Cand {
            std::shared_ptr<SampleZone> z;
            float weight;
        };
        std::array<Cand, 24> candidates;
        int candCount = 0;

        for (const auto& z : audioCachedSnapshot->zones) {
            if (z->articulation != activeArt || z->isPurged) continue;
            if (z->releaseTrigger != isReleaseTrig) continue;
            if (midiNote < z->lowKey || midiNote > z->highKey) continue;

            int margin = z->velXfade ? kVelXfadeMargin : 0;
            if (velInt >= z->lowVel - margin && velInt <= z->highVel + margin) {
                float w = 1.0f;
                if (z->velXfade) {
                    if (velInt < z->lowVel && margin > 0) {
                        float t = static_cast<float>(velInt - (z->lowVel - margin)) / static_cast<float>(margin);
                        w = std::sin(std::max(0.0f, std::min(1.0f, t)) * static_cast<float>(kPi) * 0.5f);
                    } else if (velInt > z->highVel && margin > 0) {
                        float t = static_cast<float>((z->highVel + margin) - velInt) / static_cast<float>(margin);
                        w = std::sin(std::max(0.0f, std::min(1.0f, t)) * static_cast<float>(kPi) * 0.5f);
                    }
                }
                if (candCount < 24 && w > 0.02f) candidates[candCount++] = { z, w };
            }
        }

        if (candCount == 0 && !isReleaseTrig) {
            for (const auto& z : audioCachedSnapshot->zones) {
                if (!z->isPurged && !z->releaseTrigger && midiNote >= z->lowKey && midiNote <= z->highKey) {
                    if (candCount < 24) candidates[candCount++] = { z, 1.0f };
                }
            }
        }
        if (candCount == 0) return;

        // Smart Round Robin Selection (0=Cycle, 1=Random No-Repeat, 2=Auto Fake-RR)
        int rrMode = static_cast<int>(std::round(getParameter(kParamRrMode) * 2.0f));
        int rrStep = rrCounter[midiNote & 127]++;
        int pickIdx = rrStep % candCount;
        if (rrMode == 1 && candCount > 1) {
            int r = static_cast<int>((nextRandBipolar() * 0.5f + 0.5f) * candCount) % candCount;
            if (r == lastRrZoneIdx[midiNote & 127]) r = (r + 1) % candCount;
            pickIdx = r;
        }
        lastRrZoneIdx[midiNote & 127] = pickIdx;

        auto chosenZone = candidates[pickIdx].z;
        float xfadeWeight = candidates[pickIdx].weight;

        // Pro Fake RR: Neighbor-Zone Borrowing or micro variations when single sample
        double neighborSemitoneShift = 0.0;
        bool useFakeRR = (getParameter(kParamFakeRR) > 0.5f) || (rrMode == 2 && candCount == 1);
        float rrDepth = getParameter(kParamFakeRrDepth);
        if (useFakeRR && candCount > 1 && (rrStep % 3) != 0) {
            int altIdx = (pickIdx + 1) % candCount;
            auto altZone = candidates[altIdx].z;
            int shift = chosenZone->rootKey - altZone->rootKey;
            if (std::abs(shift) <= 3) {
                chosenZone = altZone;
                neighborSemitoneShift = static_cast<double>(shift);
            }
        }

        int pbMode = static_cast<int>(std::round(getParameter(kParamPlaybackMode) * 2.0f));
        bool isOneShot = isReleaseTrig || (getParameter(kParamOneShot) > 0.5f) || (pbMode == 1);
        bool isLegato = (!isOneShot) && (!isArp) && (pbMode == 2);
        int chokeGrp = (chosenZone->chokeGroup > 0)
            ? chosenZone->chokeGroup
            : static_cast<int>(std::round(getParameter(kParamChokeGroup) * 4.0f));

        if (chokeGrp > 0) {
            for (int i = 0; i < kMaxVoices; ++i) {
                if (voices[i].active && voices[i].chokeGroup == chokeGrp) {
                    voices[i].releasing = true;
                    voices[i].oneShot = false;
                }
            }
        }

        int maxV = getMaxVoicesLimit();

        int slot = -1;
        int quietestRelSlot = -1;
        float quietestRelGain = 1e9f;
        int oldestSlot = 0;
        uint64_t oldestAge = UINT64_MAX;
        int prevLegatoSlot = -1;

        for (int i = 0; i < maxV; ++i) {
            if (!voices[i].active) {
                if (slot < 0) slot = i;
            } else {
                if (isLegato && !voices[i].releasing) prevLegatoSlot = i;
                if (voices[i].releasing && voices[i].envGain < quietestRelGain) {
                    quietestRelGain = voices[i].envGain;
                    quietestRelSlot = i;
                }
                if (voices[i].age < oldestAge) {
                    oldestAge = voices[i].age;
                    oldestSlot = i;
                }
            }
        }
        if (slot < 0) slot = (quietestRelSlot >= 0) ? quietestRelSlot : oldestSlot;

        Voice& v = voices[slot];
        v.active = true;
        v.releasing = false;
        v.oneShot = isOneShot;
        v.isArpVoice = isArp;
        v.chokeGroup = chokeGrp;
        v.midiNote = midiNote;
        v.velocity = std::max(0.05f, shapedVel);
        v.xfadeWeight = xfadeWeight;
        v.age = ++voiceAgeCounter;
        v.zone = chosenZone;
        v.targetBus = (chosenZone->outputBus >= 0) ? chosenZone->outputBus : getArtOutputBus(chosenZone->articulation);
        v.playDir = chosenZone->reverse ? -1 : 1;
        v.resetStreamState();
        v.filterL.reset();
        v.filterR.reset();

        double rrCents = 0.0;
        float rrJitterMs = 0.0f;
        float rrPan = 0.0f;
        if (useFakeRR) {
            float r1 = nextRandBipolar();
            float r2 = nextRandBipolar();
            float r3 = nextRandBipolar();
            rrCents = static_cast<double>(r1) * (4.0 * rrDepth);
            rrJitterMs = (r2 * 0.5f + 0.5f) * (2.5f * rrDepth);
            rrPan = r3 * (0.09f * rrDepth);
            v.rrCutoffMul = 1.0f + r1 * (0.08f * rrDepth);
        } else {
            v.rrCutoffMul = 1.0f;
        }

        // Per-zone Gain + Pan + Phase Invert + Fake RR Pan
        float zGain = std::pow(10.0f, chosenZone->gainDb / 20.0f) * (chosenZone->phaseInvert ? -1.0f : 1.0f);
        float effPan = std::max(-1.0f, std::min(1.0f, chosenZone->pan + rrPan));
        float pAng = (effPan * 0.5f + 0.5f) * static_cast<float>(kPi) * 0.5f;
        v.zoneGainL = zGain * std::cos(pAng) * 1.4142135f;
        v.zoneGainR = zGain * std::sin(pAng) * 1.4142135f;

        // Tightness + Sample Start Modulation (S.MOD) + Fake RR Jitter
        float tightMs = getParameter(kParamTightness) * 120.0f + rrJitterMs;
        bool useFakeVel = (getParameter(kParamFakeVel) > 0.5f);
        uint32_t startF = chosenZone->startOffsetFrames;
        if (chosenZone->startModFrames > 0) {
            // Hard velocity jumps deeper toward S.MOD for immediate transient punch
            startF += static_cast<uint32_t>(v.velocity * static_cast<float>(chosenZone->startModFrames));
        }
        startF += static_cast<uint32_t>((tightMs * 0.001) * chosenZone->sampleRate);

        uint32_t endF = (chosenZone->endOffsetFrames > 32 && chosenZone->endOffsetFrames <= chosenZone->totalFrames)
                        ? chosenZone->endOffsetFrames : chosenZone->totalFrames;
        if (startF + 64 >= endF) startF = chosenZone->startOffsetFrames;

        if (chosenZone->reverse) {
            v.playPos = static_cast<double>(endF - 2);
        } else {
            v.playPos = static_cast<double>(startF);
        }

        double semitones = static_cast<double>(midiNote - chosenZone->rootKey) + neighborSemitoneShift
                         + (static_cast<double>(chosenZone->tuneCents) + rrCents) / 100.0;
        double ratio = (static_cast<double>(chosenZone->sampleRate) / hostSampleRate) * std::pow(2.0, semitones / 12.0);
        v.basePitchRatio = ratio;
        v.targetPitchMul = 1.0;

        if (isLegato && prevLegatoSlot >= 0) {
            float glideSec = 0.005f + getParameter(kParamGlideMs) * 0.295f;
            float glideSamples = std::max(16.0f, static_cast<float>(hostSampleRate * glideSec));
            v.glideCoeff = std::exp(-1.0 / glideSamples);
            double prevRatio = voices[prevLegatoSlot].basePitchRatio * voices[prevLegatoSlot].curPitchMul;
            v.curPitchMul = (ratio > 1e-9) ? (prevRatio / ratio) : 1.0;
            v.envGain = std::max(0.45f, voices[prevLegatoSlot].envGain);
            voices[prevLegatoSlot].active = false;
        } else {
            v.curPitchMul = 1.0;
            v.glideCoeff = 1.0;
            v.envGain = 0.0f;
        }

        float velPunch = useFakeVel ? (v.velocity * getParameter(kParamVelPunchAmt)) : 0.0f;
        if (isOneShot || activeArt == 1 || activeArt == 2 || activeArt == 3) {
            v.velPitchSemis = velPunch * 0.35f;
            v.velPitchDecay = std::exp(-1.0f / std::max(32.0f, static_cast<float>(hostSampleRate * 0.022)));
        } else {
            v.velPitchSemis = 0.0f;
            v.velPitchDecay = 1.0f;
        }

        float attSec = 0.002f + getParameter(kParamEnvAttack) * 1.498f;
        if (useFakeVel && !isOneShot) attSec *= (1.35f - 0.5f * v.velocity);
        v.attackInc = 1.0f / std::max(12.0f, static_cast<float>(hostSampleRate * attSec));
        v.holdSamplesRemaining = static_cast<uint32_t>(getParameter(kParamEnvHold) * 0.5f * hostSampleRate);
        v.decayTarget = std::max(0.05f, getParameter(kParamEnvSustain));
        float decSec = 0.005f + getParameter(kParamEnvDecay) * 1.995f;
        v.decayCoeff = std::exp(-4.6f / std::max(32.0f, static_cast<float>(hostSampleRate * decSec)));
        v.envStage = 0;

        if (!chosenZone->isFullyInRam) {
            uint32_t reqF = chosenZone->reverse
                ? ((endF > kStreamChunkFrames) ? (endF - kStreamChunkFrames) : 0)
                : std::max(chosenZone->preloadedFrames, startF);
            if (reqF < chosenZone->totalFrames) {
                v.reqStartFrame[0].store(reqF, std::memory_order_relaxed);
                v.chunkRequested[0].store(true, std::memory_order_release);
            }
        }
    }

    inline float nextRandBipolar() {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return (static_cast<float>(rngState & 0xFFFF) / 32767.5f) - 1.0f;
    }

    inline void setNoteBit(int note, bool on) {
        int word = note >> 6;
        uint64_t bit = 1ULL << (note & 63);
        if (on) activeNoteMask[word].fetch_or(bit, std::memory_order_relaxed);
        else activeNoteMask[word].fetch_and(~bit, std::memory_order_relaxed);
    }

    static inline float softClip(float x) {
        if (x > 0.95f) return 0.95f + 0.05f * std::tanh((x - 0.95f) * 20.0f);
        if (x < -0.95f) return -0.95f + 0.05f * std::tanh((x + 0.95f) * 20.0f);
        return x;
    }

    void retireSnapshotLocked(const std::shared_ptr<ZoneSnapshot>& oldSnap) {
        if (oldSnap) retiredSnapshots.push_back({ oldSnap, std::chrono::steady_clock::now() });
    }

    void refreshAudioSnapshotNonBlocking() {
        uint64_t g = snapshotGen.load(std::memory_order_acquire);
        if (g == audioSnapshotGen) return;
        std::unique_lock<std::mutex> lock(zoneMutex, std::try_to_lock);
        if (lock.owns_lock() && currentSnapshot) {
            audioCachedSnapshot = currentSnapshot;
            audioSnapshotGen = g;
        }
    }

    static inline float cubicHermite(float ym1, float y0, float y1, float y2, float t) {
        float c0 = y0;
        float c1 = 0.5f * (y1 - ym1);
        float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    inline float sampleFromBuffer(const int16_t* d, uint32_t maxFrames, uint16_t ch, int chOffset,
                                  uint32_t idx0, float frac, bool useCubic) const {
        constexpr float kInv32768 = 1.0f / 32768.0f;
        uint32_t i0 = std::min(maxFrames - 1, idx0);
        uint32_t i1 = std::min(maxFrames - 1, idx0 + 1);
        float y0 = static_cast<float>(d[i0 * ch + chOffset]) * kInv32768;
        float y1 = static_cast<float>(d[i1 * ch + chOffset]) * kInv32768;
        if (!useCubic || maxFrames < 4) {
            return y0 + frac * (y1 - y0);
        }
        uint32_t im1 = (idx0 > 0) ? std::min(maxFrames - 1, idx0 - 1) : 0;
        uint32_t i2 = std::min(maxFrames - 1, idx0 + 2);
        float ym1 = static_cast<float>(d[im1 * ch + chOffset]) * kInv32768;
        float y2 = static_cast<float>(d[i2 * ch + chOffset]) * kInv32768;
        return cubicHermite(ym1, y0, y1, y2, frac);
    }

    inline void readLoopWrapSample(const SampleZone& z, uint32_t frameIdx, float frac, bool useCubic,
                                   float& outL, float& outR) {
        uint16_t ch = z.numChannels;
        if (frameIdx + 2 < z.preloadedFrames) {
            const int16_t* d = z.preloadData.data();
            outL = sampleFromBuffer(d, z.preloadedFrames, ch, 0, frameIdx, frac, useCubic);
            outR = (ch == 2) ? sampleFromBuffer(d, z.preloadedFrames, ch, 1, frameIdx, frac, useCubic) : outL;
            return;
        }
        if (frameIdx >= z.loopStart && (frameIdx - z.loopStart) + 2 < z.loopCacheFrames) {
            uint32_t rel = frameIdx - z.loopStart;
            const int16_t* d = z.loopCacheData.data();
            outL = sampleFromBuffer(d, z.loopCacheFrames, ch, 0, rel, frac, useCubic);
            outR = (ch == 2) ? sampleFromBuffer(d, z.loopCacheFrames, ch, 1, rel, frac, useCubic) : outL;
            return;
        }
        outL = outR = 0.0f;
    }

    inline void readVoiceSample(Voice& v, const SampleZone& z, uint32_t idx0, float frac, bool useCubic,
                                float& outL, float& outR) {
        uint16_t ch = z.numChannels;
        uint32_t idx1 = std::min(z.totalFrames - 1, idx0 + 1);

        if (idx1 + 1 < z.preloadedFrames) {
            const int16_t* d = z.preloadData.data();
            outL = sampleFromBuffer(d, z.preloadedFrames, ch, 0, idx0, frac, useCubic);
            outR = (ch == 2) ? sampleFromBuffer(d, z.preloadedFrames, ch, 1, idx0, frac, useCubic) : outL;

            if (!z.isFullyInRam && v.playDir > 0 && idx0 + (kStreamChunkFrames / 2) >= z.preloadedFrames) {
                if (!v.chunkReady[0].load(std::memory_order_acquire) &&
                    !v.chunkRequested[0].load(std::memory_order_relaxed)) {
                    v.reqStartFrame[0].store(z.preloadedFrames, std::memory_order_relaxed);
                    v.chunkRequested[0].store(true, std::memory_order_release);
                }
            }
            return;
        }

        if (z.hasLoop && z.loopCacheFrames > 2 && idx0 >= z.loopStart && (idx1 - z.loopStart) + 1 < z.loopCacheFrames) {
            uint32_t rel = idx0 - z.loopStart;
            const int16_t* d = z.loopCacheData.data();
            outL = sampleFromBuffer(d, z.loopCacheFrames, ch, 0, rel, frac, useCubic);
            outR = (ch == 2) ? sampleFromBuffer(d, z.loopCacheFrames, ch, 1, rel, frac, useCubic) : outL;

            uint32_t afterCache = z.loopStart + z.loopCacheFrames;
            if (afterCache < z.totalFrames && rel > z.loopCacheFrames / 2 && v.playDir > 0) {
                if (!v.chunkRequested[0].load(std::memory_order_relaxed) &&
                    (!v.chunkReady[0].load(std::memory_order_acquire) ||
                     v.chunkStart[0].load(std::memory_order_relaxed) != afterCache)) {
                    v.chunkReady[0].store(false, std::memory_order_release);
                    v.reqStartFrame[0].store(afterCache, std::memory_order_relaxed);
                    v.chunkRequested[0].store(true, std::memory_order_release);
                }
            }
            return;
        }

        for (int b = 0; b < 2; ++b) {
            if (v.chunkReady[b].load(std::memory_order_acquire)) {
                uint32_t cStart = v.chunkStart[b].load(std::memory_order_relaxed);
                uint32_t cLen = v.chunkValidFrames[b].load(std::memory_order_relaxed);
                if (idx0 >= cStart && idx0 < cStart + cLen) {
                    uint32_t local0 = idx0 - cStart;
                    const int16_t* d = v.streamBuf[b].data();
                    outL = sampleFromBuffer(d, cLen, ch, 0, local0, frac, useCubic);
                    outR = (ch == 2) ? sampleFromBuffer(d, cLen, ch, 1, local0, frac, useCubic) : outL;

                    int other = 1 - b;
                    if (v.playDir > 0) {
                        uint32_t nextStart = cStart + kStreamChunkFrames;
                        if (z.hasLoop && nextStart >= z.loopEnd) nextStart = z.loopStart + z.loopCacheFrames;
                        if (local0 > kStreamChunkFrames / 2 && nextStart < z.totalFrames) {
                            uint32_t oStart = v.chunkStart[other].load(std::memory_order_relaxed);
                            if ((!v.chunkReady[other].load(std::memory_order_acquire) || oStart != nextStart) &&
                                !v.chunkRequested[other].load(std::memory_order_relaxed)) {
                                v.chunkReady[other].store(false, std::memory_order_release);
                                v.reqStartFrame[other].store(nextStart, std::memory_order_relaxed);
                                v.chunkRequested[other].store(true, std::memory_order_release);
                            }
                        }
                    } else if (cStart > 0 && local0 < kStreamChunkFrames / 2) {
                        uint32_t prevStart = (cStart > kStreamChunkFrames) ? (cStart - kStreamChunkFrames) : 0;
                        uint32_t oStart = v.chunkStart[other].load(std::memory_order_relaxed);
                        if ((!v.chunkReady[other].load(std::memory_order_acquire) || oStart != prevStart) &&
                            !v.chunkRequested[other].load(std::memory_order_relaxed)) {
                            v.chunkReady[other].store(false, std::memory_order_release);
                            v.reqStartFrame[other].store(prevStart, std::memory_order_relaxed);
                            v.chunkRequested[other].store(true, std::memory_order_release);
                        }
                    }
                    return;
                }
            }
        }

        if (!v.chunkRequested[0].load(std::memory_order_relaxed)) {
            uint32_t req = (v.playDir < 0 && idx0 > kStreamChunkFrames / 2) ? (idx0 - kStreamChunkFrames / 2) : idx0;
            v.chunkReady[0].store(false, std::memory_order_release);
            v.reqStartFrame[0].store(req, std::memory_order_relaxed);
            v.chunkRequested[0].store(true, std::memory_order_release);
        }
        outL = outR = 0.0f;
    }

    void recalculateKeyRanges(std::vector<std::shared_ptr<SampleZone>>& zones, int art) {
        std::vector<int> roots;
        for (const auto& z : zones) {
            if (z->articulation == art) roots.push_back(z->rootKey);
        }
        if (roots.empty()) return;
        std::sort(roots.begin(), roots.end());
        roots.erase(std::unique(roots.begin(), roots.end()), roots.end());

        for (auto& z : zones) {
            if (z->articulation != art) continue;
            auto it = std::find(roots.begin(), roots.end(), z->rootKey);
            size_t idx = static_cast<size_t>(std::distance(roots.begin(), it));
            if (roots.size() == 1) {
                z->lowKey = 0;
                z->highKey = 127;
            } else {
                z->lowKey = (idx == 0) ? 0 : (roots[idx - 1] + roots[idx]) / 2 + 1;
                z->highKey = (idx + 1 == roots.size()) ? 127 : (roots[idx] + roots[idx + 1]) / 2;
            }
        }
    }

    void recalculateRamStats(const std::shared_ptr<ZoneSnapshot>& snap) {
        size_t totalBytes = sizeof(Voice) * kMaxVoices;
        if (snap) {
            for (const auto& z : snap->zones) totalBytes += z->ramBytes();
        }
        ramMegabytesMeter.store(static_cast<float>(totalBytes) / (1024.0f * 1024.0f), std::memory_order_relaxed);
    }

    void startDfdThread() {
        dfdRunning.store(true, std::memory_order_release);
        dfdThread = std::thread([this]() {
            std::vector<uint8_t> rawTmp(kStreamChunkFrames * 8);
            std::unordered_map<std::string, std::unique_ptr<std::ifstream>> fileCache;
            uint64_t localCacheGen = 0;
            auto lastGcTime = std::chrono::steady_clock::now();

            while (dfdRunning.load(std::memory_order_acquire)) {
                uint64_t curGen = fileCacheGen.load(std::memory_order_acquire);
                if (curGen != localCacheGen) {
                    fileCache.clear();
                    localCacheGen = curGen;
                }

                bool didWork = false;
                for (int i = 0; i < kMaxVoices; ++i) {
                    Voice& v = voices[i];
                    if (!v.active) continue;
                    auto z = v.zone;
                    if (!z || z->isFullyInRam || z->isPurged) continue;

                    for (int b = 0; b < 2; ++b) {
                        if (v.chunkRequested[b].load(std::memory_order_acquire)) {
                            uint32_t startF = v.reqStartFrame[b].load(std::memory_order_relaxed);
                            if (startF < z->totalFrames) {
                                uint32_t framesToRead = std::min(kStreamChunkFrames, z->totalFrames - startF);
                                uint32_t bytesPerFrame = z->numChannels * (z->bitsPerSample / 8);
                                size_t byteCount = framesToRead * bytesPerFrame;
                                if (rawTmp.size() < byteCount) rawTmp.resize(byteCount);

                                auto it = fileCache.find(z->filePath);
                                if (it == fileCache.end()) {
                                    if (fileCache.size() >= 32) fileCache.clear();
                                    auto fs = std::make_unique<std::ifstream>(utf8ToPath(z->filePath), std::ios::binary);
                                    if (fs->is_open()) {
                                        it = fileCache.emplace(z->filePath, std::move(fs)).first;
                                    }
                                }

                                if (it != fileCache.end() && it->second && it->second->is_open()) {
                                    auto& f = *it->second;
                                    f.clear();
                                    f.seekg(static_cast<std::streamoff>(z->dataOffset) +
                                            static_cast<std::streamoff>(startF) * bytesPerFrame);
                                    if (f.read(reinterpret_cast<char*>(rawTmp.data()), byteCount)) {
                                        decodeWavBytesToInt16(rawTmp.data(), v.streamBuf[b].data(), framesToRead,
                                                              z->numChannels, z->bitsPerSample, z->audioFormat);
                                        v.chunkStart[b].store(startF, std::memory_order_relaxed);
                                        v.chunkValidFrames[b].store(framesToRead, std::memory_order_relaxed);
                                        v.chunkReady[b].store(true, std::memory_order_release);
                                    }
                                }
                            }
                            v.chunkRequested[b].store(false, std::memory_order_release);
                            didWork = true;
                        }
                    }
                }

                auto now = std::chrono::steady_clock::now();
                if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastGcTime).count() > 250) {
                    lastGcTime = now;
                    std::lock_guard<std::mutex> lock(zoneMutex);
                    retiredSnapshots.erase(
                        std::remove_if(retiredSnapshots.begin(), retiredSnapshots.end(),
                            [&](const RetiredEntry& e) {
                                return e.snap.use_count() == 1 &&
                                       std::chrono::duration_cast<std::chrono::milliseconds>(now - e.retiredAt).count() > 500;
                            }),
                        retiredSnapshots.end());
                }

                if (!didWork) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            }
        });
    }

    void stopDfdThread() {
        dfdRunning.store(false, std::memory_order_release);
        if (dfdThread.joinable()) dfdThread.join();
    }

    struct RetiredEntry {
        std::shared_ptr<ZoneSnapshot> snap;
        std::chrono::steady_clock::time_point retiredAt;
    };

    double hostSampleRate = 44100.0;
    uint64_t voiceAgeCounter = 0;
    uint32_t rrCounter[128]{};
    int lastRrZoneIdx[128]{};
    float heldNoteVel[128]{};
    uint32_t rngState = 0x9E3779B9u;

    // Arp state
    double arpSampleAccum = 0.0;
    int arpStepIdx = 0;
    int arpActiveNote = -1;
    std::atomic<int> currentArpStepMeter{ 0 };

    std::atomic<float> params[kParamCount];
    ParamSmoother smoothers[kParamCount];
    std::atomic<int> artOutputBus[kNumArticulations];
    std::atomic<int> micOutputBus[4];
    std::atomic<bool> micMute[4];
    std::atomic<bool> micSolo[4];
    std::atomic<float> arpSteps[16];

    std::atomic<bool> panicPending{ false };
    std::atomic<int> activeVoicesMeter{ 0 };
    std::atomic<float> cpuPercentMeter{ 0.0f };
    std::atomic<float> ramMegabytesMeter{ 4.0f };
    std::atomic<float> meterPeakL{ 0.0f };
    std::atomic<float> meterPeakR{ 0.0f };
    std::atomic<int> lastMidiNoteMeter{ 60 };
    std::atomic<int> lastMidiVelMeter{ 100 };
    std::atomic<float> playheadNormMeter{ -1.0f };
    std::atomic<uint64_t> activeNoteMask[2]{ 0, 0 };

    std::unique_ptr<Voice[]> voices;
    ProFakeMicBus fakeMicBus;
    ThreeBandEQ threeBandEq;
    FdnScoringReverb fdnReverb;
    SimpleSVF toneTiltSVF[2];
    float dcPrevInL[kMaxOutputBuses]{}, dcPrevOutL[kMaxOutputBuses]{};
    float dcPrevInR[kMaxOutputBuses]{}, dcPrevOutR[kMaxOutputBuses]{};
    float tapeLpL = 0.0f, tapeLpR = 0.0f;

    mutable std::mutex zoneMutex;
    DesignLayoutState designState;
    std::shared_ptr<ZoneSnapshot> currentSnapshot;
    std::shared_ptr<ZoneSnapshot> audioCachedSnapshot;
    std::vector<RetiredEntry> retiredSnapshots;
    std::atomic<uint64_t> snapshotGen{ 0 };
    uint64_t audioSnapshotGen = 0;
    std::atomic<uint64_t> fileCacheGen{ 0 };
    std::string lastStatusMessage = "Drop .WAV or .kortex files anywhere | Creator Mode";

    std::atomic<bool> dfdRunning{ false };
    std::thread dfdThread;
};

Steinberg::IPlugView* createKortexEditor(Steinberg::Vst::EditController* controller, SamplerEngine* engine);

} // namespace Kortex
