#include "SamplerEngine.h"

#include "public.sdk/source/vst/vstguieditor.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cview.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cfont.h"
#include "vstgui/lib/ccolor.h"
#include "vstgui/lib/cstring.h"
#include "vstgui/lib/cvstguitimer.h"
#include "vstgui/lib/dragging.h"
#include "vstgui/lib/idatapackage.h"
#include "vstgui/lib/cfileselector.h"
#include "vstgui/lib/events.h"

#include <cstdio>
#include <cstdlib>
#include <functional>

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace VSTGUI;
using namespace Kortex;

namespace {

static constexpr int kBaseWidth = 1120;
static constexpr int kBaseHeight = 680;
static constexpr int kNumThemes = 10;

struct ThemePalette {
    const char* name;
    CColor bg;
    CColor panel;
    CColor panelAlt;
    CColor ink;
    CColor muted;
    CColor accent;
    CColor handle;
    CColor keyWhite;
    CColor keyBlack;
    bool lightPaper;
};

static inline const ThemePalette& getThemePalette(int idx) {
    static const ThemePalette kThemes[kNumThemes] = {
        { "PAPER SKETCH",
          CColor(244, 238, 224, 255), CColor(238, 231, 215, 255), CColor(229, 220, 200, 255),
          CColor(42, 38, 34, 255),   CColor(115, 106, 94, 255),  CColor(178, 126, 48, 255),
          CColor(52, 47, 42, 255),   CColor(250, 246, 236, 255), CColor(58, 53, 47, 255), true },

        { "ABBEY OBSIDIAN",
          CColor(22, 21, 19, 255),   CColor(32, 30, 27, 255),   CColor(42, 39, 35, 255),
          CColor(220, 186, 114, 255),CColor(148, 140, 126, 255), CColor(224, 188, 112, 255),
          CColor(245, 240, 230, 255),CColor(228, 222, 210, 255), CColor(30, 28, 26, 255), false },

        { "BLUEPRINT CYAN",
          CColor(18, 36, 56, 255),   CColor(24, 46, 70, 255),   CColor(32, 58, 86, 255),
          CColor(145, 215, 245, 255),CColor(118, 165, 195, 255), CColor(88, 208, 240, 255),
          CColor(230, 248, 255, 255),CColor(220, 238, 248, 255), CColor(16, 30, 46, 255), false },

        { "DARK SKETCHBOOK",
          CColor(18, 18, 18, 255),   CColor(27, 27, 27, 255),   CColor(37, 37, 37, 255),
          CColor(225, 218, 202, 255),CColor(140, 136, 128, 255), CColor(214, 174, 92, 255),
          CColor(240, 235, 224, 255),CColor(220, 215, 205, 255), CColor(24, 24, 24, 255), false },

        { "VINTAGE PARCHMENT",
          CColor(232, 216, 186, 255),CColor(223, 205, 172, 255),CColor(212, 192, 156, 255),
          CColor(68, 46, 28, 255),   CColor(126, 98, 70, 255),  CColor(156, 86, 34, 255),
          CColor(62, 42, 26, 255),   CColor(242, 230, 206, 255), CColor(74, 52, 34, 255), true },

        { "STUDIO SLATE",
          CColor(34, 38, 44, 255),   CColor(44, 49, 57, 255),   CColor(56, 62, 72, 255),
          CColor(198, 210, 224, 255),CColor(136, 148, 164, 255), CColor(110, 185, 235, 255),
          CColor(235, 242, 248, 255),CColor(220, 226, 234, 255), CColor(26, 30, 36, 255), false },

        { "MIDNIGHT NEON",
          CColor(12, 15, 16, 255),   CColor(20, 24, 27, 255),   CColor(28, 34, 38, 255),
          CColor(120, 215, 175, 255),CColor(110, 145, 138, 255), CColor(82, 214, 154, 255),
          CColor(225, 245, 235, 255),CColor(215, 228, 222, 255), CColor(15, 18, 20, 255), false },

        { "NORDIC FROST",
          CColor(238, 242, 246, 255),CColor(230, 235, 241, 255),CColor(220, 226, 234, 255),
          CColor(42, 54, 68, 255),   CColor(110, 124, 140, 255), CColor(48, 118, 196, 255),
          CColor(42, 54, 68, 255),   CColor(250, 252, 255, 255), CColor(46, 58, 72, 255), true },

        { "FOREST STUDIO",
          CColor(22, 30, 25, 255),   CColor(30, 40, 34, 255),   CColor(39, 52, 44, 255),
          CColor(196, 210, 190, 255),CColor(128, 145, 130, 255), CColor(208, 176, 96, 255),
          CColor(236, 240, 230, 255),CColor(220, 228, 218, 255), CColor(18, 25, 21, 255), false },

        { "CRIMSON CINEMA",
          CColor(26, 20, 22, 255),   CColor(36, 28, 30, 255),   CColor(48, 36, 39, 255),
          CColor(228, 196, 198, 255),CColor(154, 128, 132, 255), CColor(214, 78, 86, 255),
          CColor(245, 235, 236, 255),CColor(230, 222, 224, 255), CColor(22, 16, 18, 255), false }
    };
    if (idx < 0 || idx >= kNumThemes) return kThemes[0];
    return kThemes[idx];
}

struct GlobalUserPrefs {
    int defaultTheme = 0;
    double defaultZoom = 1.0;
    bool paperTexture = true;
    bool defaultEco = false;
    bool defaultCubic = true;
};

inline std::filesystem::path getGlobalPrefsPath() {
#if defined(_WIN32)
    const char* appData = std::getenv("APPDATA");
    if (appData && *appData) {
        return utf8ToPath(appData) / "NoiseMu6ix" / "Kortex" / "defaults.cfg";
    }
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return std::filesystem::path(home) / ".config" / "NoiseMu6ix" / "Kortex" / "defaults.cfg";
    }
#endif
    return utf8ToPath("kortex_defaults.cfg");
}

inline GlobalUserPrefs loadGlobalUserPrefs() {
    GlobalUserPrefs p;
    std::ifstream in(getGlobalPrefsPath());
    if (!in.is_open()) return p;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        if (k == "theme") p.defaultTheme = std::max(0, std::min(kNumThemes - 1, std::stoi(v)));
        else if (k == "zoom") p.defaultZoom = std::max(0.5, std::min(1.75, std::stod(v)));
        else if (k == "paper") p.paperTexture = (std::stoi(v) != 0);
        else if (k == "eco") p.defaultEco = (std::stoi(v) != 0);
        else if (k == "cubic") p.defaultCubic = (std::stoi(v) != 0);
    }
    return p;
}

inline void saveGlobalUserPrefs(const GlobalUserPrefs& p) {
    auto path = getGlobalPrefsPath();
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out.is_open()) return;
    out << "theme=" << p.defaultTheme << "\n";
    out << "zoom=" << p.defaultZoom << "\n";
    out << "paper=" << (p.paperTexture ? 1 : 0) << "\n";
    out << "eco=" << (p.defaultEco ? 1 : 0) << "\n";
    out << "cubic=" << (p.defaultCubic ? 1 : 0) << "\n";
}

enum ControlKind {
    kKindRotaryKnob = 0,
    kKindVerticalFader,
    kKindHorizontalSlider,
    kKindHeroDial
};

struct SliderControlDef {
    ParamID paramId;
    const char* label;
    const char* hoverDesc;
    float defaultVal;
    CRect rect;
    ControlKind kind;
    bool bipolar;
};

struct ActionBtnDef {
    int id;
    const char* label;
    const char* hoverDesc;
    CRect rect;
};

enum ActionIds {
    kActEco = 100,
    kActPurge,
    kActSavePreset,
    kActLoadPreset,
    kActPanic,
    kActSettingsGear,

    kActTabMain = 120,
    kActTabMix,
    kActTabEdit,

    kActFakeRR = 140,
    kActFakeVel,
    kActOneShot,
    kActLoadWav,
    kActClearZones,
    kActZoomCycle,
    kActCycleMode,
    kActCycleChoke,

    kActMicCOn = 160,
    kActMicTOn,
    kActMicAOn,
    kActMicOOn,
    kActEqOn,
    kActWidthOn,
    kActPunchOn,
    kActReverbOn,

    kActArt0 = 200
};

class KortexDropTarget : public DropTargetAdapter {
public:
    using Callback = std::function<void(const std::vector<std::string>&)>;
    explicit KortexDropTarget(Callback cb) : callback(std::move(cb)) {}
    virtual ~KortexDropTarget() noexcept = default;

    void remember() noexcept override {
        refCount.fetch_add(1, std::memory_order_relaxed);
    }
    void forget() noexcept override {
        if (refCount.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            delete this;
        }
    }

    DragOperation onDragEnter(DragEventData) override { isHovering = true; return DragOperation::Copy; }
    DragOperation onDragMove(DragEventData) override  { return DragOperation::Copy; }
    void onDragLeave(DragEventData) override          { isHovering = false; }

    bool onDrop(DragEventData data) override {
        isHovering = false;
        if (!data.drag) return false;
        std::vector<std::string> files;
        uint32_t count = data.drag->getCount();
        for (uint32_t i = 0; i < count; ++i) {
            const void* buf = nullptr;
            IDataPackage::Type type = IDataPackage::kError;
            uint32_t sz = data.drag->getData(i, buf, type);
            if (type == IDataPackage::kFilePath && buf && sz > 0) {
                std::string p(static_cast<const char*>(buf), sz);
                while (!p.empty() && p.back() == '\0') p.pop_back();
                if (!p.empty()) files.push_back(p);
            }
        }
        if (!files.empty() && callback) {
            callback(files);
            return true;
        }
        return false;
    }

    bool isHovering = false;

private:
    std::atomic<int32_t> refCount{1};
    Callback callback;
};

