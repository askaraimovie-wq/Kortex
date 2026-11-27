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
#define KORTEX_VERSION_STR "1.1.0"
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
static constexpr uint32_t kPreloadFrames = 32768;     // ~64 KB mono / ~128 KB stereo in 16-bit
static constexpr uint32_t kLoopCacheFrames = 8192;    // Dedicated click-free loop wrap cache
static constexpr uint32_t kStreamChunkFrames = 8192;  // 8192 frames reduces Windows disk I/O overhead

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

    // Pro Toggles (Main & Edit)
    kParamEcoMode = 9,      // 0 = 64 voices + Cubic, 1 = 24 voices + Fast Linear
    kParamPurge = 10,       // Trigger: Purge unused articulations from RAM
    kParamPanic = 11,       // Trigger: Kill all active voices
    kParamFakeRR = 12,       // Pro Fake RR (Neighbor + EQ + Phase/Start)
    kParamFakeVel = 13,      // Pro Fake Velocity (Harmonics + Filter + Pitch Punch)
    kParamOneShot = 14,     // Universal One-Shot mode (Percussion / Foley)
    kParamCubicInterp = 15,  // 4-Point Cubic Hermite Interpolation toggle

    // Mix Page: Pro Fake Mic (C, T, A, O) + Easy Mix
    kParamMicC = 16,        // Close Mic level (0..1)
    kParamMicT = 17,        // Decca Tree Mic level (0..1)
    kParamMicA = 18,        // Ambient Mic level (0..1)
    kParamMicO = 19,        // Outriggers Mic level (0..1)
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

    kParamCount = 49
};

inline const char* getArticulationName(int idx) {
    static constexpr const char* kNames[kNumArticulations] = {
        "Long", "Short", "Pizz", "Col", "C.Sord", "Trem"
    };
    if (idx < 0 || idx >= kNumArticulations) return "Long";
    return kNames[idx];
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
    float dB = -60.0f + std::pow(norm, 0.65f) * 66.0f; // -60 dB to +6 dB
    return std::pow(10.0f, dB / 20.0f);
}

inline float normToFaderDb(float norm) {
    if (norm <= 0.002f) return -100.0f;
    return -60.0f + std::pow(norm, 0.65f) * 66.0f;
}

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

    uint32_t sampleRate = 44100;
    uint16_t numChannels = 1;
    uint16_t bitsPerSample = 16;
    uint16_t audioFormat = 1;
    uint32_t dataOffset = 0;
    uint32_t totalFrames = 0;

    // Non-destructive edit offsets (frames)
    uint32_t startOffsetFrames = 0;
    uint32_t endOffsetFrames = 0; // 0 means until totalFrames

    // Edison smpl loop points + click-free loop wrap cache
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

    // 16 KB Peak Cache (4096 int16 min/max pairs = 16,384 bytes!)
    std::vector<int16_t> peakCache16K;
    std::array<uint8_t, 128> miniPeaks{};

    size_t ramBytes() const {
        return (preloadData.size() + loopCacheData.size() + peakCache16K.size()) * sizeof(int16_t) + miniPeaks.size();
    }
};

struct ZoneSnapshot {
    std::vector<std::shared_ptr<SampleZone>> zones;
};

// One-pole parameter smoother for zipper-free real-time automation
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

// Zero-Delay Feedback SVF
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

// 3-Band Musical EQ (Low Shelf @ 140Hz, Mid Peaking @ 1.4kHz, High Air Shelf @ 8.5kHz)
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