class KortexProView : public CView {
public:
    KortexProView(const CRect& size, EditController* ctrl, SamplerEngine* eng,
                  std::function<void(double)> zoomCb)
        : CView(size), controller(ctrl), engine(eng), onZoomChange(std::move(zoomCb)) {
        fontTitle  = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 22, kBoldFace);
        fontHeader = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 12, kBoldFace);
        fontBody   = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 11, kNormalFace);
        fontSmall  = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 10, kNormalFace);

        prefs = loadGlobalUserPrefs();
        activeTheme = prefs.defaultTheme;
        paperTextureOn = prefs.paperTexture;

        dropTarget = VSTGUI::makeOwned<KortexDropTarget>([this](const std::vector<std::string>& files) {
            if (!engine) return;
            if (files.size() == 1 && files[0].size() > 7) {
                std::string ext = files[0].substr(files[0].size() - 7);
                for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (ext == ".kortex") {
                    engine->loadKortexPreset(files[0]);
                    return;
                }
            }
            engine->loadFilesAsync(files, false);
        });

        rebuildControlsForPage();
    }

    SharedPointer<IDropTarget> getDropTarget() override { return dropTarget; }
    void setCurrentZoom(double z) { currentZoom = z; }
    double getCurrentZoom() const { return currentZoom; }
    const GlobalUserPrefs& getPrefs() const { return prefs; }

    void draw(CDrawContext* ctx) override {
        const ThemePalette& pal = getThemePalette(activeTheme);
        ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);

        // 1. Background + Sketch Paper Grid & Subtle Paper Grain
        ctx->setFillColor(pal.bg);
        ctx->drawRect(getViewSize(), kDrawFilled);

        if (paperTextureOn) {
            CColor gridCol = pal.lightPaper ? CColor(218, 208, 190, 140) : CColor(255, 255, 255, 14);
            ctx->setFrameColor(gridCol);
            ctx->setLineWidth(1.0);
            for (int x = 24; x < kBaseWidth; x += 28)
                ctx->drawLine(CPoint(x, 0), CPoint(x, kBaseHeight));
            for (int y = 24; y < kBaseHeight; y += 28)
                ctx->drawLine(CPoint(0, y), CPoint(kBaseWidth, y));

            CColor grainCol = pal.lightPaper ? CColor(145, 132, 112, 55) : CColor(255, 255, 255, 10);
            ctx->setFrameColor(grainCol);
            for (int i = 0; i < 180; ++i) {
                int gx = (i * 197 + 31) % (kBaseWidth - 16) + 8;
                int gy = (i * 131 + 19) % (kBaseHeight - 16) + 8;
                ctx->drawLine(CPoint(gx, gy), CPoint(gx + 6, gy + ((i % 2) ? 2 : -2)));
            }
        }

        // 2. Slim Top Telemetry Bar (y: 8..40)
        drawPanel(ctx, CRect(10, 8, kBaseWidth - 10, 40), 4.0, pal.panel, pal.ink, 1.0);

        ctx->setFillColor(engine->getCpuPercent() < 60.0f ? CColor(68, 175, 105, 255) : CColor(215, 78, 70, 255));
        ctx->drawEllipse(CRect(18, 19, 28, 29), kDrawFilled);

        char topStats[140];
        std::snprintf(topStats, sizeof(topStats), "CPU %.1f%%  |  MEM %.1f MB  |  VOICES %d/%d",
                      engine->getCpuPercent(), engine->getRamMegabytes(),
                      engine->getActiveVoices(), engine->getMaxVoicesLimit());
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(topStats), CRect(34, 10, 340, 38), kLeftText, true);

        for (const auto& ctl : topControls) {
            bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
        }
        for (const auto& btn : topButtons) {
            bool active = false;
            if (btn.id == kActEco) active = engine->getParameter(kParamEcoMode) > 0.5f;
            else if (btn.id == kActSettingsGear) active = settingsOpen;
            const char* lbl = btn.label;
            char zBuf[16];
            if (btn.id == kActZoomCycle) {
                std::snprintf(zBuf, sizeof(zBuf), "%.0f%%", currentZoom * 100.0);
                lbl = zBuf;
            }
            drawActionBtn(ctx, pal, btn.rect, lbl, active);
        }

        // 3. Brand & Preset Header Bar (y: 46..82)
        drawPanel(ctx, CRect(10, 46, kBaseWidth - 10, 82), 5.0, pal.panel, pal.ink, 1.1);

        ctx->setFont(fontTitle);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("KORTEX"), CRect(22, 48, 122, 80), kLeftText, true);

        char verBadge[32];
        std::snprintf(verBadge, sizeof(verBadge), "v%s", KORTEX_VERSION_STR);
        drawPanel(ctx, CRect(124, 54, 176, 74), 3.0, pal.panelAlt, pal.accent, 1.0);
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.accent);
        ctx->drawString(UTF8String(verBadge), CRect(124, 54, 176, 74), kCenterText, true);

        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String("NOISE MU6IX STUDIO"), CRect(186, 55, 332, 74), kLeftText, true);

        auto snap = engine->getZoneSnapshot();
        int zCount = snap ? static_cast<int>(snap->zones.size()) : 0;
        char presetLabel[128];
        if (zCount > 0) {
            std::snprintf(presetLabel, sizeof(presetLabel), "<  %s (%d zones)  >",
                          getArticulationName(engine->getActiveArticulation()), zCount);
        } else {
            std::snprintf(presetLabel, sizeof(presetLabel), "<  %s - Drop .WAV or Load Preset  >",
                          getArticulationName(engine->getActiveArticulation()));
        }
        drawPanel(ctx, CRect(340, 51, 860, 77), 4.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontBody);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(presetLabel), CRect(346, 51, 854, 77), kCenterText, true);

        for (const auto& btn : presetButtons) {
            drawActionBtn(ctx, pal, btn.rect, btn.label, false);
        }

        // 4. Centered 3-Page Switcher Tabs: MAIN | MIX | EDIT (y: 88..115)
        for (const auto& tab : pageTabs) {
            bool isSel = (!settingsOpen) &&
                         ((tab.id == kActTabMain && currentPage == 0) ||
                          (tab.id == kActTabMix  && currentPage == 1) ||
                          (tab.id == kActTabEdit && currentPage == 2));
            drawPageTab(ctx, pal, tab.rect, tab.label, isSel);
        }

        // 5. Page Body (y: 120..532)
        CRect pageBody(10, 120, kBaseWidth - 10, 532);
        if (currentPage == 0) {
            drawMainPage(ctx, pal, pageBody);
        } else if (currentPage == 1) {
            drawMixPage(ctx, pal, pageBody);
        } else {
            drawEditPage(ctx, pal, pageBody);
        }

        // 6. Bottom Hover Info + Virtual Piano Keyboard (y: 538..670)
        drawBottomKeyboardArea(ctx, pal, CRect(10, 538, kBaseWidth - 10, kBaseHeight - 10));

        // 7. Settings Modal Overlay (10 Themes + Default Switch + Engine Options)
        if (settingsOpen) {
            drawSettingsModal(ctx, pal);
        }

        setDirty(false);
    }

    void onMouseDownEvent(MouseDownEvent& event) override {
        if (!event.buttonState.isLeft()) return;
        CPoint p = event.mousePosition;

        if (settingsOpen) {
            handleSettingsClick(p);
            event.consumed = true;
            invalid();
            return;
        }

        auto hitAction = [&](const std::vector<ActionBtnDef>& list) -> bool {
            for (const auto& b : list) {
                if (b.rect.pointInside(p)) {
                    handleAction(b.id);
                    event.consumed = true;
                    invalid();
                    return true;
                }
            }
            return false;
        };

        if (hitAction(topButtons) || hitAction(presetButtons) || hitAction(pageTabs) || hitAction(pageButtons)) {
            return;
        }

        auto hitSlider = [&](const std::vector<SliderControlDef>& list) -> bool {
            for (size_t i = 0; i < list.size(); ++i) {
                if (list[i].rect.pointInside(p)) {
                    if (event.clickCount >= 2) {
                        setParamFromUI(list[i].paramId, list[i].defaultVal);
                    } else {
                        draggingCtl = list[i];
                        isDraggingCtl = true;
                        dragStartX = p.x;
                        dragStartY = p.y;
                        dragStartVal = engine->getParameter(list[i].paramId);
                        if (controller) controller->beginEdit(list[i].paramId);
                    }
                    event.consumed = true;
                    invalid();
                    return true;
                }
            }
            return false;
        };

        if (hitSlider(topControls) || hitSlider(pageControls)) return;

        if (keyboardRect.pointInside(p)) {
            int note = hitTestKeyboard(p);
            if (note >= 0) {
                mouseHeldNote = note;
                engine->noteOn(note, 0.85f);
                event.consumed = true;
                invalid();
            }
        }
    }

    void onMouseMoveEvent(MouseMoveEvent& event) override {
        CPoint p = event.mousePosition;

        if (isDraggingCtl) {
            double sens = event.modifiers.has(ModifierKey::Shift) ? 0.0014 : 0.0050;
            double delta = (draggingCtl.kind == kKindHorizontalSlider)
                ? (p.x - dragStartX)
                : (dragStartY - p.y);
            float nextVal = static_cast<float>(dragStartVal + delta * sens);
            nextVal = std::max(0.0f, std::min(1.0f, nextVal));
            setParamFromUI(draggingCtl.paramId, nextVal, false);
            event.consumed = true;
            invalid();
            return;
        }

        const char* foundDesc = nullptr;
        for (const auto& c : topControls)  if (c.rect.pointInside(p)) { foundDesc = c.hoverDesc; break; }
        if (!foundDesc) for (const auto& c : pageControls) if (c.rect.pointInside(p)) { foundDesc = c.hoverDesc; break; }
        if (!foundDesc) for (const auto& b : topButtons)   if (b.rect.pointInside(p)) { foundDesc = b.hoverDesc; break; }
        if (!foundDesc) for (const auto& b : presetButtons)if (b.rect.pointInside(p)) { foundDesc = b.hoverDesc; break; }
        if (!foundDesc) for (const auto& b : pageTabs)     if (b.rect.pointInside(p)) { foundDesc = b.hoverDesc; break; }
        if (!foundDesc) for (const auto& b : pageButtons)  if (b.rect.pointInside(p)) { foundDesc = b.hoverDesc; break; }
        if (!foundDesc && keyboardRect.pointInside(p)) {
            int n = hitTestKeyboard(p);
            if (n >= 0) {
                static char noteTip[80];
                std::snprintf(noteTip, sizeof(noteTip), "Piano Key %s (MIDI %d) - Click or play MIDI", midiNoteToString(n).c_str(), n);
                foundDesc = noteTip;
            }
        }
        const char* nextTip = foundDesc ? foundDesc : "Hover over controls for contextual details  |  Drag .WAV or .kortex anywhere";
        if (hoverText != nextTip) {
            hoverText = nextTip;
            invalid();
        }
    }

    void onMouseUpEvent(MouseUpEvent& event) override {
        if (isDraggingCtl) {
            if (controller) controller->endEdit(draggingCtl.paramId);
            isDraggingCtl = false;
            event.consumed = true;
            invalid();
        }
        if (mouseHeldNote >= 0) {
            engine->noteOff(mouseHeldNote);
            mouseHeldNote = -1;
            event.consumed = true;
            invalid();
        }
    }

    void onMouseWheelEvent(MouseWheelEvent& event) override {
        if (settingsOpen) return;
        CPoint p = event.mousePosition;
        float step = event.modifiers.has(ModifierKey::Shift) ? 0.01f : 0.04f;
        float dir = (event.deltaY > 0) ? step : -step;

        for (const auto& c : topControls) {
            if (c.rect.pointInside(p)) {
                setParamFromUI(c.paramId, std::max(0.0f, std::min(1.0f, engine->getParameter(c.paramId) + dir)), true);
                event.consumed = true;
                invalid();
                return;
            }
        }
        for (const auto& c : pageControls) {
            if (c.rect.pointInside(p)) {
                setParamFromUI(c.paramId, std::max(0.0f, std::min(1.0f, engine->getParameter(c.paramId) + dir)), true);
                event.consumed = true;
                invalid();
                return;
            }
        }
    }

private:
    void rebuildControlsForPage() {
        pageControls.clear();
        pageButtons.clear();

        // Top Bar Controls (Cleanly spread across 1120px)
        topControls = {
            { kParamTune,      "TUNE", "Fine tuning (-100 to +100 cents)",   0.50f, CRect(370, 10, 466, 38), kKindHorizontalSlider, true },
            { kParamMasterPan, "PAN",  "Master stereo pan (Center = 0)",      0.50f, CRect(478, 10, 574, 38), kKindHorizontalSlider, true },
            { kParamMasterVol, "VOL",  "Master output level (0 dB centered)", 0.75f, CRect(586, 10, 760, 38), kKindHorizontalSlider, false }
        };

        topButtons = {
            { kActEco,          "ECO",   "Eco Mode: 24 voices + fast linear path for low-CPU laptops", CRect(776, 12, 824, 36) },
            { kActPurge,        "PURGE", "Purge unused articulations from RAM to save memory",         CRect(830, 12, 888, 36) },
            { kActZoomCycle,    "100%",  "Cycle UI zoom (50%..175%) or open CFG for exact %",          CRect(894, 12, 954, 36) },
            { kActSettingsGear, "CFG",   "Settings: 10 Themes (Paper Sketch Default) & Default Switch",CRect(960, 12, 1054, 36) },
            { kActPanic,        "!",     "MIDI Panic: Stop all sounding notes immediately",            CRect(1060, 12, 1102, 36) }
        };

        presetButtons = {
            { kActSavePreset, "SAVE", "Save current samples & settings as a portable .kortex preset", CRect(868, 51, 924, 77) },
            { kActLoadPreset, "LOAD", "Load a saved .kortex instrument preset",                       CRect(930, 51, 986, 77) },
            { kActLoadWav,    "+WAV", "Load .WAV samples and auto-map by note/RR/Edison loop",       CRect(992, 51, 1102, 77) }
        };

        pageTabs = {
            { kActTabMain, "MAIN", "Main Performance Page: Faders, Hero Dial, Articulations & Fake RR/Vel", CRect(405, 88, 505, 115) },
            { kActTabMix,  "MIX",  "Mix Page: Pro Fake Mic (C / T / A / O) + Studio FX Rack",              CRect(512, 88, 612, 115) },
            { kActTabEdit, "EDIT", "Edit Page: Drag & Drop Map, 16KB Wave Editor & AHDSR/Fake Tuning",   CRect(619, 88, 725, 115) }
        };

        if (currentPage == 0) {
            // MAIN PAGE: Upper Hero (y: 138..388) + Lower 3-Column Strip (y: 404..524, ZERO overlap!)
            pageControls = {
                { kParamDynamics,   "DYNAMICS",   "Dynamics (CC1): Controls filter brightness & dynamic response",   0.85f, CRect(340, 144, 426, 386), kKindVerticalFader, false },
                { kParamExpression, "EXPRESSION", "Expression (CC11): Overall musical phrase volume (0-100%)",    1.00f, CRect(442, 144, 528, 386), kKindVerticalFader, false },
                { kParamSuperDial,  "SUPER DIAL", "Large easy-to-drag Hero Dial: Blend / Macro performance control", 0.50f, CRect(566, 138, 816, 388), kKindHeroDial, true },
                { kParamTightness,  "TIGHTNESS",  "Tightness (0-120ms): Shifts sample start past initial attack",    0.00f, CRect(404, 422, 726, 462), kKindHorizontalSlider, false },
                { kParamRelease,    "RELEASE",    "Release tail duration when notes are released",                   0.30f, CRect(404, 474, 726, 514), kKindHorizontalSlider, false }
            };

            // Lower-Left: 6 Articulation cards (2x3, x: 22..374, y: 416..522)
            for (int i = 0; i < kNumArticulations; ++i) {
                int col = i % 3;
                int row = i / 3;
                double x = 22 + col * 118;
                double y = 416 + row * 56;
                pageButtons.push_back({ kActArt0 + i, getArticulationName(i),
                    "Select articulation (or play keyswitches C0-F0)", CRect(x, y, x + 110, y + 48) });
            }

            // Lower-Right: 3 Pro Toggles (x: 924..1092, y: 414..518)
            pageButtons.push_back({ kActFakeRR,  "PRO ON",   "Pro Fake RR (0 MB RAM): Neighbor borrowing + micro EQ/pan/start", CRect(924, 416, 1092, 444) });
            pageButtons.push_back({ kActFakeVel, "PRO ON",   "Pro Fake Velocity: Harmonics, filter & transient pitch punch",     CRect(924, 452, 1092, 480) });
            pageButtons.push_back({ kActOneShot, "OFF",      "One-Shot mode: Plays full sample regardless of note release",     CRect(924, 488, 1092, 516) });
        } else if (currentPage == 1) {
            // MIX PAGE: Left Fake Mic Mixer (C, T, A, O + Easy Mix), Right Studio FX Rack (4 modules)
            const char* micNames[4] = { "C  CLOSE", "T  TREE", "A  AMBIENT", "O  OUTRIG" };
            ParamID micParams[4] = { kParamMicC, kParamMicT, kParamMicA, kParamMicO };
            ActionIds micOns[4] = { kActMicCOn, kActMicTOn, kActMicAOn, kActMicOOn };
            float micDefs[4] = { 0.85f, 0.70f, 0.45f, 0.35f };

            for (int m = 0; m < 4; ++m) {
                double x0 = 36 + m * 124;
                pageControls.push_back({ micParams[m], micNames[m],
                    "Pro Fake Mic channel fader (0 MB extra RAM)", micDefs[m], CRect(x0, 156, x0 + 108, 396), kKindVerticalFader, false });
                pageButtons.push_back({ micOns[m], "ON",
                    "Toggle Fake Mic channel ON/OFF (0% CPU when OFF)", CRect(x0 + 22, 404, x0 + 86, 428) });
            }
            pageControls.push_back({ kParamEasyMix, "EASY MIX (CLOSE <-> FAR)",
                "Blends Close mic & dry signal toward Far/Ambient scoring stage", 0.25f, CRect(36, 456, 516, 498), kKindHorizontalSlider, false });

            // FX ON/OFF buttons cleanly inside each card's top-right corner
            pageButtons.push_back({ kActEqOn,     "OFF", "Toggle 3-Band Musical EQ (0% CPU when OFF)",             CRect(1020, 160, 1080, 180) });
            pageButtons.push_back({ kActWidthOn,  "OFF", "Toggle Stereo Width Enhancer (0% CPU when OFF)",         CRect(1020, 246, 1080, 266) });
            pageButtons.push_back({ kActPunchOn,  "OFF", "Toggle Punch & Tape Warmth (0% CPU when OFF)",           CRect(1020, 338, 1080, 358) });
            pageButtons.push_back({ kActReverbOn, "ON",  "Toggle 8-Line FDN Scoring Stage Reverb (0% CPU when OFF)",CRect(1020, 434, 1080, 454) });

            pageControls.push_back({ kParamEqLow,       "LOW",       "Low shelf EQ (-9 to +9 dB)",             0.50f, CRect(564, 178, 660, 232), kKindRotaryKnob, true });
            pageControls.push_back({ kParamEqMid,       "MID",       "Mid presence EQ (-9 to +9 dB)",          0.50f, CRect(676, 178, 772, 232), kKindRotaryKnob, true });
            pageControls.push_back({ kParamEqAir,       "AIR",       "High air shelf EQ (-9 to +9 dB)",        0.50f, CRect(788, 178, 884, 232), kKindRotaryKnob, true });

            pageControls.push_back({ kParamWidthAmt,    "WIDTH",     "Stereo width expansion amount",            0.35f, CRect(564, 266, 684, 322), kKindRotaryKnob, false });
            pageControls.push_back({ kParamBassSafe,    "BASS-SAFE", "Keeps low frequencies anchored in center", 0.75f, CRect(700, 266, 820, 322), kKindRotaryKnob, false });

            pageControls.push_back({ kParamTapeDrive,   "TAPE",      "Warm analog tape saturation",              0.25f, CRect(564, 360, 684, 416), kKindRotaryKnob, false });
            pageControls.push_back({ kParamPunchAmt,    "PUNCH",     "Transient & velocity punch drive",         0.25f, CRect(700, 360, 820, 416), kKindRotaryKnob, false });

            pageControls.push_back({ kParamRevSize,     "SIZE",      "Scoring stage room size",                  0.55f, CRect(558, 456, 654, 512), kKindRotaryKnob, false });
            pageControls.push_back({ kParamRevPreDelay, "PRE-DELAY", "Reverb pre-delay time",                    0.20f, CRect(660, 456, 756, 512), kKindRotaryKnob, false });
            pageControls.push_back({ kParamRevDamp,     "DAMP",      "High-frequency damping in reverb tail",    0.40f, CRect(762, 456, 858, 512), kKindRotaryKnob, false });
            pageControls.push_back({ kParamRevMix,      "MIX",       "Reverb wet/dry balance",                   0.22f, CRect(864, 456, 960, 512), kKindRotaryKnob, false });
        } else {
            // EDIT PAGE: Map & Wave actions + AHDSR + Playback Mode/Choke + Pro Fake Engine Tuning
            pageButtons.push_back({ kActLoadWav,    "+ Load .WAV", "Load .WAV files into Map Editor",           CRect(460, 130, 556, 152) });
            pageButtons.push_back({ kActClearZones, "Clear",       "Clear all mapped sample zones",             CRect(562, 130, 616, 152) });

            pageButtons.push_back({ kActCycleMode,  "MODE",        "Cycle playback mode: DFD Loop / One-Shot / Legato Glide", CRect(644, 306, 858, 332) });
            pageButtons.push_back({ kActCycleChoke, "CHOKE",       "Cycle choke group: Off / Group 1..4",                     CRect(868, 306, 1086, 332) });

            pageButtons.push_back({ kActFakeRR,     "FAKE RR",     "Toggle Pro Fake RR (Neighbor + EQ/Pan/Start)",CRect(644, 396, 858, 422) });
            pageButtons.push_back({ kActFakeVel,    "FAKE VEL",    "Toggle Pro Fake Velocity (Timbre + Punch)",  CRect(868, 396, 1086, 422) });

            pageControls = {
                { kParamEnvAttack,   "ATK",       "Envelope Attack time",                      0.03f, CRect(644, 232, 728, 290), kKindRotaryKnob, false },
                { kParamEnvHold,     "HLD",       "Envelope Hold time",                        0.00f, CRect(732, 232, 816, 290), kKindRotaryKnob, false },
                { kParamEnvDecay,    "DEC",       "Envelope Decay time",                       0.25f, CRect(820, 232, 904, 290), kKindRotaryKnob, false },
                { kParamEnvSustain,  "SUS",       "Envelope Sustain level",                    1.00f, CRect(908, 232, 992, 290), kKindRotaryKnob, false },
                { kParamRelease,     "REL",       "Envelope Release time",                     0.30f, CRect(996, 232, 1082, 290),kKindRotaryKnob, false },

                { kParamGlideMs,     "GLIDE",     "Legato pitch glide time (5-300ms)",         0.15f, CRect(644, 344, 1086, 384), kKindHorizontalSlider, false },
                { kParamFakeRrDepth, "RR DEPTH",  "Pro Fake RR variation depth",               0.65f, CRect(644, 434, 1086, 472), kKindHorizontalSlider, false },
                { kParamVelPunchAmt, "VEL PUNCH", "Pro Fake Velocity transient punch amount",  0.55f, CRect(644, 478, 1086, 516), kKindHorizontalSlider, false }
            };
        }
    }

    void drawMainPage(CDrawContext* ctx, const ThemePalette& pal, const CRect& body) {
        drawPanel(ctx, body, 6.0, pal.panel, pal.ink, 1.1);

        ctx->setFont(fontTitle);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("KORTEX"), CRect(28, 152, 290, 190), kLeftText, true);
        ctx->setFont(fontHeader);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String("UNIVERSAL SAMPLER  |  DFD ENGINE"), CRect(29, 190, 320, 214), kLeftText, true);

        char infoLine[140];
        std::snprintf(infoLine, sizeof(infoLine), "%s", engine->getStatusMessage().c_str());
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(infoLine), CRect(29, 224, 325, 250), kLeftText, true);

        for (const auto& ctl : pageControls) {
            bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
        }

        // Right Stereo Meter Column
        drawPanel(ctx, CRect(848, 144, 892, 388), 4.0, pal.panelAlt, pal.ink, 1.0);
        drawVerticalMeter(ctx, CRect(854, 152, 886, 380), pal, engine->getPeakL(), engine->getPeakR());

        // Divider above lower strip
        ctx->setFrameColor(pal.ink);
        ctx->setLineWidth(1.0);
        ctx->drawLine(CPoint(20, 396), CPoint(kBaseWidth - 20, 396));

        ctx->setFont(fontHeader);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("ARTICULATIONS (C0-F0)"), CRect(22, 398, 220, 414), kLeftText, true);
        ctx->drawString(UTF8String("RESPONSE & TAIL"),       CRect(404, 398, 600, 414), kLeftText, true);
        ctx->drawString(UTF8String("PRO FAKE ENGINE"),       CRect(756, 398, 960, 414), kLeftText, true);

        int curArt = engine->getActiveArticulation();
        for (const auto& btn : pageButtons) {
            bool active = false;
            const char* lbl = btn.label;
            if (btn.id >= kActArt0 && btn.id < kActArt0 + kNumArticulations) {
                active = ((btn.id - kActArt0) == curArt);
            } else if (btn.id == kActFakeRR) {
                active = engine->getParameter(kParamFakeRR) > 0.5f;
                lbl = active ? "PRO ON" : "OFF";
            } else if (btn.id == kActFakeVel) {
                active = engine->getParameter(kParamFakeVel) > 0.5f;
                lbl = active ? "PRO ON" : "OFF";
            } else if (btn.id == kActOneShot) {
                active = engine->getParameter(kParamOneShot) > 0.5f;
                lbl = active ? "ON" : "OFF";
            }
            drawActionBtn(ctx, pal, btn.rect, lbl, active);
        }

        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("FAKE RR (0 MB)"), CRect(756, 418, 918, 442), kLeftText, true);
        ctx->drawString(UTF8String("FAKE VELOCITY"),  CRect(756, 454, 918, 478), kLeftText, true);
        ctx->drawString(UTF8String("ONE-SHOT MODE"),  CRect(756, 490, 918, 514), kLeftText, true);
    }

    void drawMixPage(CDrawContext* ctx, const ThemePalette& pal, const CRect& body) {
        drawPanel(ctx, body, 6.0, pal.panel, pal.ink, 1.1);

        drawPanel(ctx, CRect(22, 130, 532, 522), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("PRO FAKE MIC MIXER  (0 MB EXTRA RAM)"), CRect(34, 134, 420, 152), kLeftText, true);

        drawPanel(ctx, CRect(544, 130, kBaseWidth - 22, 522), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("STUDIO FX RACK  (0% CPU WHEN OFF)"), CRect(556, 134, 920, 152), kLeftText, true);

        drawPanel(ctx, CRect(554, 154, kBaseWidth - 32, 236), 4.0, pal.panel, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("1. 3-BAND MUSICAL EQ"), CRect(564, 158, 760, 176), kLeftText, true);

        drawPanel(ctx, CRect(554, 240, kBaseWidth - 32, 326), 4.0, pal.panel, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("2. STEREO WIDTH ENHANCER"), CRect(564, 244, 790, 262), kLeftText, true);

        drawPanel(ctx, CRect(554, 332, kBaseWidth - 32, 422), 4.0, pal.panel, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("3. PUNCH & TAPE WARMTH"), CRect(564, 336, 790, 354), kLeftText, true);

        drawPanel(ctx, CRect(554, 428, kBaseWidth - 32, 516), 4.0, pal.panel, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("4. SCORING STAGE REVERB (FDN)"), CRect(564, 432, 820, 450), kLeftText, true);

        for (const auto& ctl : pageControls) {
            bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
        }

        for (const auto& btn : pageButtons) {
            bool on = false;
            if (btn.id == kActMicCOn) on = engine->getParameter(kParamMicCOn) > 0.5f;
            else if (btn.id == kActMicTOn) on = engine->getParameter(kParamMicTOn) > 0.5f;
            else if (btn.id == kActMicAOn) on = engine->getParameter(kParamMicAOn) > 0.5f;
            else if (btn.id == kActMicOOn) on = engine->getParameter(kParamMicOOn) > 0.5f;
            else if (btn.id == kActEqOn) on = engine->getParameter(kParamEqOn) > 0.5f;
            else if (btn.id == kActWidthOn) on = engine->getParameter(kParamWidthOn) > 0.5f;
            else if (btn.id == kActPunchOn) on = engine->getParameter(kParamPunchOn) > 0.5f;
            else if (btn.id == kActReverbOn) on = engine->getParameter(kParamReverbOn) > 0.5f;
            drawActionBtn(ctx, pal, btn.rect, on ? "ON" : "OFF", on);
        }
    }

    void drawEditPage(CDrawContext* ctx, const ThemePalette& pal, const CRect& body) {
        drawPanel(ctx, body, 6.0, pal.panel, pal.ink, 1.1);

        CRect mapBox(22, 128, 624, 316);
        drawPanel(ctx, mapBox, 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("MAP EDITOR (DRAG & DROP .WAV)"), CRect(34, 130, 340, 150), kLeftText, true);

        CRect gridRect(32, 156, 614, 286);
        drawPanel(ctx, gridRect, 3.0, pal.bg, pal.ink, 1.0);

        auto snap = engine->getZoneSnapshot();
        int curArt = engine->getActiveArticulation();
        std::shared_ptr<SampleZone> selZone;

        if (snap && !snap->zones.empty()) {
            for (const auto& z : snap->zones) {
                if (z->articulation != curArt) continue;
                if (!selZone) selZone = z;
                float x0 = static_cast<float>(std::max(0, z->lowKey - 24)) / 84.0f;
                float x1 = static_cast<float>(std::min(84, z->highKey - 24 + 1)) / 84.0f;
                CRect zr(gridRect.left + 4 + x0 * (gridRect.getWidth() - 8),
                         gridRect.top + 8,
                         gridRect.left + 4 + x1 * (gridRect.getWidth() - 8) - 2,
                         gridRect.bottom - 8);
                drawPanel(ctx, zr, 3.0, pal.panelAlt, pal.accent, 1.3);
                if (zr.getWidth() > 28) {
                    ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
                    ctx->drawString(UTF8String(midiNoteToString(z->rootKey)), zr, kCenterText, true);
                }
            }
        } else {
            ctx->setFont(fontBody); ctx->setFontColor(pal.muted);
            ctx->drawString(UTF8String("Drag & drop .WAV samples here or click '+ Load .WAV'"), gridRect, kCenterText, true);
        }

        char mapInfo[120];
        if (selZone) {
            std::snprintf(mapInfo, sizeof(mapInfo), "Root: %s   |   Key: %s - %s   |   Art: %s",
                          midiNoteToString(selZone->rootKey).c_str(),
                          midiNoteToString(selZone->lowKey).c_str(),
                          midiNoteToString(selZone->highKey).c_str(),
                          getArticulationName(curArt));
        } else {
            std::snprintf(mapInfo, sizeof(mapInfo), "Root: --   |   Key: --   |   Art: %s", getArticulationName(curArt));
        }
        ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(mapInfo), CRect(34, 290, 610, 310), kLeftText, true);

        CRect waveBox(22, 324, 624, 522);
        drawPanel(ctx, waveBox, 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("WAVE EDITOR (16 KB PEAK CACHE)"), CRect(34, 326, 340, 346), kLeftText, true);

        CRect wfRect(32, 350, 614, 492);
        drawPanel(ctx, wfRect, 3.0, pal.bg, pal.ink, 1.0);

        if (selZone && !selZone->peakCache16K.empty()) {
            int pairs = static_cast<int>(selZone->peakCache16K.size() / 2);
            int wSpan = static_cast<int>(wfRect.getWidth()) - 12;
            double midY = wfRect.top + wfRect.getHeight() * 0.5;
            double halfH = wfRect.getHeight() * 0.44;
            ctx->setFrameColor(pal.accent);
            ctx->setLineWidth(1.2);
            for (int px = 0; px < wSpan; ++px) {
                int pIdx = std::min(pairs - 1, (px * pairs) / std::max(1, wSpan));
                float mn = static_cast<float>(selZone->peakCache16K[pIdx * 2]) / 32768.0f;
                float mx = static_cast<float>(selZone->peakCache16K[pIdx * 2 + 1]) / 32768.0f;
                ctx->drawLine(CPoint(wfRect.left + 6 + px, midY - mx * halfH),
                              CPoint(wfRect.left + 6 + px, midY - mn * halfH));
            }
            if (selZone->hasLoop && selZone->totalFrames > 0) {
                double lx0 = wfRect.left + 6 + (static_cast<double>(selZone->loopStart) / selZone->totalFrames) * wSpan;
                double lx1 = wfRect.left + 6 + (static_cast<double>(selZone->loopEnd) / selZone->totalFrames) * wSpan;
                ctx->setFrameColor(CColor(200, 75, 65, 255));
                ctx->setLineWidth(1.5);
                ctx->drawLine(CPoint(lx0, wfRect.top + 4), CPoint(lx0, wfRect.bottom - 4));
                ctx->drawLine(CPoint(lx1, wfRect.top + 4), CPoint(lx1, wfRect.bottom - 4));
            }
        } else {
            ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
            ctx->drawString(UTF8String("Select or load a sample to view 16 KB Peak Cache waveform & Edison loop markers"), wfRect, kCenterText, true);
        }

        ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(selZone && selZone->hasLoop ? "Edison Loop: ACTIVE (Equal-Power Cosine X-Fade)" : "Non-Destructive Wave View"),
                        CRect(34, 496, 610, 516), kLeftText, true);

        CRect rightBox(632, 128, kBaseWidth - 22, 522);
        drawPanel(ctx, rightBox, 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("AHDSR ENVELOPE & PRO FAKE ENGINE"), CRect(644, 132, 980, 152), kLeftText, true);

        CRect envRect(644, 156, 1086, 224);
        drawPanel(ctx, envRect, 3.0, pal.bg, pal.ink, 1.0);
        float aV = engine->getParameter(kParamEnvAttack);
        float hV = engine->getParameter(kParamEnvHold);
        float dV = engine->getParameter(kParamEnvDecay);
        float sV = engine->getParameter(kParamEnvSustain);
        double x0 = envRect.left + 12;
        double x1 = x0 + 25 + aV * 80;
        double x2 = x1 + 15 + hV * 70;
        double x3 = x2 + 25 + dV * 100;
        double x4 = envRect.right - 12;
        double yTop = envRect.top + 10;
        double yBot = envRect.bottom - 10;
        double ySus = yBot - sV * (yBot - yTop);
        if (auto path = VSTGUI::owned(ctx->createGraphicsPath())) {
            path->beginSubpath(CPoint(x0, yBot));
            path->addLine(CPoint(x1, yTop));
            path->addLine(CPoint(x2, yTop));
            path->addLine(CPoint(x3, ySus));
            path->addLine(CPoint(x4, yBot));
            ctx->setFrameColor(pal.accent);
            ctx->setLineWidth(2.0);
            ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
        }

        for (const auto& ctl : pageControls) {
            bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
        }

        int pbMode = static_cast<int>(std::round(engine->getParameter(kParamPlaybackMode) * 2.0f));
        const char* pbNames[3] = { "MODE: DFD LOOP", "MODE: ONE-SHOT", "MODE: LEGATO" };
        int chokeGrp = static_cast<int>(std::round(engine->getParameter(kParamChokeGroup) * 4.0f));
        char chokeBuf[32];
        if (chokeGrp == 0) std::snprintf(chokeBuf, sizeof(chokeBuf), "CHOKE: OFF");
        else std::snprintf(chokeBuf, sizeof(chokeBuf), "CHOKE: GRP %d", chokeGrp);

        for (const auto& btn : pageButtons) {
            bool act = false;
            const char* lbl = btn.label;
            if (btn.id == kActFakeRR) {
                act = engine->getParameter(kParamFakeRR) > 0.5f;
                lbl = act ? "FAKE RR: ON" : "FAKE RR: OFF";
            } else if (btn.id == kActFakeVel) {
                act = engine->getParameter(kParamFakeVel) > 0.5f;
                lbl = act ? "FAKE VEL: ON" : "FAKE VEL: OFF";
            } else if (btn.id == kActCycleMode) {
                lbl = pbNames[std::max(0, std::min(2, pbMode))];
                act = (pbMode != 0);
            } else if (btn.id == kActCycleChoke) {
                lbl = chokeBuf;
                act = (chokeGrp > 0);
            }
            drawActionBtn(ctx, pal, btn.rect, lbl, act);
        }
    }

    void drawBottomKeyboardArea(CDrawContext* ctx, const ThemePalette& pal, const CRect& area) {
        drawPanel(ctx, area, 5.0, pal.panel, pal.ink, 1.0);
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(hoverText), CRect(area.left + 12, area.top + 2, area.right - 12, area.top + 20), kLeftText, true);

        keyboardRect = CRect(area.left + 8, area.top + 22, area.right - 8, area.bottom - 6);
        const int startNote = 24, endNote = 84;
        const int numWhite = 36;
        double wWidth = keyboardRect.getWidth() / numWhite;

        int wIdx = 0;
        for (int n = startNote; n <= endNote; ++n) {
            if (isBlackKey(n)) continue;
            bool held = (n == mouseHeldNote) || engine->isMidiNoteHeld(n);
            bool isKs = (n >= 24 && n < 24 + kNumArticulations);
            CRect kr(keyboardRect.left + wIdx * wWidth, keyboardRect.top,
                       keyboardRect.left + (wIdx + 1) * wWidth - 1, keyboardRect.bottom);
            ctx->setFillColor(held ? pal.accent : (isKs ? pal.panelAlt : pal.keyWhite));
            ctx->setFrameColor(pal.ink);
            ctx->setLineWidth(1.0);
            ctx->drawRect(kr, kDrawFilledAndStroked);
            if (n % 12 == 0) {
                ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
                ctx->drawString(UTF8String(midiNoteToString(n)), CRect(kr.left, kr.bottom - 16, kr.right, kr.bottom - 2), kCenterText, true);
            }
            ++wIdx;
        }

        wIdx = 0;
        double bWidth = wWidth * 0.60;
        double bHeight = keyboardRect.getHeight() * 0.58;
        for (int n = startNote; n <= endNote; ++n) {
            if (!isBlackKey(n)) { ++wIdx; continue; }
            bool held = (n == mouseHeldNote) || engine->isMidiNoteHeld(n);
            double cx = keyboardRect.left + wIdx * wWidth;
            CRect kr(cx - bWidth * 0.5, keyboardRect.top, cx + bWidth * 0.5, keyboardRect.top + bHeight);
            ctx->setFillColor(held ? pal.accent : pal.keyBlack);
            ctx->setFrameColor(pal.ink);
            ctx->setLineWidth(1.0);
            ctx->drawRect(kr, kDrawFilledAndStroked);
        }
    }

    void drawSettingsModal(CDrawContext* ctx, const ThemePalette& pal) {
        ctx->setFillColor(CColor(0, 0, 0, 120));
        ctx->drawRect(getViewSize(), kDrawFilled);

        CRect modal(90, 62, kBaseWidth - 90, kBaseHeight - 42);
        drawPanel(ctx, modal, 8.0, pal.panel, pal.ink, 1.8);

        ctx->setFont(fontTitle); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("SETTINGS - 10 THEMES & DEFAULT SWITCH"), CRect(modal.left + 20, modal.top + 10, modal.right - 60, modal.top + 42), kLeftText, true);

        drawActionBtn(ctx, pal, CRect(modal.right - 50, modal.top + 14, modal.right - 16, modal.top + 40), "X", false);

        for (int t = 0; t < kNumThemes; ++t) {
            const ThemePalette& tp = getThemePalette(t);
            int col = t % 5;
            int row = t / 5;
            double cardW = 166.0;
            double cardH = 122.0;
            double gapX = 14.0;
            double startX = modal.left + 22.0 + col * (cardW + gapX);
            double startY = modal.top + 52.0 + row * (cardH + 14.0);
            CRect card(startX, startY, startX + cardW, startY + cardH);

            bool isActive = (t == activeTheme);
            bool isDefault = (t == prefs.defaultTheme);
            drawPanel(ctx, card, 5.0, tp.bg, isActive ? pal.accent : tp.ink, isActive ? 2.5 : 1.1);

            CRect dRect(card.left + 12, card.top + 12, card.left + 56, card.top + 56);
            ctx->setFillColor(tp.panel);
            ctx->setFrameColor(tp.accent);
            ctx->setLineWidth(1.6);
            ctx->drawEllipse(dRect, kDrawFilledAndStroked);

            if (isActive) {
                drawActionBtn(ctx, pal, CRect(card.right - 62, card.top + 8, card.right - 8, card.top + 26), "ACTIVE", true);
            }
            if (isDefault) {
                drawActionBtn(ctx, pal, CRect(card.right - 68, card.top + 30, card.right - 8, card.top + 48), "DEFAULT", false);
            }

            ctx->setFont(fontSmall); ctx->setFontColor(tp.ink);
            ctx->drawString(UTF8String(tp.name), CRect(card.left + 8, card.bottom - 26, card.right - 8, card.bottom - 6), kCenterText, true);
        }

        double rowY = modal.top + 326.0;
        bool curIsDefault = (activeTheme == prefs.defaultTheme) &&
                            (std::abs(currentZoom - prefs.defaultZoom) < 0.02) &&
                            (paperTextureOn == prefs.paperTexture);

        drawActionBtn(ctx, pal, CRect(modal.left + 22, rowY, modal.left + 188, rowY + 32),
                      curIsDefault ? "DEFAULT: ON" : "SET AS DEFAULT", curIsDefault);
        drawActionBtn(ctx, pal, CRect(modal.left + 198, rowY, modal.left + 332, rowY + 32),
                      "USE DEFAULT", false);
        drawActionBtn(ctx, pal, CRect(modal.left + 342, rowY, modal.left + 478, rowY + 32),
                      "RESET FACTORY", false);

        drawActionBtn(ctx, pal, CRect(modal.left + 492, rowY, modal.left + 622, rowY + 32),
                      paperTextureOn ? "PAPER: ON" : "PAPER: OFF", paperTextureOn);
        drawActionBtn(ctx, pal, CRect(modal.left + 632, rowY, modal.left + 742, rowY + 32),
                      engine->getParameter(kParamEcoMode) > 0.5f ? "ECO: ON" : "ECO: OFF",
                      engine->getParameter(kParamEcoMode) > 0.5f);
        drawActionBtn(ctx, pal, CRect(modal.left + 752, rowY, modal.left + 872, rowY + 32),
                      engine->getParameter(kParamCubicInterp) > 0.5f ? "CUBIC: ON" : "CUBIC: OFF",
                      engine->getParameter(kParamCubicInterp) > 0.5f);

        double zY = rowY + 42.0;
        const double zVals[6] = { 0.50, 0.75, 1.00, 1.25, 1.50, 1.75 };
        const char* zLbls[6]  = { "50%",  "75%",  "100%", "125%", "150%", "175%" };
        for (int i = 0; i < 6; ++i) {
            double zx = modal.left + 22.0 + i * 74.0;
            bool selZ = std::abs(currentZoom - zVals[i]) < 0.03;
            drawActionBtn(ctx, pal, CRect(zx, zY, zx + 66.0, zY + 30.0), zLbls[i], selZ);
        }
    }

    void handleSettingsClick(const CPoint& p) {
        CRect modal(90, 62, kBaseWidth - 90, kBaseHeight - 42);
        if (CRect(modal.right - 50, modal.top + 14, modal.right - 16, modal.top + 40).pointInside(p)) {
            settingsOpen = false;
            return;
        }
        if (!modal.pointInside(p)) {
            settingsOpen = false;
            return;
        }

        for (int t = 0; t < kNumThemes; ++t) {
            int col = t % 5;
            int row = t / 5;
            double startX = modal.left + 22.0 + col * 180.0;
            double startY = modal.top + 52.0 + row * 136.0;
            if (CRect(startX, startY, startX + 166.0, startY + 122.0).pointInside(p)) {
                activeTheme = t;
                return;
            }
        }

        double rowY = modal.top + 326.0;
        if (CRect(modal.left + 22, rowY, modal.left + 188, rowY + 32).pointInside(p)) {
            prefs.defaultTheme = activeTheme;
            prefs.defaultZoom = currentZoom;
            prefs.paperTexture = paperTextureOn;
            prefs.defaultEco = engine->getParameter(kParamEcoMode) > 0.5f;
            prefs.defaultCubic = engine->getParameter(kParamCubicInterp) > 0.5f;
            saveGlobalUserPrefs(prefs);
            return;
        }
        if (CRect(modal.left + 198, rowY, modal.left + 332, rowY + 32).pointInside(p)) {
            prefs = loadGlobalUserPrefs();
            activeTheme = prefs.defaultTheme;
            paperTextureOn = prefs.paperTexture;
            if (onZoomChange) onZoomChange(prefs.defaultZoom);
            return;
        }
        if (CRect(modal.left + 342, rowY, modal.left + 478, rowY + 32).pointInside(p)) {
            prefs = GlobalUserPrefs{};
            saveGlobalUserPrefs(prefs);
            activeTheme = prefs.defaultTheme;
            paperTextureOn = prefs.paperTexture;
            if (onZoomChange) onZoomChange(prefs.defaultZoom);
            return;
        }
        if (CRect(modal.left + 492, rowY, modal.left + 622, rowY + 32).pointInside(p)) {
            paperTextureOn = !paperTextureOn;
            return;
        }
        if (CRect(modal.left + 632, rowY, modal.left + 742, rowY + 32).pointInside(p)) {
            setParamFromUI(kParamEcoMode, engine->getParameter(kParamEcoMode) > 0.5f ? 0.0f : 1.0f);
            return;
        }
        if (CRect(modal.left + 752, rowY, modal.left + 872, rowY + 32).pointInside(p)) {
            setParamFromUI(kParamCubicInterp, engine->getParameter(kParamCubicInterp) > 0.5f ? 0.0f : 1.0f);
            return;
        }

        double zY = rowY + 42.0;
        const double zVals[6] = { 0.50, 0.75, 1.00, 1.25, 1.50, 1.75 };
        for (int i = 0; i < 6; ++i) {
            double zx = modal.left + 22.0 + i * 74.0;
            if (CRect(zx, zY, zx + 66.0, zY + 30.0).pointInside(p) && onZoomChange) {
                onZoomChange(zVals[i]);
                return;
            }
        }
    }

    void handleAction(int id) {
        if (id == kActTabMain) { currentPage = 0; rebuildControlsForPage(); }
        else if (id == kActTabMix) { currentPage = 1; rebuildControlsForPage(); }
        else if (id == kActTabEdit) { currentPage = 2; rebuildControlsForPage(); }
        else if (id == kActSettingsGear) { settingsOpen = !settingsOpen; }
        else if (id == kActEco) {
            setParamFromUI(kParamEcoMode, engine->getParameter(kParamEcoMode) > 0.5f ? 0.0f : 1.0f);
        } else if (id == kActPurge) {
            engine->purgeUnusedArticulations();
        } else if (id == kActPanic) {
            engine->panicAllVoices();
        } else if (id == kActFakeRR) {
            setParamFromUI(kParamFakeRR, engine->getParameter(kParamFakeRR) > 0.5f ? 0.0f : 1.0f);
        } else if (id == kActFakeVel) {
            setParamFromUI(kParamFakeVel, engine->getParameter(kParamFakeVel) > 0.5f ? 0.0f : 1.0f);
        } else if (id == kActOneShot) {
            setParamFromUI(kParamOneShot, engine->getParameter(kParamOneShot) > 0.5f ? 0.0f : 1.0f);
        } else if (id == kActCycleMode) {
            int cur = static_cast<int>(std::round(engine->getParameter(kParamPlaybackMode) * 2.0f));
            int next = (cur + 1) % 3;
            setParamFromUI(kParamPlaybackMode, static_cast<float>(next) / 2.0f);
        } else if (id == kActCycleChoke) {
            int cur = static_cast<int>(std::round(engine->getParameter(kParamChokeGroup) * 4.0f));
            int next = (cur + 1) % 5;
            setParamFromUI(kParamChokeGroup, static_cast<float>(next) / 4.0f);
        } else if (id == kActClearZones) {
            engine->clearAllZones();
        } else if (id == kActLoadWav) {
            openWavDialog();
        } else if (id == kActSavePreset) {
            openPresetDialog(true);
        } else if (id == kActLoadPreset) {
            openPresetDialog(false);
        } else if (id == kActZoomCycle && onZoomChange) {
            const double steps[6] = { 0.50, 0.75, 1.00, 1.25, 1.50, 1.75 };
            int nextIdx = 2;
            for (int i = 0; i < 6; ++i) {
                if (std::abs(currentZoom - steps[i]) < 0.04) { nextIdx = (i + 1) % 6; break; }
            }
            onZoomChange(steps[nextIdx]);
        } else if (id == kActMicCOn)  setParamFromUI(kParamMicCOn,  engine->getParameter(kParamMicCOn)  > 0.5f ? 0.0f : 1.0f);
        else if (id == kActMicTOn)  setParamFromUI(kParamMicTOn,  engine->getParameter(kParamMicTOn)  > 0.5f ? 0.0f : 1.0f);
        else if (id == kActMicAOn)  setParamFromUI(kParamMicAOn,  engine->getParameter(kParamMicAOn)  > 0.5f ? 0.0f : 1.0f);
        else if (id == kActMicOOn)  setParamFromUI(kParamMicOOn,  engine->getParameter(kParamMicOOn)  > 0.5f ? 0.0f : 1.0f);
        else if (id == kActEqOn)    setParamFromUI(kParamEqOn,    engine->getParameter(kParamEqOn)    > 0.5f ? 0.0f : 1.0f);
        else if (id == kActWidthOn) setParamFromUI(kParamWidthOn, engine->getParameter(kParamWidthOn) > 0.5f ? 0.0f : 1.0f);
        else if (id == kActPunchOn) setParamFromUI(kParamPunchOn, engine->getParameter(kParamPunchOn) > 0.5f ? 0.0f : 1.0f);
        else if (id == kActReverbOn)setParamFromUI(kParamReverbOn,engine->getParameter(kParamReverbOn)> 0.5f ? 0.0f : 1.0f);
        else if (id >= kActArt0 && id < kActArt0 + kNumArticulations) {
            int art = id - kActArt0;
            setParamFromUI(kParamArticulation, static_cast<float>(art) / static_cast<float>(kNumArticulations - 1));
        }
    }

    void setParamFromUI(ParamID id, float val, bool wrapEdit = true) {
        engine->setParameter(id, val);
        if (controller) {
            if (wrapEdit) controller->beginEdit(id);
            controller->setParamNormalized(id, val);
            controller->performEdit(id, val);
            if (wrapEdit) controller->endEdit(id);
        }
    }

    void openWavDialog() {
        if (!getFrame()) return;
        if (auto selector = VSTGUI::owned(CNewFileSelector::create(getFrame(), CNewFileSelector::kSelectFile))) {
            selector->setAllowMultiFileSelection(true);
            selector->setTitle("Kortex - Load .WAV Samples");
            selector->addFileExtension(CFileExtension("WAV Audio", "wav"));
            selector->run([this](CNewFileSelector* sel) {
                std::vector<std::string> files;
                uint32_t n = sel->getNumSelectedFiles();
                for (uint32_t i = 0; i < n; ++i) {
                    if (auto p = sel->getSelectedFile(i)) files.emplace_back(p);
                }
                if (!files.empty() && engine) engine->loadFilesAsync(files, false);
            });
        }
    }

    void openPresetDialog(bool isSave) {
        if (!getFrame()) return;
        auto style = isSave ? CNewFileSelector::kSelectSaveFile : CNewFileSelector::kSelectFile;
        if (auto selector = VSTGUI::owned(CNewFileSelector::create(getFrame(), style))) {
            selector->setTitle(isSave ? "Save Kortex Preset (.kortex)" : "Load Kortex Preset (.kortex)");
            selector->setDefaultExtension(CFileExtension("Kortex Preset", "kortex"));
            selector->addFileExtension(CFileExtension("Kortex Preset", "kortex"));
            selector->run([this, isSave](CNewFileSelector* sel) {
                if (sel->getNumSelectedFiles() > 0) {
                    if (auto p = sel->getSelectedFile(0)) {
                        std::string path(p);
                        if (isSave) {
                            if (path.size() < 7 || path.substr(path.size() - 7) != ".kortex") path += ".kortex";
                            engine->saveKortexPreset(path);
                        } else {
                            engine->loadKortexPreset(path);
                        }
                    }
                }
            });
        }
    }

    void drawPanel(CDrawContext* ctx, const CRect& r, double rad, const CColor& fill, const CColor& stroke, double lw) {
        if (auto path = VSTGUI::owned(ctx->createGraphicsPath())) {
            path->addRoundRect(r, rad);
            ctx->setFillColor(fill);
            ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
            ctx->setFrameColor(stroke);
            ctx->setLineWidth(lw);
            ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
        }
    }

    void drawActionBtn(CDrawContext* ctx, const ThemePalette& pal, const CRect& r, const char* lbl, bool active) {
        drawPanel(ctx, r, 4.0, active ? pal.accent : pal.panelAlt, active ? pal.ink : pal.muted, active ? 1.6 : 1.0);
        ctx->setFont(fontSmall);
        ctx->setFontColor(active ? (pal.lightPaper ? CColor(255, 255, 255, 255) : CColor(18, 18, 18, 255)) : pal.ink);
        ctx->drawString(UTF8String(lbl), r, kCenterText, true);
    }

    void drawPageTab(CDrawContext* ctx, const ThemePalette& pal, const CRect& r, const char* lbl, bool sel) {
        drawPanel(ctx, r, 4.0, sel ? pal.panelAlt : pal.panel, sel ? pal.accent : pal.ink, sel ? 1.8 : 1.0);
        ctx->setFont(fontHeader);
        ctx->setFontColor(sel ? pal.accent : pal.ink);
        ctx->drawString(UTF8String(lbl), r, kCenterText, true);
    }

    void drawVerticalMeter(CDrawContext* ctx, const CRect& r, const ThemePalette& pal, float pL, float pR) {
        double midX = r.left + r.getWidth() * 0.5;
        int dots = 22;
        double stepY = r.getHeight() / dots;
        for (int i = 0; i < dots; ++i) {
            float lvl = 1.0f - (static_cast<float>(i) / static_cast<float>(dots));
            double y = r.top + i * stepY + 2.0;
            bool litL = pL >= lvl;
            bool litR = pR >= lvl;
            CColor cL = litL ? (lvl > 0.85f ? CColor(210, 72, 65, 255) : pal.accent) : pal.panel;
            CColor cR = litR ? (lvl > 0.85f ? CColor(210, 72, 65, 255) : pal.accent) : pal.panel;
            ctx->setFillColor(cL);
            ctx->drawRect(CRect(midX - 9, y, midX - 2, y + stepY - 3), kDrawFilled);
            ctx->setFillColor(cR);
            ctx->drawRect(CRect(midX + 2, y, midX + 9, y + stepY - 3), kDrawFilled);
        }
    }

    std::string formatVal(ParamID id, float v) {
        char buf[32];
        if (id == kParamMasterVol) {
            float db = normToMasterDb(v);
            if (db <= -90.0f) return "-inf";
            std::snprintf(buf, sizeof(buf), "%+.1f dB", db);
            return buf;
        }
        if (id == kParamMicC || id == kParamMicT || id == kParamMicA || id == kParamMicO) {
            float db = normToFaderDb(v);
            if (db <= -95.0f) return "-inf";
            std::snprintf(buf, sizeof(buf), "%+.1f", db);
            return buf;
        }
        if (id == kParamTune) {
            std::snprintf(buf, sizeof(buf), "%+.0f ct", (v - 0.5f) * 200.0f);
            return buf;
        }
        if (id == kParamMasterPan) {
            float p = (v - 0.5f) * 200.0f;
            if (std::abs(p) < 1.0f) return "C";
            std::snprintf(buf, sizeof(buf), p < 0 ? "%.0fL" : "%.0fR", std::abs(p));
            return buf;
        }
        if (id == kParamTightness) {
            std::snprintf(buf, sizeof(buf), "%.0f ms", v * 120.0f);
            return buf;
        }
        if (id == kParamRelease) {
            std::snprintf(buf, sizeof(buf), "%.0f ms", (0.015f + v * v * 3.985f) * 1000.0f);
            return buf;
        }
        if (id == kParamGlideMs) {
            std::snprintf(buf, sizeof(buf), "%.0f ms", 5.0f + v * 295.0f);
            return buf;
        }
        if (id == kParamEqLow || id == kParamEqMid || id == kParamEqAir) {
            std::snprintf(buf, sizeof(buf), "%+.1f dB", (v - 0.5f) * 18.0f);
            return buf;
        }
        std::snprintf(buf, sizeof(buf), "%.0f%%", v * 100.0f);
        return buf;
    }

    void drawSliderControl(CDrawContext* ctx, const ThemePalette& pal, const SliderControlDef& c, float val, bool hi) {
        if (c.kind == kKindHeroDial) {
            double cx = c.rect.left + c.rect.getWidth() * 0.5;
            double cy = c.rect.top + c.rect.getHeight() * 0.5 - 6.0;
            double r = std::min(c.rect.getWidth(), c.rect.getHeight()) * 0.36;

            int ticks = 48;
            for (int i = 0; i <= ticks; ++i) {
                double frac = static_cast<double>(i) / ticks;
                double ang = (135.0 + frac * 270.0) * (kPi / 180.0);
                double px = cx + std::cos(ang) * (r + 14.0);
                double py = cy + std::sin(ang) * (r + 14.0);
                ctx->setFillColor(frac <= val ? pal.accent : pal.muted);
                ctx->drawEllipse(CRect(px - 2.0, py - 2.0, px + 2.0, py + 2.0), kDrawFilled);
            }

            ctx->setFillColor(pal.panelAlt);
            ctx->setFrameColor(hi ? pal.accent : pal.ink);
            ctx->setLineWidth(hi ? 2.4 : 1.6);
            ctx->drawEllipse(CRect(cx - r, cy - r, cx + r, cy + r), kDrawFilledAndStroked);

            double ang = (135.0 + val * 270.0) * (kPi / 180.0);
            double dotX = cx + std::cos(ang) * (r * 0.78);
            double dotY = cy + std::sin(ang) * (r * 0.78);
            ctx->setFillColor(pal.accent);
            ctx->drawEllipse(CRect(dotX - 6.0, dotY - 6.0, dotX + 6.0, dotY + 6.0), kDrawFilled);

            ctx->setFont(fontBody); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String(formatVal(c.paramId, val)), CRect(cx - 42, cy - 10, cx + 42, cy + 10), kCenterText, true);

            ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String(c.label), CRect(c.rect.left, c.rect.bottom - 22, c.rect.right, c.rect.bottom), kCenterText, true);
            return;
        }

        if (c.kind == kKindRotaryKnob) {
            double cx = c.rect.left + c.rect.getWidth() * 0.5;
            double r = std::min(16.0, c.rect.getHeight() * 0.30);
            double cy = c.rect.top + r + 2.0;
            ctx->setFillColor(pal.panelAlt);
            ctx->setFrameColor(hi ? pal.accent : pal.ink);
            ctx->setLineWidth(1.4);
            ctx->drawEllipse(CRect(cx - r, cy - r, cx + r, cy + r), kDrawFilledAndStroked);

            double ang = (135.0 + val * 270.0) * (kPi / 180.0);
            ctx->setFrameColor(pal.accent);
            ctx->setLineWidth(2.0);
            ctx->drawLine(CPoint(cx, cy), CPoint(cx + std::cos(ang) * (r * 0.85), cy + std::sin(ang) * (r * 0.85)));

            ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String(c.label), CRect(c.rect.left, cy + r + 2, c.rect.right, c.rect.bottom), kCenterText, true);
            return;
        }

        if (c.kind == kKindVerticalFader) {
            double cx = c.rect.left + c.rect.getWidth() * 0.5;
            double topY = c.rect.top + 8.0;
            double botY = c.rect.bottom - 34.0;
            int dots = 24;
            for (int i = 0; i <= dots; ++i) {
                double f = static_cast<double>(i) / dots;
                double py = botY - f * (botY - topY);
                ctx->setFillColor(f <= val ? pal.accent : pal.muted);
                ctx->drawEllipse(CRect(cx - 1.6, py - 1.6, cx + 1.6, py + 1.6), kDrawFilled);
            }
            double thumbY = botY - val * (botY - topY);
            drawPanel(ctx, CRect(cx - 11, thumbY - 6, cx + 11, thumbY + 6), 4.0, pal.handle, pal.ink, 1.4);

            ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String(c.label), CRect(c.rect.left - 8, c.rect.bottom - 26, c.rect.right + 8, c.rect.bottom - 12), kCenterText, true);
            ctx->setFontColor(pal.muted);
            ctx->drawString(UTF8String(formatVal(c.paramId, val)), CRect(c.rect.left - 8, c.rect.bottom - 12, c.rect.right + 8, c.rect.bottom + 2), kCenterText, true);
            return;
        }

        // kKindHorizontalSlider: crisp label on top-left, value on top-right, track & thumb below
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(c.label), CRect(c.rect.left + 2, c.rect.top, c.rect.right - 56, c.rect.top + 14), kLeftText, true);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(formatVal(c.paramId, val)), CRect(c.rect.right - 64, c.rect.top, c.rect.right - 2, c.rect.top + 14), kRightText, true);

        double trackY = c.rect.top + c.rect.getHeight() * 0.72;
        double x0 = c.rect.left + 8.0;
        double x1 = c.rect.right - 8.0;
        ctx->setFrameColor(pal.muted);
        ctx->setLineWidth(2.0);
        ctx->drawLine(CPoint(x0, trackY), CPoint(x1, trackY));

        double px = x0 + val * (x1 - x0);
        ctx->setFrameColor(pal.accent);
        ctx->setLineWidth(2.6);
        if (c.bipolar) {
            double midX = (x0 + x1) * 0.5;
            ctx->drawLine(CPoint(midX, trackY), CPoint(px, trackY));
        } else {
            ctx->drawLine(CPoint(x0, trackY), CPoint(px, trackY));
        }
        ctx->setFillColor(hi ? pal.accent : pal.handle);
        ctx->setFrameColor(pal.ink);
        ctx->setLineWidth(1.2);
        ctx->drawEllipse(CRect(px - 6.0, trackY - 6.0, px + 6.0, trackY + 6.0), kDrawFilledAndStroked);
    }

    static bool isBlackKey(int midi) {
        int m = midi % 12;
        return (m == 1 || m == 3 || m == 6 || m == 8 || m == 10);
    }

    int hitTestKeyboard(const CPoint& p) const {
        if (!keyboardRect.pointInside(p)) return -1;
        const int startNote = 24, endNote = 84, numWhite = 36;
        double wWidth = keyboardRect.getWidth() / numWhite;
        double bWidth = wWidth * 0.60;
        double bHeight = keyboardRect.getHeight() * 0.58;

        int wIdx = 0;
        for (int n = startNote; n <= endNote; ++n) {
            if (!isBlackKey(n)) { ++wIdx; continue; }
            double cx = keyboardRect.left + wIdx * wWidth;
            if (CRect(cx - bWidth * 0.5, keyboardRect.top, cx + bWidth * 0.5, keyboardRect.top + bHeight).pointInside(p)) return n;
        }
        wIdx = 0;
        for (int n = startNote; n <= endNote; ++n) {
            if (isBlackKey(n)) continue;
            if (CRect(keyboardRect.left + wIdx * wWidth, keyboardRect.top, keyboardRect.left + (wIdx + 1) * wWidth, keyboardRect.bottom).pointInside(p)) return n;
            ++wIdx;
        }
        return -1;
    }

    EditController* controller = nullptr;
    SamplerEngine* engine = nullptr;
    std::function<void(double)> onZoomChange;
    SharedPointer<KortexDropTarget> dropTarget;

    SharedPointer<CFontDesc> fontTitle, fontHeader, fontBody, fontSmall;
    GlobalUserPrefs prefs{};
    int activeTheme = 0;
    bool paperTextureOn = true;
    int currentPage = 0;
    bool settingsOpen = false;
    double currentZoom = 1.0;

    std::vector<SliderControlDef> topControls, pageControls;
    std::vector<ActionBtnDef> topButtons, presetButtons, pageTabs, pageButtons;
    CRect keyboardRect;

    SliderControlDef draggingCtl{};
    bool isDraggingCtl = false;
    double dragStartX = 0.0, dragStartY = 0.0;
    float dragStartVal = 0.0f;
    int mouseHeldNote = -1;
    std::string hoverText = "Hover over controls for contextual details  |  Drag .WAV or .kortex anywhere";
};