// Pro Fake Mic Bus (C = Close, T = Tree, A = Ambient, O = Outriggers) on Shared Bus
class ProFakeMicBus {
public:
    void prepare(double sr) {
        sampleRate = std::max(8000.0, sr);
        int maxDel = std::max(256, static_cast<int>(sr * 0.065)); // up to 65ms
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

    inline void processSample(float inL, float inR, float& outL, float& outR,
                              float gC, float gT, float gA, float gO, float bassSafe) {
        int bufLen = static_cast<int>(delT_L.size());
        if (bufLen <= 2) { outL = inL; outR = inR; return; }

        int dT = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.011))); // 11 ms Tree
        int dA = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.028))); // 28 ms Ambient
        int dOL = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.016)));
        int dOR = std::min(bufLen - 1, std::max(1, static_cast<int>(sampleRate * 0.021)));

        int rT = (idx - dT + bufLen) % bufLen;
        int rA = (idx - dA + bufLen) % bufLen;
        int rOL = (idx - dOL + bufLen) % bufLen;
        int rOR = (idx - dOR + bufLen) % bufLen;

        // Read delayed taps
        float tL = delT_L[rT] * 0.72f + delT_R[rT] * 0.28f;
        float tR = delT_R[rT] * 0.72f + delT_L[rT] * 0.28f;

        float aL = delA_L[rA];
        float aR = delA_R[rA];

        float oL = delO_L[rOL];
        float oR = delO_R[rOR];

        // Write current input into delay lines
        delT_L[idx] = inL + 1e-20f; delT_R[idx] = inR + 1e-20f;
        delA_L[idx] = inL + 1e-20f; delA_R[idx] = inR + 1e-20f;
        delO_L[idx] = inL + 1e-20f; delO_R[idx] = inR + 1e-20f;
        if (++idx >= bufLen) idx = 0;

        // C (Close): subtle low-mid warmth @ 190 Hz
        float cL = inL, cR = inR;
        if (gC > 0.0001f) {
            float gW = std::tan(static_cast<float>(kPi) * std::min(0.45f, 190.0f / static_cast<float>(sampleRate)));
            float lpL, hpL, lpR, hpR;
            closeWarmSVF[0].process(inL, gW, 1.3f, lpL, hpL);
            closeWarmSVF[1].process(inR, gW, 1.3f, lpR, hpR);
            cL = inL + lpL * 0.22f;
            cR = inR + lpR * 0.22f;
        }

        // A (Ambient): air absorption LPF @ 6.2 kHz
        if (gA > 0.0001f) {
            float gAir = std::tan(static_cast<float>(kPi) * std::min(0.45f, 6200.0f / static_cast<float>(sampleRate)));
            float lpL, hpL, lpR, hpR;
            ambAirSVF[0].process(aL, gAir, 1.41f, lpL, hpL);
            ambAirSVF[1].process(aR, gAir, 1.41f, lpR, hpR);
            aL = lpL;
            aR = lpR;
        }

        // Mix C + T + A + O
        float mixL = cL * gC + tL * gT + aL * gA + oL * gO;
        float mixR = cR * gC + tR * gT + aR * gA + oR * gO;

        // Bass-Safe anchor keeps sub/low-end centered even with wide T/A/O mics
        if (bassSafe > 0.01f) {
            float gSub = std::min(0.25f, 160.0f / static_cast<float>(sampleRate));
            bassAnchorL += gSub * (mixL - bassAnchorL);
            bassAnchorR += gSub * (mixR - bassAnchorR);
            float subMono = (bassAnchorL + bassAnchorR) * 0.5f;
            mixL += (subMono - bassAnchorL) * bassSafe;
            mixR += (subMono - bassAnchorR) * bassSafe;
        }

        outL = mixL;
        outR = mixR;
    }

private:
    double sampleRate = 44100.0;
    std::vector<float> delT_L, delT_R, delA_L, delA_R, delO_L, delO_R;
    int idx = 0;
    SimpleSVF closeWarmSVF[2], ambAirSVF[2];
    float bassAnchorL = 0.0f, bassAnchorR = 0.0f;
};