class KortexEditor : public VSTGUIEditor {
public:
    KortexEditor(EditController* ctrl, SamplerEngine* eng)
        : VSTGUIEditor(ctrl), engine(eng) {
        GlobalUserPrefs p = loadGlobalUserPrefs();
        zoomFactor = p.defaultZoom;
        if (engine) {
            engine->setParameter(kParamEcoMode, p.defaultEco ? 1.0f : 0.0f);
            engine->setParameter(kParamCubicInterp, p.defaultCubic ? 1.0f : 0.0f);
        }
        int32 w = static_cast<int32>(std::round(kBaseWidth * zoomFactor));
        int32 h = static_cast<int32>(std::round(kBaseHeight * zoomFactor));
        setRect(ViewRect(0, 0, w, h));
    }

    bool PLUGIN_API open(void* parent, const PlatformType& platformType) SMTG_OVERRIDE {
        int32 w = static_cast<int32>(std::round(kBaseWidth * zoomFactor));
        int32 h = static_cast<int32>(std::round(kBaseHeight * zoomFactor));
        CRect frameSize(0, 0, w, h);
        frame = new CFrame(frameSize, this);
        if (!frame) return false;
        if (!frame->open(parent, platformType)) {
            frame->forget();
            frame = nullptr;
            return false;
        }

        canvas = new KortexProView(CRect(0, 0, kBaseWidth, kBaseHeight), getController(), engine, [this](double z) {
            applyZoom(z);
        });
        frame->addView(canvas);
        applyZoom(zoomFactor);

        uiTimer = VSTGUI::makeOwned<CVSTGUITimer>([this](CVSTGUITimer*) {
            if (canvas) canvas->invalid();
        }, 33);

        return true;
    }

    void PLUGIN_API close() SMTG_OVERRIDE {
        if (uiTimer) {
            uiTimer->stop();
            uiTimer = nullptr;
        }
        canvas = nullptr;
        if (frame) {
            frame->forget();
            frame = nullptr;
        }
    }

    tresult PLUGIN_API canResize() SMTG_OVERRIDE { return kResultTrue; }

    tresult PLUGIN_API onSize(ViewRect* newSize) SMTG_OVERRIDE {
        if (!newSize) return kResultFalse;
        tresult res = VSTGUIEditor::onSize(newSize);
        if (frame && newSize->getWidth() > 0 && newSize->getHeight() > 0) {
            double zx = static_cast<double>(newSize->getWidth()) / static_cast<double>(kBaseWidth);
            double zy = static_cast<double>(newSize->getHeight()) / static_cast<double>(kBaseHeight);
            zoomFactor = std::max(0.5, std::min(1.75, std::min(zx, zy)));
            if (canvas) canvas->setCurrentZoom(zoomFactor);
            frame->setZoom(zoomFactor);
            frame->setSize(newSize->getWidth(), newSize->getHeight());
            frame->invalid();
        }
        return res;
    }

    tresult PLUGIN_API checkSizeConstraint(ViewRect* newSize) SMTG_OVERRIDE {
        if (!newSize) return kResultFalse;
        int32 minW = kBaseWidth / 2;
        int32 minH = kBaseHeight / 2;
        if (newSize->getWidth() < minW) newSize->right = newSize->left + minW;
        if (newSize->getHeight() < minH) newSize->bottom = newSize->top + minH;
        return kResultTrue;
    }

private:
    void applyZoom(double z) {
        zoomFactor = std::max(0.5, std::min(1.75, z));
        int32 newW = static_cast<int32>(std::round(kBaseWidth * zoomFactor));
        int32 newH = static_cast<int32>(std::round(kBaseHeight * zoomFactor));
        if (canvas) canvas->setCurrentZoom(zoomFactor);
        if (frame) {
            frame->setZoom(zoomFactor);
            frame->setSize(newW, newH);
        }
        ViewRect vr(0, 0, newW, newH);
        setRect(vr);
        if (plugFrame) {
            plugFrame->resizeView(this, &vr);
        }
        if (frame) frame->invalid();
    }

    SamplerEngine* engine = nullptr;
    KortexProView* canvas = nullptr;
    SharedPointer<CVSTGUITimer> uiTimer;
    double zoomFactor = 1.0;
};

} // namespace

namespace Kortex {

Steinberg::IPlugView* createKortexEditor(Steinberg::Vst::EditController* controller, SamplerEngine* engine) {
    return new KortexEditor(controller, engine);
}

} // namespace Kortex