// 8-Line Feedback Delay Network (FDN) Scoring Stage Reverb (Low-CPU, no metallic ring)
class FdnScoringReverb {
public:
    void prepare(double sr) {
        sampleRate = std::max(8000.0, sr);
        double scale = sampleRate / 44100.0;
        static constexpr int kDelays[8] = { 1087, 1259, 1451, 1663, 1901, 2153, 2423, 2719 };
        int maxPre = std::max(32, static_cast<int>(sampleRate * 0.12)); // up to 120ms pre-delay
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

        // Fast 8x8 Hadamard mixing matrix (orthogonal, energy-preserving, 0 multiplications!)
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

// Parse WAV headers, Edison smpl loop points, preload DFD start + Loop cache + 16 KB Peak Cache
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

    // 2. Loop wrap RAM cache for glitch-free Edison looping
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

    // 3. Build 16 KB Peak Cache (4096 min/max pairs) + 128-point mini preview
    static constexpr int kPeakPairs = 4096; // 4096 * 2 * 2 bytes = 16,384 bytes (16 KB)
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
        // Sample across file in 64 strides for fast low-CPU peak cache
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
    int midiNote = 60;
    int chokeGroup = 0;
    float velocity = 1.0f;
    uint64_t age = 0;

    std::shared_ptr<SampleZone> zone;
    double playPos = 0.0;
    double basePitchRatio = 1.0;

    // Legato glide state
    double curPitchMul = 1.0;
    double targetPitchMul = 1.0;
    double glideCoeff = 1.0;

    // Velocity pitch punch envelope (percussion/short hits)
    float velPitchSemis = 0.0f;
    float velPitchDecay = 0.995f;

    // AHDSR envelope state
    int envStage = 0; // 0 = Attack, 1 = Hold, 2 = Decay/Sustain, 3 = Release
    float envGain = 0.0f;
    float attackInc = 0.01f;
    uint32_t holdSamplesRemaining = 0;
    float decayTarget = 1.0f;
    float decayCoeff = 0.999f;

    // Pro Fake RR micro variations (0 MB RAM)
    float rrPanL = 1.0f;
    float rrPanR = 1.0f;
    float rrCutoffMul = 1.0f;
    float rrEqMidDb = 0.0f;

    // Per-voice Dynamics + Fake Velocity filter & harmonic drive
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
    SamplerEngine() {
        params[kParamDynamics].store(0.85f);
        params[kParamExpression].store(1.00f);
        params[kParamSuperDial].store(0.50f);
        params[kParamTightness].store(0.00f);
        params[kParamRelease].store(0.30f);
        params[kParamTune].store(0.50f);
        params[kParamMasterPan].store(0.50f);
        params[kParamMasterVol].store(0.75f); // 0.0 dB
        params[kParamArticulation].store(0.0f);

        params[kParamEcoMode].store(0.0f);
        params[kParamPurge].store(0.0f);
        params[kParamPanic].store(0.0f);
        params[kParamFakeRR].store(1.0f);     // Pro Fake RR ON by default
        params[kParamFakeVel].store(1.0f);    // Pro Fake Velocity ON by default
        params[kParamOneShot].store(0.0f);
        params[kParamCubicInterp].store(1.0f);// 4-point Cubic Hermite ON by default

        // Fake Mic defaults: C, T, A, O active with balanced scoring mix
        params[kParamMicC].store(0.85f);
        params[kParamMicT].store(0.70f);
        params[kParamMicA].store(0.45f);
        params[kParamMicO].store(0.35f);
        params[kParamMicCOn].store(1.0f);
        params[kParamMicTOn].store(1.0f);
        params[kParamMicAOn].store(1.0f);
        params[kParamMicOOn].store(0.0f);
        params[kParamEasyMix].store(0.25f);

        // Studio FX Rack defaults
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

        // Edit Page AHDSR & Playback
        params[kParamEnvAttack].store(0.03f);
        params[kParamEnvHold].store(0.00f);
        params[kParamEnvDecay].store(0.25f);
        params[kParamEnvSustain].store(1.00f);
        params[kParamPlaybackMode].store(0.0f); // 0 = DFD Loop
        params[kParamChokeGroup].store(0.0f);
        params[kParamGlideMs].store(0.15f);
        params[kParamFakeRrDepth].store(0.65f);
        params[kParamVelPunchAmt].store(0.55f);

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

        for (uint32_t i = 0; i < kParamCount; ++i) {
            smoothers[i].setSampleRate(hostSampleRate, 15.0f);
            smoothers[i].snap(getParameter(i));
        }

        dcPrevInL = dcPrevOutL = dcPrevInR = dcPrevOutR = 0.0f;
        tapeLpL = tapeLpR = 0.0f;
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
            tapeLpL = tapeLpR = 0.0f;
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

    void loadFilesAsync(const std::vector<std::string>& paths, bool replaceCurrentArt = false) {
        int targetArt = getActiveArticulation();
        std::thread([this, paths, targetArt, replaceCurrentArt]() {
            loadFilesSync(paths, targetArt, replaceCurrentArt);
        }).detach();
    }

    void loadFilesSync(const std::vector<std::string>& paths, int defaultArt, bool replaceArt = false) {
        std::vector<std::shared_ptr<SampleZone>> newZones;
        for (const auto& p : paths) {
            if (p.size() < 4) continue;
            std::string ext = p.substr(p.size() - 4);
            for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".wav") continue;
            if (auto z = loadWavZone(p, defaultArt)) {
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

        for (int art = 0; art < kNumArticulations; ++art) {
            recalculateKeyRanges(next->zones, art);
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
                    reloaded->lowKey = z->lowKey;
                    reloaded->highKey = z->highKey;
                    reloaded->rootKey = z->rootKey;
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

    bool saveKortexPreset(const std::string& presetPathUtf8) {
        std::filesystem::path pPath = utf8ToPath(presetPathUtf8);
        std::filesystem::path baseDir = pPath.parent_path();
        std::ofstream out(pPath, std::ios::out | std::ios::trunc);
        if (!out.is_open()) return false;

        out << "KORTEX_PRESET_V2\n";
        out << "version=" << KORTEX_VERSION_STR << "\n";
        for (uint32_t i = 0; i < kParamCount; ++i) {
            if (i == kParamPurge || i == kParamPanic) continue;
            out << "param." << i << "=" << getParameter(i) << "\n";
        }

        auto files = getLoadedFileList();
        for (const auto& item : files) {
            std::string storePath = item.first;
            std::error_code ec;
            auto rel = std::filesystem::relative(utf8ToPath(item.first), baseDir, ec);
            if (!ec && !rel.empty() && rel.string().rfind("..", 0) != 0) {
                storePath = "REL:" + pathToUtf8(rel);
            }
            out << "sample=" << item.second << "|" << storePath << "\n";
        }

        std::lock_guard<std::mutex> lock(zoneMutex);
        lastStatusMessage = "Saved preset: " + pathToUtf8(pPath.filename());
        return true;
    }

    bool loadKortexPreset(const std::string& presetPathUtf8) {
        std::filesystem::path pPath = utf8ToPath(presetPathUtf8);
        std::filesystem::path baseDir = pPath.parent_path();
        std::ifstream in(pPath);
        if (!in.is_open()) return false;

        std::string line;
        if (!std::getline(in, line) || line.find("KORTEX_PRESET") == std::string::npos) return false;

        std::vector<std::pair<std::string, int>> toLoad;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("param.", 0) == 0) {
                size_t eq = line.find('=');
                if (eq != std::string::npos) {
                    uint32_t pid = static_cast<uint32_t>(std::stoul(line.substr(6, eq - 6)));
                    float val = std::stof(line.substr(eq + 1));
                    if (pid < kParamCount && pid != kParamPurge && pid != kParamPanic) {
                        setParameter(pid, val);
                    }
                }
            } else if (line.rfind("sample=", 0) == 0) {
                std::string rest = line.substr(7);
                size_t bar = rest.find('|');
                if (bar != std::string::npos) {
                    int art = std::stoi(rest.substr(0, bar));
                    std::string sp = rest.substr(bar + 1);
                    if (sp.rfind("REL:", 0) == 0) {
                        sp = pathToUtf8(baseDir / utf8ToPath(sp.substr(4)));
                    }
                    toLoad.emplace_back(std::move(sp), art);
                }
            }
        }

        clearAllZones();
        for (int art = 0; art < kNumArticulations; ++art) {
            std::vector<std::string> artFiles;
            for (const auto& item : toLoad) {
                if (item.second == art) artFiles.push_back(item.first);
            }
            if (!artFiles.empty()) loadFilesSync(artFiles, art, false);
        }

        std::lock_guard<std::mutex> lock(zoneMutex);
        lastStatusMessage = "Loaded preset: " + pathToUtf8(pPath.filename());
        return true;
    }

    void panicAllVoices() {
        panicPending.store(true, std::memory_order_release);
        activeNoteMask[0].store(0, std::memory_order_relaxed);
        activeNoteMask[1].store(0, std::memory_order_relaxed);
    }

    void noteOn(int midiNote, float velocity) {
        flushPendingPanic();
        if (midiNote < 0 || midiNote > 127) return;
        setNoteBit(midiNote, true);

        // Keyswitches: C0 (24) to F0 (29)
        if (midiNote >= 24 && midiNote < 24 + kNumArticulations) {
            setActiveArticulation(midiNote - 24);
            return;
        }

        refreshAudioSnapshotNonBlocking();
        if (!audioCachedSnapshot || audioCachedSnapshot->zones.empty()) return;

        int activeArt = getActiveArticulation();
        int velInt = std::max(1, std::min(127, static_cast<int>(velocity * 127.0f)));

        std::array<std::shared_ptr<SampleZone>, 24> candidates;
        int candCount = 0;
        for (const auto& z : audioCachedSnapshot->zones) {
            if (z->articulation == activeArt && !z->isPurged &&
                midiNote >= z->lowKey && midiNote <= z->highKey &&
                velInt >= z->lowVel && velInt <= z->highVel) {
                if (candCount < 24) candidates[candCount++] = z;
            }
        }

        if (candCount == 0) {
            for (const auto& z : audioCachedSnapshot->zones) {
                if (!z->isPurged && midiNote >= z->lowKey && midiNote <= z->highKey) {
                    if (candCount < 24) candidates[candCount++] = z;
                }
            }
        }
        if (candCount == 0) return;

        int rrStep = rrCounter[midiNote & 127]++;
        auto chosenZone = candidates[rrStep % candCount];

        // Pro Fake RR: Neighbor-Zone Borrowing when multiple zones exist in articulation
        double neighborSemitoneShift = 0.0;
        bool useFakeRR = (getParameter(kParamFakeRR) > 0.5f);
        float rrDepth = getParameter(kParamFakeRrDepth);
        if (useFakeRR && candCount > 1 && (rrStep % 3) != 0) {
            int altIdx = (rrStep + ((rrStep % 2 == 0) ? 1 : (candCount - 1))) % candCount;
            auto altZone = candidates[altIdx];
            int shift = chosenZone->rootKey - altZone->rootKey;
            if (std::abs(shift) <= 3) {
                chosenZone = altZone;
                neighborSemitoneShift = static_cast<double>(shift);
            }
        }

        int pbMode = static_cast<int>(std::round(getParameter(kParamPlaybackMode) * 2.0f));
        bool isOneShot = (getParameter(kParamOneShot) > 0.5f) || (pbMode == 1);
        bool isLegato = (!isOneShot) && (pbMode == 2);
        int chokeGrp = static_cast<int>(std::round(getParameter(kParamChokeGroup) * 4.0f));

        // Choke Group releases other active voices in same choke group
        if (chokeGrp > 0) {
            for (int i = 0; i < kMaxVoices; ++i) {
                if (voices[i].active && voices[i].chokeGroup == chokeGrp) {
                    voices[i].releasing = true;
                    voices[i].oneShot = false;
                }
            }
        }

        int maxV = (getParameter(kParamEcoMode) > 0.5f) ? kEcoMaxVoices : kMaxVoices;

        // Smart Voice Stealing: 1) Free -> 2) Quietest releasing -> 3) Oldest active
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
        v.chokeGroup = chokeGrp;
        v.midiNote = midiNote;
        v.velocity = std::max(0.05f, velocity);
        v.age = ++voiceAgeCounter;
        v.zone = chosenZone;
        v.resetStreamState();
        v.filterL.reset();
        v.filterR.reset();

        // Pro Fake RR micro-variations (0 MB RAM)
        double rrCents = 0.0;
        float rrJitterMs = 0.0f;
        if (useFakeRR) {
            float r1 = nextRandBipolar();
            float r2 = nextRandBipolar();
            float r3 = nextRandBipolar();
            rrCents = static_cast<double>(r1) * (4.0 * rrDepth);
            rrJitterMs = (r2 * 0.5f + 0.5f) * (2.5f * rrDepth);
            float pan = r3 * (0.09f * rrDepth);
            v.rrPanL = 1.0f - std::max(0.0f, pan);
            v.rrPanR = 1.0f + std::min(0.0f, pan);
            v.rrCutoffMul = 1.0f + r1 * (0.08f * rrDepth);
            v.rrEqMidDb = r2 * (1.5f * rrDepth);
        } else {
            v.rrPanL = v.rrPanR = 1.0f;
            v.rrCutoffMul = 1.0f;
            v.rrEqMidDb = 0.0f;
        }

        // Tightness (0..120ms) + Fake RR jitter + Fake Velocity soft-attack shaping
        float tightMs = getParameter(kParamTightness) * 120.0f + rrJitterMs;
        bool useFakeVel = (getParameter(kParamFakeVel) > 0.5f);
        if (useFakeVel && !isOneShot) {
            // Softer velocity gets slightly softer initial attack offset
            tightMs += (1.0f - v.velocity) * 12.0f;
        }
        uint32_t startOffset = static_cast<uint32_t>((tightMs * 0.001) * chosenZone->sampleRate);
        if (startOffset + 64 >= chosenZone->totalFrames) startOffset = 0;
        v.playPos = static_cast<double>(startOffset);

        double semitones = static_cast<double>(midiNote - chosenZone->rootKey) + neighborSemitoneShift + (rrCents / 100.0);
        double ratio = (static_cast<double>(chosenZone->sampleRate) / hostSampleRate) * std::pow(2.0, semitones / 12.0);
        v.basePitchRatio = ratio;
        v.targetPitchMul = 1.0;

        if (isLegato && prevLegatoSlot >= 0) {
            // Smooth pitch glide without re-triggering harsh bow attack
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

        // Pro Fake Velocity Pitch Punch (percussive/short transient pitch drop)
        float velPunch = useFakeVel ? (v.velocity * getParameter(kParamVelPunchAmt)) : 0.0f;
        if (isOneShot || activeArt == 1 || activeArt == 2 || activeArt == 3) {
            v.velPitchSemis = velPunch * 0.35f; // up to +0.35 semitone transient snap
            v.velPitchDecay = std::exp(-1.0f / std::max(32.0f, static_cast<float>(hostSampleRate * 0.022)));
        } else {
            v.velPitchSemis = 0.0f;
            v.velPitchDecay = 1.0f;
        }

        // AHDSR setup
        float attSec = 0.002f + getParameter(kParamEnvAttack) * 1.498f;
        if (useFakeVel && !isOneShot) attSec *= (1.35f - 0.5f * v.velocity);
        v.attackInc = 1.0f / std::max(12.0f, static_cast<float>(hostSampleRate * attSec));
        v.holdSamplesRemaining = static_cast<uint32_t>(getParameter(kParamEnvHold) * 0.5f * hostSampleRate);
        v.decayTarget = std::max(0.05f, getParameter(kParamEnvSustain));
        float decSec = 0.005f + getParameter(kParamEnvDecay) * 1.995f;
        v.decayCoeff = std::exp(-4.6f / std::max(32.0f, static_cast<float>(hostSampleRate * decSec)));
        v.envStage = 0;

        if (!chosenZone->isFullyInRam) {
            uint32_t reqF = std::max(chosenZone->preloadedFrames, startOffset);
            if (reqF < chosenZone->totalFrames) {
                v.reqStartFrame[0].store(reqF, std::memory_order_relaxed);
                v.chunkRequested[0].store(true, std::memory_order_release);
            }
        }
    }

    void noteOff(int midiNote) {
        if (midiNote < 0 || midiNote > 127) return;
        setNoteBit(midiNote, false);
        for (int i = 0; i < kMaxVoices; ++i) {
            if (voices[i].active && !voices[i].releasing && !voices[i].oneShot && voices[i].midiNote == midiNote) {
                voices[i].releasing = true;
                voices[i].envStage = 3;
            }
        }
    }

    void processBlock(float* outL, float* outR, int numSamples) {
        if (numSamples <= 0) return;
        auto t0 = std::chrono::steady_clock::now();

        flushPendingPanic();
        refreshAudioSnapshotNonBlocking();

        std::memset(outL, 0, sizeof(float) * numSamples);
        std::memset(outR, 0, sizeof(float) * numSamples);

        const bool ecoMode = (getParameter(kParamEcoMode) > 0.5f);
        const bool useCubic = (!ecoMode) && (getParameter(kParamCubicInterp) > 0.5f);
        const bool useFakeVel = (getParameter(kParamFakeVel) > 0.5f);

        // Smooth core parameters
        float dyn = smoothers[kParamDynamics].step(getParameter(kParamDynamics));
        float expr = smoothers[kParamExpression].step(getParameter(kParamExpression));
        float superD = smoothers[kParamSuperDial].step(getParameter(kParamSuperDial));
        float relParam = smoothers[kParamRelease].step(getParameter(kParamRelease));
        float tuneNorm = smoothers[kParamTune].step(getParameter(kParamTune));
        float panNorm = smoothers[kParamMasterPan].step(getParameter(kParamMasterPan));
        float masterGain = normToMasterGain(smoothers[kParamMasterVol].step(getParameter(kParamMasterVol)));

        // Super Dial gently modulates expression/brightness around center (0.5 = neutral)
        float superScale = 0.70f + superD * 0.60f;
        float totalGain = expr * masterGain * superScale;

        float relSec = 0.015f + relParam * relParam * 3.985f;
        float relCoeff = std::exp(-6.9f / std::max(64.0f, static_cast<float>(hostSampleRate * relSec)));

        double fineCents = (static_cast<double>(tuneNorm) - 0.5) * 200.0;
        double finePitchMul = std::pow(2.0, fineCents / 1200.0);

        float dynGain = 0.16f + 0.84f * dyn * dyn;
        float dynBaseCutoff = 450.0f * std::pow(42.0f, dyn);

        int activeCount = 0;

        for (int vIdx = 0; vIdx < kMaxVoices; ++vIdx) {
            Voice& v = voices[vIdx];
            if (!v.active || !v.zone || v.zone->isPurged) continue;
            ++activeCount;

            const SampleZone& z = *v.zone;
            const uint16_t ch = z.numChannels;
            const uint32_t totalF = z.totalFrames;
            const bool hasLoop = z.hasLoop && !v.oneShot && (z.loopEnd > z.loopStart + 64);
            const uint32_t xfadeLen = hasLoop ? z.loopXfadeFrames : 0;

            // Pro Fake Velocity: dynamic timbre + harmonic richness
            float velGain = useFakeVel ? (0.18f + 0.82f * v.velocity * v.velocity) : (0.35f + 0.65f * v.velocity);
            float velCutoffMul = useFakeVel ? (0.55f + 0.85f * v.velocity) : 1.0f;
            float velDrive = useFakeVel ? (1.0f + std::max(0.0f, v.velocity - 0.55f) * 2.4f) : 1.0f;

            float voiceGainScale = velGain * dynGain;
            float vCutoff = std::min(19800.0f, dynBaseCutoff * v.rrCutoffMul * velCutoffMul);
            float dynG = std::tan(static_cast<float>(kPi) * std::min(0.45f, vCutoff / static_cast<float>(hostSampleRate)));

            for (int n = 0; n < numSamples; ++n) {
                uint32_t idx0 = static_cast<uint32_t>(v.playPos);
                if (idx0 >= totalF - 1) {
                    if (hasLoop) {
                        v.playPos = static_cast<double>(z.loopStart);
                        idx0 = z.loopStart;
                    } else {
                        v.active = false;
                        break;
                    }
                }

                float frac = static_cast<float>(v.playPos - static_cast<double>(idx0));
                float sL = 0.0f, sR = 0.0f;
                readVoiceSample(v, z, idx0, frac, useCubic, sL, sR);

                // Equal-Power Cosine Crossfade approaching loopEnd (zero volume dip!)
                if (hasLoop && xfadeLen > 0 && idx0 >= z.loopEnd - xfadeLen && idx0 < z.loopEnd) {
                    uint32_t fadePos = idx0 - (z.loopEnd - xfadeLen);
                    float t = static_cast<float>(fadePos) / static_cast<float>(xfadeLen);
                    float wOld = std::cos(t * static_cast<float>(kPi) * 0.5f);
                    float wNew = std::sin(t * static_cast<float>(kPi) * 0.5f);
                    float wrapL = 0.0f, wrapR = 0.0f;
                    readLoopWrapSample(z, z.loopStart + fadePos, frac, useCubic, wrapL, wrapR);
                    sL = sL * wOld + wrapL * wNew;
                    sR = sR * wOld + wrapR * wNew;
                }

                if (hasLoop && idx0 >= z.loopEnd) {
                    v.playPos = static_cast<double>(z.loopStart) + (v.playPos - static_cast<double>(z.loopEnd));
                }

                // Pro Fake Velocity harmonic saturation on loud hits
                if (velDrive > 1.02f) {
                    sL = std::tanh(sL * velDrive) / std::tanh(velDrive);
                    sR = std::tanh(sR * velDrive) / std::tanh(velDrive);
                }

                // Dynamics + Fake Velocity Filter
                if (dyn < 0.98f || (useFakeVel && v.velocity < 0.85f)) {
                    float hp = 0.0f;
                    v.filterL.process(sL, dynG, 1.3f, sL, hp);
                    if (ch == 2) v.filterR.process(sR, dynG, 1.3f, sR, hp);
                    else sR = sL;
                }

                // AHDSR Envelope
                if (v.releasing) {
                    v.envGain *= relCoeff;
                    if (v.envGain < 0.0002f) {
                        v.active = false;
                        break;
                    }
                } else if (v.envStage == 0) {
                    v.envGain += v.attackInc;
                    if (v.envGain >= 1.0f) {
                        v.envGain = 1.0f;
                        v.envStage = 1;
                    }
                } else if (v.envStage == 1) {
                    if (v.holdSamplesRemaining > 0) --v.holdSamplesRemaining;
                    else v.envStage = 2;
                } else {
                    v.envGain = v.decayTarget + v.decayCoeff * (v.envGain - v.decayTarget);
                }

                float g = v.envGain * voiceGainScale;
                outL[n] += sL * g * v.rrPanL;
                outR[n] += sR * g * v.rrPanR;

                // Advance playPos with Legato Glide + Fake Velocity Pitch Punch
                v.curPitchMul = v.targetPitchMul + v.glideCoeff * (v.curPitchMul - v.targetPitchMul);
                double punchMul = 1.0;
                if (std::fabs(v.velPitchSemis) > 1e-4f) {
                    punchMul = std::pow(2.0, static_cast<double>(v.velPitchSemis) / 12.0);
                    v.velPitchSemis *= v.velPitchDecay;
                }
                v.playPos += v.basePitchRatio * v.curPitchMul * finePitchMul * punchMul;
            }
        }

        // Master Pan (equal-power)
        float panAngle = (panNorm - 0.5f) * static_cast<float>(kPi) * 0.5f;
        float panGainL = std::cos(panAngle + static_cast<float>(kPi) * 0.25f) * 1.4142135f;
        float panGainR = std::sin(panAngle + static_cast<float>(kPi) * 0.25f) * 1.4142135f;

        // Pro Fake Mic (C, T, A, O) + Easy Mix (Close <-> Far)
        float easyMix = smoothers[kParamEasyMix].step(getParameter(kParamEasyMix));
        bool micCOn = getParameter(kParamMicCOn) > 0.5f;
        bool micTOn = getParameter(kParamMicTOn) > 0.5f;
        bool micAOn = getParameter(kParamMicAOn) > 0.5f;
        bool micOOn = getParameter(kParamMicOOn) > 0.5f;

        float gC = micCOn ? normToFaderGain(smoothers[kParamMicC].step(getParameter(kParamMicC))) * (1.0f - easyMix * 0.55f) : 0.0f;
        float gT = micTOn ? normToFaderGain(smoothers[kParamMicT].step(getParameter(kParamMicT))) : 0.0f;
        float gA = micAOn ? normToFaderGain(smoothers[kParamMicA].step(getParameter(kParamMicA))) * (0.65f + easyMix * 0.75f) : 0.0f;
        float gO = micOOn ? normToFaderGain(smoothers[kParamMicO].step(getParameter(kParamMicO))) * (0.70f + easyMix * 0.50f) : 0.0f;
        bool useFakeMic = (gC > 0.0001f || gT > 0.0001f || gA > 0.0001f || gO > 0.0001f);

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

        float blockPeakL = 0.0f;
        float blockPeakR = 0.0f;

        for (int n = 0; n < numSamples; ++n) {
            float l = outL[n] * panGainL;
            float r = outR[n] * panGainR;

            if (useFakeMic) {
                fakeMicBus.processSample(l, r, l, r, gC, gT, gA, gO, bassSafe);
            }

            if (eqOn) {
                threeBandEq.processSample(l, r, eqLowDb, eqMidDb, eqAirDb);
            }

            if (widthOn && widthAmt > 0.005f) {
                float mid = (l + r) * 0.5f;
                float side = (l - r) * 0.5f * (1.0f + widthAmt * 1.35f);
                float sub = (l + r) * 0.25f;
                // Keep low frequencies anchored when bassSafe is high
                l = mid + side * (1.0f - bassSafe * 0.35f) + sub * (bassSafe * 0.35f);
                r = mid - side * (1.0f - bassSafe * 0.35f) + sub * (bassSafe * 0.35f);
            }

            if (punchOn && (tapeDrive > 0.01f || punchAmt > 0.01f)) {
                float drive = 1.0f + tapeDrive * 3.0f + punchAmt * 1.5f;
                float satL = std::tanh(l * drive) / std::tanh(drive);
                float satR = std::tanh(r * drive) / std::tanh(drive);
                // Subtle high-frequency tape roll-off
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

            // Auto 20 Hz DC-Offset Blocker
            float dcL = l - dcPrevInL + 0.997f * dcPrevOutL;
            dcPrevInL = l; dcPrevOutL = dcL;
            float dcR = r - dcPrevInR + 0.997f * dcPrevOutR;
            dcPrevInR = r; dcPrevOutR = dcR;

            float finalL = softClip(dcL);
            float finalR = softClip(dcR);
            outL[n] = finalL;
            outR[n] = finalR;

            float absL = std::fabs(finalL);
            float absR = std::fabs(finalR);
            if (absL > blockPeakL) blockPeakL = absL;
            if (absR > blockPeakR) blockPeakR = absR;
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
    int getMaxVoicesLimit() const { return (getParameter(kParamEcoMode) > 0.5f) ? kEcoMaxVoices : kMaxVoices; }
    float getCpuPercent() const { return cpuPercentMeter.load(std::memory_order_relaxed); }
    float getRamMegabytes() const { return ramMegabytesMeter.load(std::memory_order_relaxed); }
    float getPeakL() const { return meterPeakL.load(std::memory_order_relaxed); }
    float getPeakR() const { return meterPeakR.load(std::memory_order_relaxed); }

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

    // 4-point Cubic Hermite interpolation helper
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

        // 1. Preloaded DFD RAM buffer
        if (idx1 + 1 < z.preloadedFrames) {
            const int16_t* d = z.preloadData.data();
            outL = sampleFromBuffer(d, z.preloadedFrames, ch, 0, idx0, frac, useCubic);
            outR = (ch == 2) ? sampleFromBuffer(d, z.preloadedFrames, ch, 1, idx0, frac, useCubic) : outL;

            if (!z.isFullyInRam && idx0 + (kStreamChunkFrames / 2) >= z.preloadedFrames) {
                if (!v.chunkReady[0].load(std::memory_order_acquire) &&
                    !v.chunkRequested[0].load(std::memory_order_relaxed)) {
                    v.reqStartFrame[0].store(z.preloadedFrames, std::memory_order_relaxed);
                    v.chunkRequested[0].store(true, std::memory_order_release);
                }
            }
            return;
        }

        // 2. Dedicated Loop Wrap RAM cache
        if (z.hasLoop && z.loopCacheFrames > 2 && idx0 >= z.loopStart && (idx1 - z.loopStart) + 1 < z.loopCacheFrames) {
            uint32_t rel = idx0 - z.loopStart;
            const int16_t* d = z.loopCacheData.data();
            outL = sampleFromBuffer(d, z.loopCacheFrames, ch, 0, rel, frac, useCubic);
            outR = (ch == 2) ? sampleFromBuffer(d, z.loopCacheFrames, ch, 1, rel, frac, useCubic) : outL;

            uint32_t afterCache = z.loopStart + z.loopCacheFrames;
            if (afterCache < z.totalFrames && rel > z.loopCacheFrames / 2) {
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

        // 3. Double-buffered DFD Stream (8192-frame chunks)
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
                    return;
                }
            }
        }

        if (!v.chunkRequested[0].load(std::memory_order_relaxed)) {
            v.chunkReady[0].store(false, std::memory_order_release);
            v.reqStartFrame[0].store(idx0, std::memory_order_relaxed);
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
        size_t totalBytes = sizeof(voices);
        if (snap) {
            for (const auto& z : snap->zones) {
                totalBytes += z->ramBytes();
            }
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
    uint32_t rngState = 0x9E3779B9u;

    std::atomic<float> params[kParamCount];
    ParamSmoother smoothers[kParamCount];
    std::atomic<bool> panicPending{ false };
    std::atomic<int> activeVoicesMeter{ 0 };
    std::atomic<float> cpuPercentMeter{ 0.0f };
    std::atomic<float> ramMegabytesMeter{ 4.0f };
    std::atomic<float> meterPeakL{ 0.0f };
    std::atomic<float> meterPeakR{ 0.0f };
    std::atomic<uint64_t> activeNoteMask[2]{ 0, 0 };

    Voice voices[kMaxVoices];
    ProFakeMicBus fakeMicBus;
    ThreeBandEQ threeBandEq;
    FdnScoringReverb fdnReverb;
    float dcPrevInL = 0.0f, dcPrevOutL = 0.0f;
    float dcPrevInR = 0.0f, dcPrevOutR = 0.0f;
    float tapeLpL = 0.0f, tapeLpR = 0.0f;

    mutable std::mutex zoneMutex;
    std::shared_ptr<ZoneSnapshot> currentSnapshot;
    std::shared_ptr<ZoneSnapshot> audioCachedSnapshot;
    std::vector<RetiredEntry> retiredSnapshots;
    std::atomic<uint64_t> snapshotGen{ 0 };
    uint64_t audioSnapshotGen = 0;
    std::atomic<uint64_t> fileCacheGen{ 0 };
    std::string lastStatusMessage = "Drop .WAV or .kortex files here or click '+ Load .WAV'";

    std::atomic<bool> dfdRunning{ false };
    std::thread dfdThread;
};

Steinberg::IPlugView* createKortexEditor(Steinberg::Vst::EditController* controller, SamplerEngine* engine);

} // namespace Kortex
