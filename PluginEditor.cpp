#include "SamplerEngine.h"

#include "public.sdk/source/vst/vstguieditor.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cview.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cgraphicstransform.h"
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/platform/platformfactory.h"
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
          CColor(245, 240, 228, 255), CColor(239, 232, 217, 255), CColor(231, 222, 202, 255),
          CColor(42, 38, 34, 255),   CColor(115, 106, 94, 255),  CColor(184, 134, 54, 255),
          CColor(236, 228, 210, 255),CColor(250, 246, 236, 255), CColor(58, 53, 47, 255), true },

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
          CColor(238, 224, 196, 255),CColor(242, 230, 206, 255), CColor(74, 52, 34, 255), true },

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
          CColor(246, 249, 252, 255),CColor(250, 252, 255, 255), CColor(46, 58, 72, 255), true },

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
    kActCollectPack,
    kActPanic,
    kActSettingsGear,

    kActTabMain = 120,
    kActTabMix,
    kActTabEdit,
    kActTabDesign,

    // Main / Mix / Global
    kActFakeRR = 140,
    kActFakeVel,
    kActOneShot,
    kActLoadWav,
    kActClearZones,
    kActZoomCycle,
    kActArpOn,
    kActMultiOutOn,

    // Mix Page Mic presets & controls
    kActMicPresetClose = 150,
    kActMicPresetClassic,
    kActMicPresetWide,
    kActMicPresetEpic,
    kActMicCOn = 160,
    kActMicTOn,
    kActMicAOn,
    kActMicOOn,
    kActMicCMute,
    kActMicTMute,
    kActMicAMute,
    kActMicOMute,
    kActMicCSolo,
    kActMicTSolo,
    kActMicASolo,
    kActMicOSolo,
    kActMicCBus,
    kActMicTBus,
    kActMicABus,
    kActMicOBus,
    kActEqOn,
    kActWidthOn,
    kActPunchOn,
    kActReverbOn,

    // Articulation selection & Multi-Out bus cycling
    kActArt0 = 200,         // 200..205
    kActArtBus0 = 210,      // 210..215

    // Edit Page controls
    kActEditSubWave = 230,
    kActEditSubEnv,
    kActEditSubFake,
    kActAutoMap,
    kActSplitVel,
    kActFillGaps,
    kActCycleRrFilter,
    kActDeleteZone,

    // Zone Inspector actions
    kActZoneRootMinus = 250,
    kActZoneRootPlus,
    kActZoneGainMinus,
    kActZoneGainPlus,
    kActZonePanCycle,
    kActZoneTuneMinus,
    kActZoneTunePlus,
    kActZoneChokeCycle,
    kActZoneBusCycle,
    kActZoneRevToggle,
    kActZonePhaseToggle,
    kActZoneRelTrigToggle,
    kActZoneVelXfadeToggle,

    // Wave Editor actions
    kActWaveLoopMode = 270,
    kActWaveZeroCross,
    kActWaveAutoTrim,
    kActWaveNorm,
    kActWaveAudition,
    kActWaveZoomIn,
    kActWaveZoomOut,

    // Env / Vel / Arp / RR actions
    kActCycleMode = 290,
    kActCycleChoke,
    kActVelSCurveToggle,
    kActVelCurveLinear,
    kActRrModeCycle,
    kActArpRateCycle,
    kActArpScaleCycle,
    kActArpOctToggle,

    // Design Page actions
    kActDesignTmpl0 = 310,  // 310..312
    kActDesignTitleCycle = 315,
    kActDesignLoadSkin,
    kActDesignClearSkin,
    kActDesignResetLayout,
    kActDesignVis0 = 320,   // 320..327

    // Drum Pad triggers (Template 1)
    kActDrumPad0 = 340      // 340..347
};

class KortexDropTarget : public DropTargetAdapter {
public:
    using Callback = std::function<void(const std::vector<std::string>&, CPoint)>;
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
            callback(files, data.pos);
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
        fontTitle  = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 24, kBoldFace);
        fontHeader = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 12, kBoldFace);
        fontBody   = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 11, kNormalFace);
        fontSmall  = VSTGUI::makeOwned<CFontDesc>("Segoe UI", 10, kNormalFace);

        prefs = loadGlobalUserPrefs();
        activeTheme = prefs.defaultTheme;
        paperTextureOn = prefs.paperTexture;

        dropTarget = VSTGUI::makeOwned<KortexDropTarget>([this](const std::vector<std::string>& files, CPoint pos) {
            if (!engine) return;
            if (files.size() == 1 && files[0].size() > 7) {
                std::string ext = files[0].substr(files[0].size() - 7);
                for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (ext == ".kortex") {
                    engine->loadKortexPreset(files[0]);
                    refreshCustomSkinBitmap();
                    rebuildControlsForPage();
                    invalid();
                    return;
                }
            }
            int dropKey = -1;
            if (currentPage == 2 && mapGridRect.pointInside(pos)) {
                double normX = (pos.x - mapGridRect.left) / std::max(1.0, mapGridRect.getWidth());
                dropKey = std::max(24, std::min(108, 24 + static_cast<int>(normX * 84.0)));
            }
            engine->loadFilesAsync(files, false, dropKey);
        });

        refreshCustomSkinBitmap();
        rebuildControlsForPage();
    }

    SharedPointer<IDropTarget> getDropTarget() override { return dropTarget; }
    void setCurrentZoom(double z) { currentZoom = z; }
    double getCurrentZoom() const { return currentZoom; }
    const GlobalUserPrefs& getPrefs() const { return prefs; }

    void draw(CDrawContext* ctx) override {
        const ThemePalette& pal = getThemePalette(activeTheme);
        ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);

        // 1. Paper Sketch Base + Architectural Grid + Subtle Grain
        ctx->setFillColor(pal.bg);
        ctx->drawRect(getViewSize(), kDrawFilled);

        if (paperTextureOn) {
            CColor gridCol = pal.lightPaper ? CColor(214, 204, 186, 130) : CColor(255, 255, 255, 14);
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

        // 3. Brand & Preset Header Bar (y: 46..84)
        drawPanel(ctx, CRect(10, 46, kBaseWidth - 10, 84), 5.0, pal.panel, pal.ink, 1.1);
        drawHexEmblem(ctx, CPoint(32, 65), 11.0, pal.ink, pal.accent);
        ctx->setFont(fontHeader);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("NOISE MU6IX"), CRect(48, 52, 165, 68), kLeftText, true);
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String("STUDIO"), CRect(48, 66, 165, 80), kLeftText, true);

        auto snap = engine->getZoneSnapshot();
        int zCount = snap ? static_cast<int>(snap->zones.size()) : 0;
        char presetLabel[128];
        if (zCount > 0) {
            std::snprintf(presetLabel, sizeof(presetLabel), "<  %s (%d zones)  >",
                          getArticulationName(engine->getActiveArticulation()), zCount);
        } else {
            std::snprintf(presetLabel, sizeof(presetLabel), "<  Long Strings: Cine Ensemble  >");
        }
        drawPanel(ctx, CRect(240, 51, 610, 79), 4.0, pal.panelAlt, pal.ink, 1.1);
        ctx->setFont(fontBody);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(presetLabel), CRect(246, 51, 604, 79), kCenterText, true);

        ctx->setFont(fontTitle);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("KORTEX"), CRect(624, 48, 730, 82), kLeftText, true);
        char verBadge[32];
        std::snprintf(verBadge, sizeof(verBadge), "v%s", KORTEX_VERSION_STR);
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.accent);
        ctx->drawString(UTF8String(verBadge), CRect(732, 58, 780, 76), kLeftText, true);

        for (const auto& btn : presetButtons) {
            drawActionBtn(ctx, pal, btn.rect, btn.label, false);
        }

        // 4. Centered 4-Page Tabs: MAIN | MIX | EDIT | DESIGN + CREATOR MODE badge
        for (const auto& tab : pageTabs) {
            bool isSel = (!settingsOpen) &&
                         ((tab.id == kActTabMain   && currentPage == 0) ||
                          (tab.id == kActTabMix    && currentPage == 1) ||
                          (tab.id == kActTabEdit   && currentPage == 2) ||
                          (tab.id == kActTabDesign && currentPage == 3));
            drawPageTab(ctx, pal, tab.rect, tab.label, isSel);
        }

        drawPanel(ctx, CRect(972, 91, 1106, 113), 4.0, pal.panelAlt, pal.accent, 1.1);
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.accent);
        ctx->drawString(UTF8String("CREATOR MODE"), CRect(972, 91, 1106, 113), kCenterText, true);

        ctx->setFrameColor(pal.ink);
        ctx->setLineWidth(1.0);
        ctx->drawLine(CPoint(18, 120), CPoint(kBaseWidth - 18, 120));

        // 5. Active Page Body (y: 124..534)
        CRect pageBody(10, 124, kBaseWidth - 10, 534);
        if (currentPage == 0) {
            drawMainPage(ctx, pal, pageBody);
        } else if (currentPage == 1) {
            drawMixPage(ctx, pal, pageBody);
        } else if (currentPage == 2) {
            drawEditPage(ctx, pal, pageBody);
        } else {
            drawDesignPage(ctx, pal, pageBody);
        }

        // 6. Bottom Info & Virtual Piano Keyboard (y: 540..670)
        drawBottomKeyboardArea(ctx, pal, CRect(10, 540, kBaseWidth - 10, kBaseHeight - 10));

        // 7. Settings Modal Overlay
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

        // Edit Page special interactive areas: 2D Mapping Grid, Wave Editor markers, 16-Step Arp Bars
        if (currentPage == 2) {
            if (handleEditMapMouseDown(p)) { event.consumed = true; invalid(); return; }
            if (editSubTab == 0 && handleWaveMouseDown(p)) { event.consumed = true; invalid(); return; }
            if (editSubTab == 2 && handleArpBarsClick(p)) { event.consumed = true; invalid(); return; }
        }

        // Design Page interactive areas: Skin Opacity slider & Live Drag & Place Preview
        if (currentPage == 3) {
            if (skinOpacityRect.pointInside(p)) {
                isDraggingSkinOpacity = true;
                updateSkinOpacityFromPoint(p);
                event.consumed = true;
                invalid();
                return;
            }
            if (handleDesignPreviewMouseDown(p)) {
                event.consumed = true;
                invalid();
                return;
            }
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

        // Inline mini keyboard in Edit Page OR main bottom piano keyboard
        if (currentPage == 2 && editMiniKeyRect.pointInside(p)) {
            int note = hitTestKeyboardRect(p, editMiniKeyRect, 24, 108, 49);
            if (note >= 0) {
                mouseHeldNote = note;
                engine->noteOn(note, 0.85f);
                event.consumed = true;
                invalid();
                return;
            }
        }
        if (keyboardRect.pointInside(p)) {
            int note = hitTestKeyboardRect(p, keyboardRect, 24, 84, 36);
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

        if (isDraggingSkinOpacity) {
            updateSkinOpacityFromPoint(p);
            event.consumed = true;
            invalid();
            return;
        }
        if (draggingDesignWidget >= 0) {
            handleDesignPreviewMouseMove(p);
            event.consumed = true;
            invalid();
            return;
        }
        if (mapDragMode != kMapDragNone) {
            handleEditMapMouseMove(p);
            event.consumed = true;
            invalid();
            return;
        }
        if (waveDragMarker >= 0) {
            handleWaveMouseMove(p);
            event.consumed = true;
            invalid();
            return;
        }
        if (isDraggingArpBars && arpBarsRect.pointInside(p)) {
            handleArpBarsClick(p);
            event.consumed = true;
            invalid();
            return;
        }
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
            int n = hitTestKeyboardRect(p, keyboardRect, 24, 84, 36);
            if (n >= 0) {
                static char noteTip[80];
                std::snprintf(noteTip, sizeof(noteTip), "Piano Key %s (MIDI %d) - Click or play MIDI", midiNoteToString(n).c_str(), n);
                foundDesc = noteTip;
            }
        }
        const char* nextTip = foundDesc ? foundDesc : "Creator Mode  |  Drag & Drop .WAV onto Mapping Grid or load .kortex presets";
        if (hoverText != nextTip) {
            hoverText = nextTip;
            invalid();
        }
    }

    void onMouseUpEvent(MouseUpEvent& event) override {
        if (isDraggingSkinOpacity) { isDraggingSkinOpacity = false; event.consumed = true; }
        if (draggingDesignWidget >= 0) { draggingDesignWidget = -1; rebuildControlsForPage(); event.consumed = true; invalid(); }
        if (mapDragMode != kMapDragNone) { mapDragMode = kMapDragNone; event.consumed = true; invalid(); }
        if (waveDragMarker >= 0) { waveDragMarker = -1; event.consumed = true; invalid(); }
        if (isDraggingArpBars) { isDraggingArpBars = false; event.consumed = true; }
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
    void refreshCustomSkinBitmap() {
        if (!engine) return;
        DesignLayoutState ds = engine->getDesignState();
        if (ds.customSkinPath == loadedSkinPath) return;
        loadedSkinPath = ds.customSkinPath;
        customSkinBitmap = nullptr;
        if (!loadedSkinPath.empty()) {
            if (auto pb = getPlatformFactory().createBitmapFromPath(loadedSkinPath.c_str())) {
                customSkinBitmap = VSTGUI::owned(new CBitmap(pb));
            }
        }
    }

    static CRect shiftRect(CRect r, double dx, double dy) {
        r.offset(dx, dy);
        return r;
    }

    void rebuildControlsForPage() {
        pageControls.clear();
        pageButtons.clear();

        topControls = {
            { kParamTune,      "TUNE", "Fine tuning (-100 to +100 cents)",   0.50f, CRect(370, 10, 466, 38), kKindHorizontalSlider, true },
            { kParamMasterPan, "PAN",  "Master stereo pan (Center = 0)",      0.50f, CRect(478, 10, 574, 38), kKindHorizontalSlider, true },
            { kParamMasterVol, "VOL",  "Master output level (0 dB centered)", 0.75f, CRect(586, 10, 760, 38), kKindHorizontalSlider, false }
        };

        topButtons = {
            { kActEco,          "ECO",   "Eco Mode: 24 voices + fast linear path for low-CPU laptops", CRect(776, 12, 824, 36) },
            { kActPurge,        "PURGE", "Purge unused articulations from RAM to save memory",         CRect(830, 12, 888, 36) },
            { kActZoomCycle,    "100%",  "Cycle UI zoom (50%..175%) or open CFG for exact %",          CRect(894, 12, 954, 36) },
            { kActSettingsGear, "CFG",   "Settings: 10 Themes, Global Default Switch & Polyphony",     CRect(960, 12, 1054, 36) },
            { kActPanic,        "!",     "MIDI Panic: Stop all sounding notes immediately",            CRect(1060, 12, 1102, 36) }
        };

        presetButtons = {
            { kActSavePreset,  "SAVE", "Save current samples, mapping & layout as .kortex preset",  CRect(788, 52, 842, 78) },
            { kActLoadPreset,  "LOAD", "Load a saved .kortex preset",                               CRect(848, 52, 902, 78) },
            { kActCollectPack, "PACK", "Collect & Save: Copies all WAVs & Skin into portable pack", CRect(908, 52, 974, 78) },
            { kActLoadWav,     "+WAV", "Load .WAV files into active articulation (Auto-Map)",       CRect(980, 52, 1102, 78) }
        };

        pageTabs = {
            { kActTabMain,   "MAIN",   "Main Performance Page: Faders, Hero Dial, Articulations & Musical Controls", CRect(336, 89, 434, 115) },
            { kActTabMix,    "MIX",    "Mix Page: Stage Mic Mixer, Multi-Out (St. 1-8) & Studio FX Rack",            CRect(442, 89, 540, 115) },
            { kActTabEdit,   "EDIT",   "Edit Page: Pro 2D Piano Mapping, Zone Inspector, Wave Editor, Env & Arp",    CRect(548, 89, 646, 115) },
            { kActTabDesign, "DESIGN", "Design Page: Visual UI Customizer (Templates, Skin & Drag-Place Layout)",    CRect(654, 89, 764, 115) }
        };

        DesignLayoutState ds = engine->getDesignState();

        if (currentPage == 0) {
            if (ds.templateId == 1) {
                // TEMPLATE 1: DRUM / PERC PADS (8 Trigger Pads on Left + Performance Controls on Right)
                for (int i = 0; i < 8; ++i) {
                    int col = i % 4;
                    int row = i / 4;
                    double px = 26 + col * 142;
                    double py = 152 + row * 116;
                    pageButtons.push_back({ kActDrumPad0 + i, "PAD",
                        "Click pad to trigger drum/percussion note (C2..G2)", CRect(px, py, px + 132, py + 104) });
                }
                pageControls = {
                    { kParamSuperDial, "PUNCH / BLEND", "Master blend & energy macro dial",       0.50f, CRect(610, 140, 822, 352), kKindHeroDial, true },
                    { kParamTightness, "TIGHTNESS",     "Sample start tightness (0-120ms)",       0.00f, CRect(842, 152, 1088, 190), kKindHorizontalSlider, false },
                    { kParamRelease,   "RELEASE",       "Decay/Release tail length",              0.30f, CRect(842, 200, 1088, 238), kKindHorizontalSlider, false },
                    { kParamTone,      "TONE",          "Warm <-> Bright musical tilt EQ",        0.50f, CRect(842, 248, 1088, 286), kKindHorizontalSlider, true },
                    { kParamRevMix,    "STAGE REVERB",  "Scoring stage room reverb mix",          0.22f, CRect(842, 296, 1088, 334), kKindHorizontalSlider, false }
                };
                for (int i = 0; i < kNumArticulations; ++i) {
                    double ax = 26 + i * 116;
                    pageButtons.push_back({ kActArt0 + i, getArticulationName(i),
                        "Select kit / articulation bank (C0-F0)", CRect(ax, 424, ax + 108, 472) });
                }
                pageButtons.push_back({ kActArpOn, "OSTINATO / ARP", "Toggle 16-Step Ostinato/Arp Roll Engine", CRect(842, 428, 1088, 468) });
            } else if (ds.templateId == 2) {
                // TEMPLATE 2: MINIMAL MODERN
                if (ds.widgetVisible[2]) {
                    pageControls.push_back({ kParamSuperDial, "SUPER DIAL / BLEND", "Large center hero macro dial", 0.50f,
                        shiftRect(CRect(430, 134, 690, 386), ds.widgetDx[2], ds.widgetDy[2]), kKindHeroDial, true });
                }
                if (ds.widgetVisible[0]) {
                    pageControls.push_back({ kParamDynamics, "DYNAMICS", "Dynamics (CC1)", 0.85f,
                        shiftRect(CRect(48, 200, 380, 242), ds.widgetDx[0], ds.widgetDy[0]), kKindHorizontalSlider, false });
                }
                if (ds.widgetVisible[1]) {
                    pageControls.push_back({ kParamExpression, "EXPRESSION", "Expression (CC11)", 1.00f,
                        shiftRect(CRect(48, 260, 380, 302), ds.widgetDx[1], ds.widgetDy[1]), kKindHorizontalSlider, false });
                }
                if (ds.widgetVisible[6]) {
                    pageControls.push_back({ kParamTone, "TONE", "Warm <-> Bright Tilt EQ", 0.50f,
                        CRect(740, 200, 1072, 242), kKindHorizontalSlider, true });
                    pageControls.push_back({ kParamRevMix, "STAGE REVERB", "Scoring stage reverb mix", 0.22f,
                        CRect(740, 260, 1072, 302), kKindHorizontalSlider, false });
                }
                if (ds.widgetVisible[4]) {
                    for (int i = 0; i < kNumArticulations; ++i) {
                        double ax = 154 + i * 136;
                        pageButtons.push_back({ kActArt0 + i, getArticulationName(i),
                            "Select articulation (C0-F0)", CRect(ax, 424, ax + 126, 476) });
                    }
                }
            } else {
                // TEMPLATE 0: ORCHESTRAL HERO (Matches user's Paper Sketch!)
                if (ds.widgetVisible[0]) {
                    pageControls.push_back({ kParamDynamics, "DYNAMICS",
                        "Dynamics (CC1): Controls filter brightness & dynamic response", 0.85f,
                        shiftRect(CRect(332, 134, 422, 368), ds.widgetDx[0], ds.widgetDy[0]), kKindVerticalFader, false });
                }
                if (ds.widgetVisible[1]) {
                    pageControls.push_back({ kParamExpression, "EXPRESSION",
                        "Expression (CC11): Overall musical phrase volume (0-100%)", 1.00f,
                        shiftRect(CRect(434, 134, 524, 368), ds.widgetDx[1], ds.widgetDy[1]), kKindVerticalFader, false });
                }
                if (ds.widgetVisible[2]) {
                    pageControls.push_back({ kParamSuperDial, "SUPER DIAL / BLEND",
                        "Large Hero Dial: Blend / Macro performance control", 0.50f,
                        shiftRect(CRect(556, 130, 816, 370), ds.widgetDx[2], ds.widgetDy[2]), kKindHeroDial, true });
                }
                if (ds.widgetVisible[4]) {
                    for (int i = 0; i < kNumArticulations; ++i) {
                        int col = i % 3;
                        int row = i / 3;
                        double x = 24 + col * 118 + ds.widgetDx[4];
                        double y = 404 + row * 56 + ds.widgetDy[4];
                        pageButtons.push_back({ kActArt0 + i, getArticulationName(i),
                            "Select articulation (or play keyswitches C0-F0)", CRect(x, y, x + 108, y + 48) });
                    }
                }
                double rx = ds.widgetDx[5];
                double ry = ds.widgetDy[5];
                if (ds.widgetVisible[5]) {
                    pageControls.push_back({ kParamTightness, "TIGHTNESS", "Sample start attack tightness (0-120ms)", 0.00f,
                        shiftRect(CRect(416, 404, 728, 444), rx, ry), kKindHorizontalSlider, false });
                    pageControls.push_back({ kParamRelease, "RELEASE", "Release tail duration", 0.30f,
                        shiftRect(CRect(416, 456, 728, 496), rx, ry), kKindHorizontalSlider, false });
                }
                if (ds.widgetVisible[6]) {
                    pageControls.push_back({ kParamTone, "TONE", "Warm <-> Bright musical Tilt EQ (0% CPU when 0%)", 0.50f,
                        shiftRect(CRect(760, 404, 1088, 444), rx, ry), kKindHorizontalSlider, true });
                    pageControls.push_back({ kParamRevMix, "STAGE REVERB", "Scoring stage FDN reverb mix", 0.22f,
                        shiftRect(CRect(760, 450, 1088, 488), rx, ry), kKindHorizontalSlider, false });
                }
                if (ds.widgetVisible[7]) {
                    pageButtons.push_back({ kActArpOn, "OSTINATO / ARP", "Toggle 16-Step Ostinato / Arp Engine (Edit in EDIT -> Fake & Arp)",
                        shiftRect(CRect(956, 496, 1088, 522), rx, ry) });
                }
            }
        } else if (currentPage == 1) {
            // MIX PAGE: Stage Mic Mixer + Mic Presets + Mute/Solo + Bus Selectors + Multi-Out Routing + FX Rack
            pageButtons.push_back({ kActMicPresetClose,   "CLOSE",   "Mic Preset: Intimate Close focus",        CRect(248, 134, 308, 154) });
            pageButtons.push_back({ kActMicPresetClassic, "CLASSIC", "Mic Preset: Balanced Scoring Stage",      CRect(314, 134, 384, 154) });
            pageButtons.push_back({ kActMicPresetWide,    "WIDE",    "Mic Preset: Lush Wide Cinema Tree+Outrig",CRect(390, 134, 450, 154) });
            pageButtons.push_back({ kActMicPresetEpic,    "EPIC",    "Mic Preset: Huge Ambient Epic Hall",      CRect(456, 134, 518, 154) });

            const char* micNames[4] = { "C  CLOSE", "T  TREE", "A  AMBIENT", "O  OUTRIG" };
            ParamID micParams[4] = { kParamMicC, kParamMicT, kParamMicA, kParamMicO };
            ActionIds micOns[4]   = { kActMicCOn, kActMicTOn, kActMicAOn, kActMicOOn };
            ActionIds micMutes[4] = { kActMicCMute, kActMicTMute, kActMicAMute, kActMicOMute };
            ActionIds micSolos[4] = { kActMicCSolo, kActMicTSolo, kActMicASolo, kActMicOSolo };
            ActionIds micBuses[4] = { kActMicCBus, kActMicTBus, kActMicABus, kActMicOBus };
            float micDefs[4] = { 0.85f, 0.70f, 0.45f, 0.35f };

            for (int m = 0; m < 4; ++m) {
                double x0 = 32 + m * 124;
                pageControls.push_back({ micParams[m], micNames[m],
                    "Stage Mic channel fader (0 MB extra RAM)", micDefs[m], CRect(x0, 162, x0 + 110, 366), kKindVerticalFader, false });
                pageButtons.push_back({ micMutes[m], "M",    "Mute this mic channel",                     CRect(x0 + 16, 372, x0 + 50, 392) });
                pageButtons.push_back({ micSolos[m], "S",    "Solo this mic channel",                     CRect(x0 + 58, 372, x0 + 92, 392) });
                pageButtons.push_back({ micOns[m],   "ON",   "Power mic channel ON/OFF (0% CPU when OFF)",CRect(x0 + 16, 398, x0 + 92, 418) });
                pageButtons.push_back({ micBuses[m], "ST.1", "Click to cycle Multi-Out Stereo Bus (St.1-8)",CRect(x0 + 16, 424, x0 + 92, 444) });
            }

            pageControls.push_back({ kParamEasyMix, "EASY MIX (CLOSE <-> FAR)",
                "Blends Close mic & dry signal toward Far/Ambient scoring stage", 0.25f, CRect(34, 464, 518, 504), kKindHorizontalSlider, false });

            // Right-Top: Articulation Multi-Out Routing (St. 1-8)
            pageButtons.push_back({ kActMultiOutOn, "MULTI-OUT", "Enable 8-Stereo-Bus Multi-Out routing to FL Studio Mixer", CRect(974, 134, 1088, 154) });
            for (int a = 0; a < kNumArticulations; ++a) {
                int col = a % 3;
                int row = a / 3;
                double ax = 556 + col * 178;
                double ay = 164 + row * 36;
                pageButtons.push_back({ kActArtBus0 + a, "ST.1",
                    "Click to cycle Stereo Output Bus (St.1..8) for this articulation", CRect(ax, ay, ax + 168, ay + 28) });
            }

            // Right-Bottom: Studio FX Rack (4 compact modules in 2x2 grid)
            pageButtons.push_back({ kActEqOn,     "OFF", "Toggle 3-Band Musical EQ (0% CPU when OFF)",      CRect(758, 286, 808, 306) });
            pageButtons.push_back({ kActWidthOn,  "OFF", "Toggle Stereo Width Enhancer (0% CPU when OFF)",  CRect(1034, 286, 1084, 306) });
            pageButtons.push_back({ kActPunchOn,  "OFF", "Toggle Tape & Punch Warmth (0% CPU when OFF)",    CRect(758, 404, 808, 424) });
            pageButtons.push_back({ kActReverbOn, "ON",  "Toggle 8-Line FDN Reverb (0% CPU when OFF)",      CRect(1034, 404, 1084, 424) });

            pageControls.push_back({ kParamEqLow,       "LOW",   "Low shelf EQ (-9..+9 dB)",      0.50f, CRect(562, 314, 636, 376), kKindRotaryKnob, true });
            pageControls.push_back({ kParamEqMid,       "MID",   "Mid presence EQ (-9..+9 dB)",   0.50f, CRect(644, 314, 718, 376), kKindRotaryKnob, true });
            pageControls.push_back({ kParamEqAir,       "AIR",   "High air shelf EQ (-9..+9 dB)", 0.50f, CRect(726, 314, 800, 376), kKindRotaryKnob, true });

            pageControls.push_back({ kParamWidthAmt,    "WIDTH", "Stereo width expansion",        0.35f, CRect(844, 314, 944, 376), kKindRotaryKnob, false });
            pageControls.push_back({ kParamBassSafe,    "BASS",  "Bass-safe mono anchor",         0.75f, CRect(956, 314, 1056, 376), kKindRotaryKnob, false });

            pageControls.push_back({ kParamTapeDrive,   "TAPE",  "Analog tape warmth drive",      0.25f, CRect(568, 432, 668, 494), kKindRotaryKnob, false });
            pageControls.push_back({ kParamPunchAmt,    "PUNCH", "Transient & velocity punch",    0.25f, CRect(684, 432, 784, 494), kKindRotaryKnob, false });

            pageControls.push_back({ kParamRevSize,     "SIZE",  "Scoring stage room size",       0.55f, CRect(832, 432, 892, 494), kKindRotaryKnob, false });
            pageControls.push_back({ kParamRevPreDelay, "PRE",   "Reverb pre-delay time",         0.20f, CRect(896, 432, 956, 494), kKindRotaryKnob, false });
            pageControls.push_back({ kParamRevDamp,     "DAMP",  "High-frequency tail damping",   0.40f, CRect(960, 432, 1020, 494), kKindRotaryKnob, false });
            pageControls.push_back({ kParamRevMix,      "MIX",   "Reverb wet/dry mix",            0.22f, CRect(1024, 432, 1084, 494), kKindRotaryKnob, false });
        } else if (currentPage == 2) {
            // EDIT PAGE: Tier 1 Mapping Toolbar + Tier 2 Zone Inspector + Tier 3 Sub-Tabs
            pageButtons.push_back({ kActLoadWav,       "+ LOAD",   "Load .WAV files into mapping grid",                    CRect(524, 130, 594, 152) });
            pageButtons.push_back({ kActAutoMap,       "AUTO-MAP", "Auto-Map key ranges from Root Keys",                   CRect(600, 130, 682, 152) });
            pageButtons.push_back({ kActSplitVel,      "SPLIT VEL","Auto-split velocity layers on same key (1..127)",      CRect(688, 130, 770, 152) });
            pageButtons.push_back({ kActFillGaps,      "FILL GAPS","Fill empty keyboard gaps automatically",               CRect(776, 130, 858, 152) });
            pageButtons.push_back({ kActCycleRrFilter, "RR: ALL",  "Filter zones by Round Robin (ALL / RR1 / RR2 / RR3)",  CRect(864, 130, 944, 152) });
            pageButtons.push_back({ kActDeleteZone,    "DEL",      "Remove selected sample zone",                          CRect(950, 130, 1004, 152) });
            pageButtons.push_back({ kActClearZones,    "CLEAR",    "Clear all mapped sample zones",                        CRect(1010, 130, 1094, 152) });

            // Tier 2: Zone Inspector Buttons (y: 312..334)
            pageButtons.push_back({ kActZoneRootMinus,     "-",       "Lower selected zone Root Key",                       CRect(150, 312, 170, 334) });
            pageButtons.push_back({ kActZoneRootPlus,      "+",       "Raise selected zone Root Key",                       CRect(222, 312, 242, 334) });
            pageButtons.push_back({ kActZoneGainMinus,     "-",       "Decrease zone gain (-1 dB)",                         CRect(252, 312, 272, 334) });
            pageButtons.push_back({ kActZoneGainPlus,      "+",       "Increase zone gain (+1 dB)",                         CRect(338, 312, 358, 334) });
            pageButtons.push_back({ kActZonePanCycle,      "PAN:C",   "Cycle zone pan (L50 / L25 / C / R25 / R50)",         CRect(366, 312, 428, 334) });
            pageButtons.push_back({ kActZoneTuneMinus,     "-",       "Tune zone down (-5 ct)",                             CRect(436, 312, 456, 334) });
            pageButtons.push_back({ kActZoneTunePlus,      "+",       "Tune zone up (+5 ct)",                               CRect(522, 312, 542, 334) });
            pageButtons.push_back({ kActZoneChokeCycle,    "CHK:0",   "Cycle zone Choke Group (0..4)",                      CRect(550, 312, 614, 334) });
            pageButtons.push_back({ kActZoneBusCycle,      "OUT:ART", "Cycle zone Multi-Out bus (Art / St.1..8)",           CRect(620, 312, 696, 334) });
            pageButtons.push_back({ kActZoneRevToggle,     "REV",     "Toggle Reverse playback for selected zone",          CRect(706, 312, 762, 334) });
            pageButtons.push_back({ kActZonePhaseToggle,   "PHASE",   "Toggle Phase Invert (180 deg) for selected zone",    CRect(768, 312, 836, 334) });
            pageButtons.push_back({ kActZoneRelTrigToggle, "REL-TRG", "Toggle Release Trigger (plays on Note-Off)",         CRect(842, 312, 926, 334) });
            pageButtons.push_back({ kActZoneVelXfadeToggle,"V-XFADE", "Toggle Velocity Crossfade blending",                 CRect(932, 312, 1020, 334) });

            // Tier 3 Sub-Tabs (y: 344..366)
            pageButtons.push_back({ kActEditSubWave, "1. WAVE EDITOR",     "Non-Destructive Wave Editor (S, S.MOD, L1, L2, E, 4 Loop Modes)", CRect(24, 344, 174, 366) });
            pageButtons.push_back({ kActEditSubEnv,  "2. ENV & VEL CURVE", "AHDSR Envelope, Playback Mode, Glide & Interactive Velocity Curve", CRect(180, 344, 346, 366) });
            pageButtons.push_back({ kActEditSubFake, "3. FAKE ENGINE & ARP","Pro Fake RR/Velocity Tuning & 16-Step Ostinato/Arp Sequencer",     CRect(352, 344, 534, 366) });

            if (editSubTab == 0) {
                pageButtons.push_back({ kActWaveLoopMode,  "LOOP: OFF",   "Cycle Loop Mode: OFF -> FWD -> PING-PONG -> UNTIL-REL", CRect(566, 344, 686, 366) });
                pageButtons.push_back({ kActWaveZeroCross, "ZERO-X: ON",  "Snap S/L1/L2/E markers to zero-crossings (click-free)", CRect(692, 344, 790, 366) });
                pageButtons.push_back({ kActWaveAutoTrim,  "AUTO-TRIM",   "Auto-trim leading silence to S marker (non-destructive)",CRect(796, 344, 878, 366) });
                pageButtons.push_back({ kActWaveNorm,      "NORM",        "Auto-normalize zone gain to -0.5 dB",                    CRect(884, 344, 938, 366) });
                pageButtons.push_back({ kActWaveAudition,  "AUDITION",    "Preview selected zone directly inside Wave Editor",      CRect(944, 344, 1022, 366) });
                pageButtons.push_back({ kActWaveZoomOut,   "-",           "Zoom out waveform view",                                 CRect(1028, 344, 1058, 366) });
                pageButtons.push_back({ kActWaveZoomIn,    "+",           "Zoom in waveform view",                                  CRect(1062, 344, 1094, 366) });
            } else if (editSubTab == 1) {
                pageControls = {
                    { kParamEnvAttack,  "ATK",       "Envelope Attack",        0.03f, CRect(30, 444, 104, 514), kKindRotaryKnob, false },
                    { kParamEnvHold,    "HLD",       "Envelope Hold",          0.00f, CRect(110, 444, 184, 514), kKindRotaryKnob, false },
                    { kParamEnvDecay,   "DEC",       "Envelope Decay",         0.25f, CRect(190, 444, 264, 514), kKindRotaryKnob, false },
                    { kParamEnvSustain, "SUS",       "Envelope Sustain",       1.00f, CRect(270, 444, 344, 514), kKindRotaryKnob, false },
                    { kParamRelease,    "REL",       "Envelope Release",       0.30f, CRect(350, 444, 424, 514), kKindRotaryKnob, false },
                    { kParamGlideMs,    "GLIDE",     "Legato pitch glide ms",  0.15f, CRect(436, 476, 560, 514), kKindHorizontalSlider, false },
                    { kParamVelCurve,   "VEL CURVE", "Velocity sensitivity (Soft <-> Hard)", 0.50f, CRect(840, 392, 1084, 434), kKindHorizontalSlider, true }
                };
                pageButtons.push_back({ kActCycleMode,       "MODE",     "Cycle Playback Mode: DFD Loop / One-Shot / Legato", CRect(436, 384, 560, 412) });
                pageButtons.push_back({ kActCycleChoke,      "CHOKE",    "Cycle Global Choke Group (Off / 1..4)",             CRect(436, 420, 560, 448) });
                pageButtons.push_back({ kActVelSCurveToggle, "S-CURVE",  "Toggle smooth musical S-Curve velocity shaping",    CRect(840, 448, 956, 478) });
                pageButtons.push_back({ kActVelCurveLinear,  "LINEAR",   "Reset velocity curve to Linear (50%)",              CRect(968, 448, 1084, 478) });
            } else {
                // Sub-Tab 3: FAKE ENGINE & 16-STEP OSTINATO ARP
                pageButtons.push_back({ kActFakeRR,       "FAKE RR",  "Toggle Pro Fake RR (Neighbor + EQ/Pan/Start)",      CRect(32, 384, 152, 412) });
                pageButtons.push_back({ kActRrModeCycle,  "RR MODE",  "Cycle RR Mode: Cycle / Random No-Rep / Auto Fake",  CRect(160, 384, 326, 412) });
                pageButtons.push_back({ kActFakeVel,      "FAKE VEL", "Toggle Pro Fake Velocity (Timbre + Punch)",         CRect(334, 384, 446, 412) });
                pageButtons.push_back({ kActOneShot,      "ONE-SHOT", "Toggle Global One-Shot Mode",                       CRect(454, 384, 548, 412) });

                pageButtons.push_back({ kActArpOn,        "ARP: OFF", "Enable 16-Step Ostinato / Arp Sequencer (0% CPU OFF)",CRect(574, 382, 678, 408) });
                pageButtons.push_back({ kActArpRateCycle, "1/16",     "Cycle Arp Rate: 1/8 / 1/16 / 1/16T (Host BPM Sync)", CRect(684, 382, 762, 408) });
                pageButtons.push_back({ kActArpScaleCycle,"CHROM",    "Cycle Scale Lock: Chromatic / Major / Minor / Raga", CRect(768, 382, 870, 408) });
                pageButtons.push_back({ kActArpOctToggle, "1 OCT",    "Toggle 1-Octave / 2-Octave range",                   CRect(876, 382, 948, 408) });

                pageControls = {
                    { kParamFakeRrDepth, "FAKE RR DEPTH",     "Micro-pitch, start & EQ depth for Fake RR", 0.65f, CRect(32, 424, 548, 466), kKindHorizontalSlider, false },
                    { kParamVelPunchAmt, "VEL PITCH PUNCH",   "Transient velocity punch intensity",        0.55f, CRect(32, 476, 548, 518), kKindHorizontalSlider, false },
                    { kParamArpSwing,    "SWING",             "Ostinato / Arp groove swing amount",        0.00f, CRect(956, 376, 1088, 412), kKindHorizontalSlider, false }
                };
            }
        } else {
            // DESIGN PAGE (Creator Mode Visual UI Customizer)
            pageButtons.push_back({ kActDesignTmpl0 + 0, "1. ORCHESTRAL HERO", "Template 1: 2 Vertical Faders + Super Dial + Articulations", CRect(32, 162, 344, 204) });
            pageButtons.push_back({ kActDesignTmpl0 + 1, "2. DRUM / PERC PADS","Template 2: 8 Trigger Pads for Snare/Cajon/Foley + Controls", CRect(32, 214, 344, 256) });
            pageButtons.push_back({ kActDesignTmpl0 + 2, "3. MINIMAL MODERN",  "Template 3: Clean centered Hero Dial & streamlined controls",  CRect(32, 266, 344, 308) });

            pageButtons.push_back({ kActDesignTitleCycle,"TITLE",              "Cycle Library Title shown on Main Page",                     CRect(32, 326, 344, 360) });
            pageButtons.push_back({ kActDesignLoadSkin,  "+ LOAD SKIN (.PNG)", "Load custom .PNG / .JPG background skin for Main Page",      CRect(32, 374, 214, 408) });
            pageButtons.push_back({ kActDesignClearSkin, "CLEAR SKIN",         "Remove custom background skin",                              CRect(222, 374, 344, 408) });

            const char* visNames[8] = { "DYNAMICS", "EXPRESSION", "SUPER DIAL", "METER", "ARTICULATIONS", "TIGHT / REL", "TONE / REV", "OSTINATO" };
            for (int w = 0; w < 8; ++w) {
                int col = w % 2;
                int row = w / 2;
                double vx = 382 + col * 164;
                double vy = 162 + row * 44;
                pageButtons.push_back({ kActDesignVis0 + w, visNames[w], "Show / Hide this widget on Main Page", CRect(vx, vy, vx + 154, vy + 34) });
            }
            pageButtons.push_back({ kActDesignResetLayout, "RESET LAYOUT", "Reset all widget positions & visibility to default", CRect(382, 352, 700, 386) });
            pageButtons.push_back({ kActCollectPack,       "COLLECT & SAVE PORTABLE PACK (.KORTEX)",
                "Copies all WAVs + Custom Skin into portable ./Samples & ./Skins folders", CRect(382, 424, 700, 476) });
        }
    }

    void drawMainPage(CDrawContext* ctx, const ThemePalette& pal, const CRect& body) {
        drawPanel(ctx, body, 6.0, pal.panel, pal.ink, 1.0);

        DesignLayoutState ds = engine->getDesignState();
        refreshCustomSkinBitmap();

        // Draw optional custom skin bitmap inside pageBody cleanly scaled
        if (customSkinBitmap && ds.skinOpacity > 0.01f) {
            double bw = std::max(1.0, static_cast<double>(customSkinBitmap->getWidth()));
            double bh = std::max(1.0, static_cast<double>(customSkinBitmap->getHeight()));
            CRect inner(body.left + 2, body.top + 2, body.right - 2, body.bottom - 2);
            double sx = inner.getWidth() / bw;
            double sy = inner.getHeight() / bh;
            CDrawContext::Transform t(*ctx, CGraphicsTransform().scale(sx, sy).translate(inner.left, inner.top));
            ctx->drawBitmap(customSkinBitmap, CRect(0, 0, bw, bh), CPoint(0, 0), ds.skinOpacity);
        }

        if (ds.templateId == 1) {
            // Drum / Perc Pads Template
            ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String(ds.libraryTitle + "  |  PERCUSSION PADS"), CRect(26, 128, 420, 148), kLeftText, true);

            const char* padLabels[8] = { "PAD 1 (C2)", "PAD 2 (C#2)", "PAD 3 (D2)", "PAD 4 (D#2)",
                                         "PAD 5 (E2)", "PAD 6 (F2)",  "PAD 7 (F#2)","PAD 8 (G2)" };
            for (const auto& ctl : pageControls) {
                bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
                drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
            }
            int curArt = engine->getActiveArticulation();
            for (const auto& btn : pageButtons) {
                bool active = false;
                const char* lbl = btn.label;
                if (btn.id >= kActDrumPad0 && btn.id < kActDrumPad0 + 8) {
                    int idx = btn.id - kActDrumPad0;
                    lbl = padLabels[idx];
                    active = engine->isMidiNoteHeld(36 + idx);
                } else if (btn.id >= kActArt0 && btn.id < kActArt0 + kNumArticulations) {
                    active = ((btn.id - kActArt0) == curArt);
                } else if (btn.id == kActArpOn) {
                    active = engine->getParameter(kParamArpOn) > 0.5f;
                    lbl = active ? "OSTINATO / ARP: ON" : "OSTINATO / ARP: OFF";
                }
                drawActionBtn(ctx, pal, btn.rect, lbl, active);
            }
            return;
        }

        if (ds.templateId == 2) {
            // Minimal Modern Template
            ctx->setFont(fontTitle); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String(ds.libraryTitle), CRect(48, 144, 380, 184), kLeftText, true);
            for (const auto& ctl : pageControls) {
                bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
                drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
            }
            int curArt = engine->getActiveArticulation();
            for (const auto& btn : pageButtons) {
                bool active = (btn.id >= kActArt0 && btn.id < kActArt0 + kNumArticulations) && ((btn.id - kActArt0) == curArt);
                drawActionBtn(ctx, pal, btn.rect, btn.label, active);
            }
            return;
        }

        // Template 0: Orchestral Hero (Paper Sketch layout)
        drawHexEmblem(ctx, CPoint(155, 162), 20.0, pal.ink, pal.accent);
        ctx->setFont(fontTitle);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(ds.libraryTitle), CRect(30, 186, 295, 224), kCenterText, true);
        ctx->setFont(fontHeader);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String("UNIVERSAL SAMPLER"), CRect(30, 224, 295, 246), kCenterText, true);

        char infoLine[140];
        std::snprintf(infoLine, sizeof(infoLine), "%s", engine->getStatusMessage().c_str());
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(infoLine), CRect(24, 258, 302, 290), kCenterText, true);

        for (const auto& ctl : pageControls) {
            bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
        }

        if (ds.widgetVisible[3]) {
            CRect meterBox = shiftRect(CRect(842, 134, 888, 368), ds.widgetDx[3], ds.widgetDy[3]);
            drawPanel(ctx, meterBox, 4.0, pal.panelAlt, pal.ink, 1.0);
            drawVerticalMeter(ctx, CRect(meterBox.left + 6, meterBox.top + 8, meterBox.right - 6, meterBox.bottom - 8),
                              pal, engine->getPeakL(), engine->getPeakR());
        }

        ctx->setFrameColor(pal.ink);
        ctx->setLineWidth(1.0);
        ctx->drawLine(CPoint(20, 378), CPoint(kBaseWidth - 20, 378));

        if (ds.widgetVisible[4]) {
            ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String("ARTICULATIONS (C0-F0)"),
                            shiftRect(CRect(24, 382, 260, 400), ds.widgetDx[4], ds.widgetDy[4]), kLeftText, true);
        }
        if (ds.widgetVisible[5] || ds.widgetVisible[6]) {
            ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String("PERFORMANCE CONTROLS"),
                            shiftRect(CRect(416, 382, 680, 400), ds.widgetDx[5], ds.widgetDy[5]), kLeftText, true);
        }

        int curArt = engine->getActiveArticulation();
        for (const auto& btn : pageButtons) {
            bool active = false;
            const char* lbl = btn.label;
            if (btn.id >= kActArt0 && btn.id < kActArt0 + kNumArticulations) {
                active = ((btn.id - kActArt0) == curArt);
            } else if (btn.id == kActArpOn) {
                active = engine->getParameter(kParamArpOn) > 0.5f;
                lbl = active ? "ARP: ON" : "ARP: OFF";
            }
            drawActionBtn(ctx, pal, btn.rect, lbl, active);
        }
        if (ds.widgetVisible[7]) {
            ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String("OSTINATO / ARP"),
                            shiftRect(CRect(760, 498, 950, 520), ds.widgetDx[5], ds.widgetDy[5]), kLeftText, true);
        }
    }

    void drawMixPage(CDrawContext* ctx, const ThemePalette& pal, const CRect& body) {
        drawPanel(ctx, body, 6.0, pal.panel, pal.ink, 1.0);

        // Left: Stage Mic Mixer & Multi-Out
        drawPanel(ctx, CRect(20, 128, 532, 526), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("STAGE MIC MIXER"), CRect(32, 134, 240, 154), kLeftText, true);

        // Right-Top: Multi-Out Routing (St. 1-8)
        drawPanel(ctx, CRect(544, 128, kBaseWidth - 20, 244), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("MULTI-OUT ROUTING (ST. 1-8)"), CRect(556, 134, 860, 154), kLeftText, true);

        // Right-Bottom: Studio FX Rack (Master Bus)
        drawPanel(ctx, CRect(544, 252, kBaseWidth - 20, 526), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("STUDIO FX RACK (MASTER BUS)"), CRect(556, 256, 860, 276), kLeftText, true);

        // Safe Limiter badge
        drawPanel(ctx, CRect(956, 256, 1088, 274), 3.0, pal.panel, CColor(68, 175, 105, 255), 1.0);
        ctx->setFont(fontSmall); ctx->setFontColor(CColor(52, 145, 85, 255));
        ctx->drawString(UTF8String("SAFE LIMITER: ON"), CRect(956, 256, 1088, 274), kCenterText, true);

        // 4 FX Sub-Cards (2x2)
        drawPanel(ctx, CRect(554, 280, 816, 390), 4.0, pal.panel, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("1. 3-BAND EQ"), CRect(564, 286, 740, 304), kLeftText, true);

        drawPanel(ctx, CRect(826, 280, 1092, 390), 4.0, pal.panel, pal.ink, 1.0);
        ctx->drawString(UTF8String("2. STEREO WIDTH"), CRect(836, 286, 1020, 304), kLeftText, true);

        drawPanel(ctx, CRect(554, 398, 816, 518), 4.0, pal.panel, pal.ink, 1.0);
        ctx->drawString(UTF8String("3. TAPE & PUNCH"), CRect(564, 404, 740, 422), kLeftText, true);

        drawPanel(ctx, CRect(826, 398, 1092, 518), 4.0, pal.panel, pal.ink, 1.0);
        ctx->drawString(UTF8String("4. STAGE REVERB"), CRect(836, 404, 1020, 422), kLeftText, true);

        for (const auto& ctl : pageControls) {
            bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
        }

        for (const auto& btn : pageButtons) {
            bool on = false;
            char dynLbl[48];
            const char* lbl = btn.label;

            if (btn.id == kActMultiOutOn) {
                on = engine->getParameter(kParamMultiOutOn) > 0.5f;
                lbl = on ? "MULTI-OUT: ON" : "MULTI-OUT: OFF";
            } else if (btn.id >= kActArtBus0 && btn.id < kActArtBus0 + kNumArticulations) {
                int a = btn.id - kActArtBus0;
                int b = engine->getArtOutputBus(a);
                std::snprintf(dynLbl, sizeof(dynLbl), "%s -> ST.%d", getArticulationName(a), b + 1);
                lbl = dynLbl;
                on = (engine->getParameter(kParamMultiOutOn) > 0.5f) && (b > 0);
            } else if (btn.id >= kActMicCOn && btn.id <= kActMicOOn) {
                ParamID pid = static_cast<ParamID>(kParamMicCOn + (btn.id - kActMicCOn));
                on = engine->getParameter(pid) > 0.5f;
                lbl = on ? "ON" : "OFF";
            } else if (btn.id >= kActMicCMute && btn.id <= kActMicOMute) {
                on = engine->getMicMute(btn.id - kActMicCMute);
            } else if (btn.id >= kActMicCSolo && btn.id <= kActMicOSolo) {
                on = engine->getMicSolo(btn.id - kActMicCSolo);
            } else if (btn.id >= kActMicCBus && btn.id <= kActMicOBus) {
                int b = engine->getMicOutputBus(btn.id - kActMicCBus);
                std::snprintf(dynLbl, sizeof(dynLbl), "OUT: ST.%d", b + 1);
                lbl = dynLbl;
                on = (engine->getParameter(kParamMultiOutOn) > 0.5f) && (b > 0);
            } else if (btn.id == kActEqOn)     { on = engine->getParameter(kParamEqOn) > 0.5f; lbl = on ? "ON" : "OFF"; }
            else if (btn.id == kActWidthOn)    { on = engine->getParameter(kParamWidthOn) > 0.5f; lbl = on ? "ON" : "OFF"; }
            else if (btn.id == kActPunchOn)    { on = engine->getParameter(kParamPunchOn) > 0.5f; lbl = on ? "ON" : "OFF"; }
            else if (btn.id == kActReverbOn)   { on = engine->getParameter(kParamReverbOn) > 0.5f; lbl = on ? "ON" : "OFF"; }
            else if (btn.id == kActMicPresetClose)   on = (activeMicPreset == 0);
            else if (btn.id == kActMicPresetClassic) on = (activeMicPreset == 1);
            else if (btn.id == kActMicPresetWide)    on = (activeMicPreset == 2);
            else if (btn.id == kActMicPresetEpic)    on = (activeMicPreset == 3);

            drawActionBtn(ctx, pal, btn.rect, lbl, on);
        }
    }

    void drawEditPage(CDrawContext* ctx, const ThemePalette& pal, const CRect& body) {
        drawPanel(ctx, body, 6.0, pal.panel, pal.ink, 1.0);

        auto snap = engine->getZoneSnapshot();
        int curArt = engine->getActiveArticulation();

        // Clamp selectedZoneIdx to a valid zone in current articulation
        if (snap && !snap->zones.empty()) {
            if (selectedZoneIdx < 0 || selectedZoneIdx >= static_cast<int>(snap->zones.size()) ||
                snap->zones[selectedZoneIdx]->articulation != curArt) {
                selectedZoneIdx = -1;
                for (int i = 0; i < static_cast<int>(snap->zones.size()); ++i) {
                    if (snap->zones[i]->articulation == curArt) { selectedZoneIdx = i; break; }
                }
            }
        } else {
            selectedZoneIdx = -1;
        }
        std::shared_ptr<SampleZone> selZone = (snap && selectedZoneIdx >= 0) ? snap->zones[selectedZoneIdx] : nullptr;

        // ===== TIER 1: PRO 2D PIANO MAPPING EDITOR (KEY x VELOCITY) =====
        drawPanel(ctx, CRect(18, 126, kBaseWidth - 18, 304), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("PRO 2D PIANO MAPPING EDITOR (KEY x VELOCITY)"), CRect(28, 130, 480, 152), kLeftText, true);

        // Y-axis Velocity scale (127..1)
        mapGridRect = CRect(56, 156, kBaseWidth - 26, 272);
        drawPanel(ctx, mapGridRect, 2.0, pal.bg, pal.ink, 1.0);

        const int vTicks[5] = { 127, 96, 64, 32, 1 };
        ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
        for (int i = 0; i < 5; ++i) {
            double y = mapGridRect.top + (static_cast<double>(i) / 4.0) * mapGridRect.getHeight();
            char vb[8]; std::snprintf(vb, sizeof(vb), "%d", vTicks[i]);
            ctx->drawString(UTF8String(vb), CRect(20, y - 7, 52, y + 7), kRightText, true);
            if (i > 0 && i < 4) {
                ctx->setFrameColor(pal.lightPaper ? CColor(210, 200, 182, 180) : CColor(255, 255, 255, 20));
                ctx->setLineWidth(1.0);
                ctx->drawLine(CPoint(mapGridRect.left + 1, y), CPoint(mapGridRect.right - 1, y));
            }
        }

        // Draw octave vertical grid lines (C1..C7 = 7 octaves across 84 semitones from MIDI 24..108)
        for (int oct = 0; oct <= 7; ++oct) {
            double x = mapGridRect.left + (static_cast<double>(oct * 12) / 84.0) * mapGridRect.getWidth();
            ctx->setFrameColor(pal.lightPaper ? CColor(200, 190, 172, 190) : CColor(255, 255, 255, 25));
            ctx->drawLine(CPoint(x, mapGridRect.top), CPoint(x, mapGridRect.bottom));
        }

        // Draw mapped Sample Zones in 2D Key x Velocity space
        if (snap && !snap->zones.empty()) {
            for (int i = 0; i < static_cast<int>(snap->zones.size()); ++i) {
                const auto& z = snap->zones[i];
                if (z->articulation != curArt) continue;
                if (rrFilter > 0 && z->rrIndex != rrFilter) continue;

                CRect zr = zoneToMapRect(*z);
                bool isSel = (i == selectedZoneIdx);
                CColor fillCol = isSel
                    ? CColor(pal.accent.red, pal.accent.green, pal.accent.blue, 145)
                    : CColor(pal.panelAlt.red, pal.panelAlt.green, pal.panelAlt.blue, 215);
                drawPanel(ctx, zr, 2.0, fillCol, isSel ? pal.ink : pal.accent, isSel ? 1.8 : 1.1);

                // Root key dot inside zone
                double rx = mapGridRect.left + (static_cast<double>(std::max(0, std::min(84, z->rootKey - 24)) + 0.5) / 84.0) * mapGridRect.getWidth();
                ctx->setFillColor(pal.ink);
                ctx->drawEllipse(CRect(rx - 3.0, zr.bottom - 9.0, rx + 3.0, zr.bottom - 3.0), kDrawFilled);

                if (zr.getWidth() > 34 && zr.getHeight() > 16) {
                    ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
                    std::string tag = z->displayName;
                    if (tag.size() > 14) tag = tag.substr(0, 14);
                    ctx->drawString(UTF8String(tag), zr, kCenterText, true);
                }
            }
        } else {
            ctx->setFont(fontBody); ctx->setFontColor(pal.muted);
            ctx->drawString(UTF8String("Drag & Drop .WAV samples onto any key/velocity slot, or click '+ LOAD'"), mapGridRect, kCenterText, true);
        }

        // Live MIDI Crosshair (X = last MIDI note, Y = last MIDI velocity)
        int lNote = engine->getLastMidiNote();
        int lVel = engine->getLastMidiVel();
        if (lNote >= 24 && lNote <= 108) {
            double cx = mapGridRect.left + (static_cast<double>(lNote - 24) + 0.5) / 84.0 * mapGridRect.getWidth();
            double cy = mapGridRect.bottom - (static_cast<double>(lVel) / 127.0) * mapGridRect.getHeight();
            ctx->setFrameColor(CColor(200, 68, 58, 220));
            ctx->setLineWidth(1.2);
            ctx->drawLine(CPoint(cx - 8, cy), CPoint(cx + 8, cy));
            ctx->drawLine(CPoint(cx, cy - 8), CPoint(cx, cy + 8));
        }

        // Inline mini keyboard directly aligned beneath 2D Mapping Grid (MIDI 24..108)
        editMiniKeyRect = CRect(mapGridRect.left, 274, mapGridRect.right, 300);
        drawKeyboardStrip(ctx, pal, editMiniKeyRect, 24, 108, 49);

        // ===== TIER 2: ZONE INSPECTOR STRIP =====
        drawPanel(ctx, CRect(18, 308, kBaseWidth - 18, 338), 4.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("ZONE INSPECTOR"), CRect(26, 312, 146, 334), kLeftText, true);

        char rootBuf[24], gainBuf[24], tuneBuf[24];
        if (selZone) {
            std::snprintf(rootBuf, sizeof(rootBuf), "RT:%s", midiNoteToString(selZone->rootKey).c_str());
            std::snprintf(gainBuf, sizeof(gainBuf), "%+.0fdB", selZone->gainDb);
            std::snprintf(tuneBuf, sizeof(tuneBuf), "%+.0fct", selZone->tuneCents);
        } else {
            std::snprintf(rootBuf, sizeof(rootBuf), "RT:--");
            std::snprintf(gainBuf, sizeof(gainBuf), "0dB");
            std::snprintf(tuneBuf, sizeof(tuneBuf), "0ct");
        }
        ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(rootBuf), CRect(172, 312, 220, 334), kCenterText, true);
        ctx->drawString(UTF8String(gainBuf), CRect(274, 312, 336, 334), kCenterText, true);
        ctx->drawString(UTF8String(tuneBuf), CRect(458, 312, 520, 334), kCenterText, true);

        // ===== TIER 3: 3 SUB-TABS (WAVE EDITOR | ENV & VEL CURVE | FAKE ENGINE & ARP) =====
        drawPanel(ctx, CRect(18, 340, kBaseWidth - 18, 530), 5.0, pal.panelAlt, pal.ink, 1.0);

        if (editSubTab == 0) {
            // 1. PRO WAVE EDITOR (16 KB Peak Cache + Draggable S, S.MOD, L1, L2, E markers)
            waveRect = CRect(28, 372, kBaseWidth - 28, 522);
            drawPanel(ctx, waveRect, 3.0, pal.bg, pal.ink, 1.0);

            if (selZone && !selZone->peakCache16K.empty() && selZone->totalFrames > 0) {
                int pairs = static_cast<int>(selZone->peakCache16K.size() / 2);
                int wSpan = static_cast<int>(waveRect.getWidth()) - 12;
                double midY = waveRect.top + waveRect.getHeight() * 0.5;
                double halfH = waveRect.getHeight() * 0.43;

                double viewSpan = 1.0 / waveZoom;
                double viewStart = std::max(0.0, std::min(1.0 - viewSpan, waveScroll));

                auto frameToX = [&](uint32_t fr) -> double {
                    double norm = static_cast<double>(fr) / static_cast<double>(selZone->totalFrames);
                    double rel = (norm - viewStart) / viewSpan;
                    return waveRect.left + 6.0 + rel * wSpan;
                };

                // Shaded Loop Region (L1..L2)
                if (selZone->loopMode != kLoopOff && selZone->loopEnd > selZone->loopStart) {
                    double lx0 = std::max(waveRect.left + 2.0, frameToX(selZone->loopStart));
                    double lx1 = std::min(waveRect.right - 2.0, frameToX(selZone->loopEnd));
                    if (lx1 > lx0) {
                        ctx->setFillColor(CColor(pal.accent.red, pal.accent.green, pal.accent.blue, 45));
                        ctx->drawRect(CRect(lx0, waveRect.top + 2, lx1, waveRect.bottom - 2), kDrawFilled);
                    }
                }

                // Draw Waveform from 16 KB Peak Cache
                ctx->setFrameColor(pal.accent);
                ctx->setLineWidth(1.2);
                for (int px = 0; px < wSpan; ++px) {
                    double norm = viewStart + (static_cast<double>(px) / std::max(1, wSpan)) * viewSpan;
                    int pIdx = std::max(0, std::min(pairs - 1, static_cast<int>(norm * pairs)));
                    float mn = static_cast<float>(selZone->peakCache16K[pIdx * 2]) / 32768.0f;
                    float mx = static_cast<float>(selZone->peakCache16K[pIdx * 2 + 1]) / 32768.0f;
                    ctx->drawLine(CPoint(waveRect.left + 6 + px, midY - mx * halfH),
                                  CPoint(waveRect.left + 6 + px, midY - mn * halfH));
                }

                // Center zero line
                ctx->setFrameColor(pal.muted);
                ctx->setLineWidth(0.7);
                ctx->drawLine(CPoint(waveRect.left + 6, midY), CPoint(waveRect.right - 6, midY));

                // Draw Draggable Markers: S (green), S.MOD (blue-gray), L1 & L2 (gold), E (red)
                auto drawMarker = [&](uint32_t fr, const char* tag, const CColor& col, double topOffset) {
                    double mx = frameToX(fr);
                    if (mx < waveRect.left + 2 || mx > waveRect.right - 2) return;
                    ctx->setFrameColor(col);
                    ctx->setLineWidth(1.8);
                    ctx->drawLine(CPoint(mx, waveRect.top + 2), CPoint(mx, waveRect.bottom - 2));
                    CRect badge(mx - 16, waveRect.top + topOffset, mx + 16, waveRect.top + topOffset + 15);
                    drawPanel(ctx, badge, 2.0, col, pal.ink, 1.0);
                    ctx->setFont(fontSmall); ctx->setFontColor(CColor(255, 255, 255, 255));
                    ctx->drawString(UTF8String(tag), badge, kCenterText, true);
                };

                drawMarker(selZone->startOffsetFrames, "S", CColor(58, 155, 88, 255), 3.0);
                if (selZone->startModFrames > 0) {
                    drawMarker(selZone->startOffsetFrames + selZone->startModFrames, "MOD", CColor(82, 126, 175, 255), 20.0);
                }
                uint32_t eFr = (selZone->endOffsetFrames > 0 && selZone->endOffsetFrames <= selZone->totalFrames)
                               ? selZone->endOffsetFrames : selZone->totalFrames - 1;
                drawMarker(eFr, "E", CColor(196, 68, 62, 255), 3.0);
                if (selZone->loopMode != kLoopOff) {
                    drawMarker(selZone->loopStart, "L1", pal.accent, 20.0);
                    drawMarker(selZone->loopEnd,   "L2", pal.accent, 20.0);
                }

                // Live Playhead line
                float ph = engine->getPlayheadNorm();
                if (ph >= 0.0f && ph <= 1.0f) {
                    double px = waveRect.left + 6.0 + ((ph - viewStart) / viewSpan) * wSpan;
                    if (px >= waveRect.left + 4 && px <= waveRect.right - 4) {
                        ctx->setFrameColor(pal.ink);
                        ctx->setLineWidth(1.5);
                        ctx->drawLine(CPoint(px, waveRect.top + 2), CPoint(px, waveRect.bottom - 2));
                    }
                }
            } else {
                ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
                ctx->drawString(UTF8String("Load or select a sample zone above to edit S / S.MOD / L1 / L2 / E markers (16 KB Peak Cache)"),
                                waveRect, kCenterText, true);
            }
        } else if (editSubTab == 1) {
            // 2. ENVELOPE & INTERACTIVE VELOCITY CURVE
            CRect envRect(28, 374, 424, 438);
            drawPanel(ctx, envRect, 3.0, pal.bg, pal.ink, 1.0);
            float aV = engine->getParameter(kParamEnvAttack);
            float hV = engine->getParameter(kParamEnvHold);
            float dV = engine->getParameter(kParamEnvDecay);
            float sV = engine->getParameter(kParamEnvSustain);
            double x0 = envRect.left + 10, x1 = x0 + 20 + aV * 70, x2 = x1 + 12 + hV * 60;
            double x3 = x2 + 20 + dV * 85, x4 = envRect.right - 10;
            double yTop = envRect.top + 8, yBot = envRect.bottom - 8;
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

            // Velocity Curve Graph
            CRect vcRect(584, 374, 824, 520);
            drawPanel(ctx, vcRect, 3.0, pal.bg, pal.ink, 1.0);
            ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
            ctx->drawString(UTF8String("VELOCITY CURVE"), CRect(vcRect.left + 6, vcRect.top + 2, vcRect.right - 6, vcRect.top + 16), kLeftText, true);

            float curveP = engine->getParameter(kParamVelCurve);
            bool sCurve = engine->getParameter(kParamVelSCurve) > 0.5f;
            if (auto path = VSTGUI::owned(ctx->createGraphicsPath())) {
                for (int s = 0; s <= 40; ++s) {
                    float inV = static_cast<float>(s) / 40.0f;
                    float outV = shapeVelocityCurve(inV, curveP, sCurve);
                    double gx = vcRect.left + 10.0 + inV * (vcRect.getWidth() - 20.0);
                    double gy = vcRect.bottom - 10.0 - outV * (vcRect.getHeight() - 26.0);
                    if (s == 0) path->beginSubpath(CPoint(gx, gy));
                    else path->addLine(CPoint(gx, gy));
                }
                ctx->setFrameColor(pal.accent);
                ctx->setLineWidth(2.2);
                ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
            }
            // Live velocity dot on curve
            float lvIn = static_cast<float>(engine->getLastMidiVel()) / 127.0f;
            float lvOut = shapeVelocityCurve(lvIn, curveP, sCurve);
            double dx = vcRect.left + 10.0 + lvIn * (vcRect.getWidth() - 20.0);
            double dy = vcRect.bottom - 10.0 - lvOut * (vcRect.getHeight() - 26.0);
            ctx->setFillColor(CColor(200, 68, 58, 255));
            ctx->drawEllipse(CRect(dx - 4.0, dy - 4.0, dx + 4.0, dy + 4.0), kDrawFilled);
        } else {
            // 3. FAKE ENGINE & 16-STEP OSTINATO / ARP SEQUENCER
            drawPanel(ctx, CRect(564, 372, kBaseWidth - 26, 524), 4.0, pal.panel, pal.ink, 1.0);

            arpBarsRect = CRect(574, 418, kBaseWidth - 34, 516);
            drawPanel(ctx, arpBarsRect, 3.0, pal.bg, pal.ink, 1.0);

            bool arpOn = engine->getParameter(kParamArpOn) > 0.5f;
            int activeStep = engine->getCurrentArpStep();
            double stepW = (arpBarsRect.getWidth() - 12.0) / 16.0;
            for (int s = 0; s < 16; ++s) {
                float sv = engine->getArpStep(s);
                double sx = arpBarsRect.left + 6.0 + s * stepW;
                double barH = sv * (arpBarsRect.getHeight() - 20.0);
                CRect barR(sx + 2.0, arpBarsRect.bottom - 14.0 - barH, sx + stepW - 2.0, arpBarsRect.bottom - 14.0);
                bool isCur = arpOn && (s == activeStep);
                ctx->setFillColor(isCur ? CColor(205, 76, 62, 255) : (sv > 0.05f ? pal.accent : pal.muted));
                ctx->drawRect(barR, kDrawFilled);
                char sb[4]; std::snprintf(sb, sizeof(sb), "%d", s + 1);
                ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
                ctx->drawString(UTF8String(sb), CRect(sx, arpBarsRect.bottom - 14.0, sx + stepW, arpBarsRect.bottom), kCenterText, true);
            }
        }

        // Draw Edit Page sliders & buttons
        for (const auto& ctl : pageControls) {
            bool hi = isDraggingCtl && draggingCtl.paramId == ctl.paramId;
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), hi);
        }

        int pbMode = static_cast<int>(std::round(engine->getParameter(kParamPlaybackMode) * 2.0f));
        const char* pbNames[3] = { "MODE: DFD LOOP", "MODE: ONE-SHOT", "MODE: LEGATO" };
        int chokeGrp = static_cast<int>(std::round(engine->getParameter(kParamChokeGroup) * 4.0f));
        int rrMode = static_cast<int>(std::round(engine->getParameter(kParamRrMode) * 2.0f));
        const char* rrModeNames[3] = { "RR: CYCLE", "RR: RAND NO-REP", "RR: AUTO FAKE" };
        float rateP = engine->getParameter(kParamArpRate);
        const char* rateLbl = (rateP < 0.33f) ? "1/8" : ((rateP < 0.66f) ? "1/16" : "1/16T");
        int scaleIdx = static_cast<int>(std::round(engine->getParameter(kParamArpScale) * 3.0f));
        const char* scaleNames[4] = { "CHROM", "MAJOR", "MINOR", "CARNATIC" };

        for (const auto& btn : pageButtons) {
            bool act = false;
            char dynLbl[48];
            const char* lbl = btn.label;

            if (btn.id == kActEditSubWave) act = (editSubTab == 0);
            else if (btn.id == kActEditSubEnv) act = (editSubTab == 1);
            else if (btn.id == kActEditSubFake) act = (editSubTab == 2);
            else if (btn.id == kActCycleRrFilter) {
                if (rrFilter == 0) lbl = "RR: ALL";
                else { std::snprintf(dynLbl, sizeof(dynLbl), "RR: %d", rrFilter); lbl = dynLbl; act = true; }
            } else if (selZone && btn.id == kActZonePanCycle) {
                int pInt = static_cast<int>(std::round(selZone->pan * 100.0f));
                if (std::abs(pInt) < 5) lbl = "PAN:C";
                else { std::snprintf(dynLbl, sizeof(dynLbl), pInt < 0 ? "PAN:%dL" : "PAN:%dR", std::abs(pInt)); lbl = dynLbl; act = true; }
            } else if (selZone && btn.id == kActZoneChokeCycle) {
                std::snprintf(dynLbl, sizeof(dynLbl), "CHK:%d", selZone->chokeGroup);
                lbl = dynLbl; act = (selZone->chokeGroup > 0);
            } else if (selZone && btn.id == kActZoneBusCycle) {
                if (selZone->outputBus < 0) lbl = "OUT:ART";
                else { std::snprintf(dynLbl, sizeof(dynLbl), "OUT:ST.%d", selZone->outputBus + 1); lbl = dynLbl; act = true; }
            } else if (selZone && btn.id == kActZoneRevToggle)      act = selZone->reverse;
            else if (selZone && btn.id == kActZonePhaseToggle)      act = selZone->phaseInvert;
            else if (selZone && btn.id == kActZoneRelTrigToggle)    act = selZone->releaseTrigger;
            else if (selZone && btn.id == kActZoneVelXfadeToggle)   act = selZone->velXfade;
            else if (btn.id == kActWaveLoopMode) {
                int lm = selZone ? selZone->loopMode : kLoopOff;
                std::snprintf(dynLbl, sizeof(dynLbl), "LOOP: %s", getLoopModeName(lm));
                lbl = dynLbl; act = (lm != kLoopOff);
            } else if (btn.id == kActWaveZeroCross) {
                act = zeroCrossSnapOn;
                lbl = act ? "ZERO-X: ON" : "ZERO-X: OFF";
            } else if (btn.id == kActCycleMode) {
                lbl = pbNames[std::max(0, std::min(2, pbMode))]; act = (pbMode != 0);
            } else if (btn.id == kActCycleChoke) {
                if (chokeGrp == 0) lbl = "CHOKE: OFF";
                else { std::snprintf(dynLbl, sizeof(dynLbl), "CHOKE: GRP %d", chokeGrp); lbl = dynLbl; act = true; }
            } else if (btn.id == kActVelSCurveToggle) {
                act = engine->getParameter(kParamVelSCurve) > 0.5f;
                lbl = act ? "S-CURVE: ON" : "S-CURVE: OFF";
            } else if (btn.id == kActFakeRR) {
                act = engine->getParameter(kParamFakeRR) > 0.5f;
                lbl = act ? "FAKE RR: ON" : "FAKE RR: OFF";
            } else if (btn.id == kActFakeVel) {
                act = engine->getParameter(kParamFakeVel) > 0.5f;
                lbl = act ? "FAKE VEL: ON" : "FAKE VEL: OFF";
            } else if (btn.id == kActOneShot) {
                act = engine->getParameter(kParamOneShot) > 0.5f;
            } else if (btn.id == kActRrModeCycle) {
                lbl = rrModeNames[std::max(0, std::min(2, rrMode))]; act = true;
            } else if (btn.id == kActArpOn) {
                act = engine->getParameter(kParamArpOn) > 0.5f;
                lbl = act ? "ARP: ON" : "ARP: OFF";
            } else if (btn.id == kActArpRateCycle) {
                lbl = rateLbl;
            } else if (btn.id == kActArpScaleCycle) {
                lbl = scaleNames[std::max(0, std::min(3, scaleIdx))]; act = (scaleIdx > 0);
            } else if (btn.id == kActArpOctToggle) {
                act = engine->getParameter(kParamArpOct) > 0.5f;
                lbl = act ? "2 OCT" : "1 OCT";
            }

            drawActionBtn(ctx, pal, btn.rect, lbl, act);
        }
    }

    void drawDesignPage(CDrawContext* ctx, const ThemePalette& pal, const CRect& body) {
        drawPanel(ctx, body, 6.0, pal.panel, pal.ink, 1.0);
        DesignLayoutState ds = engine->getDesignState();

        // Left Panel: UI Templates, Branding & Skin
        drawPanel(ctx, CRect(20, 130, 358, 524), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("UI TEMPLATES, BRANDING & SKIN"), CRect(32, 136, 344, 156), kLeftText, true);

        // Skin Opacity horizontal slider
        skinOpacityRect = CRect(32, 424, 344, 466);
        ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("SKIN OPACITY"), CRect(34, 424, 220, 440), kLeftText, true);
        char opBuf[16]; std::snprintf(opBuf, sizeof(opBuf), "%.0f%%", ds.skinOpacity * 100.0f);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(opBuf), CRect(260, 424, 342, 440), kRightText, true);
        double ty = 454.0, sx0 = 40.0, sx1 = 336.0;
        ctx->setFrameColor(pal.muted); ctx->setLineWidth(2.0);
        ctx->drawLine(CPoint(sx0, ty), CPoint(sx1, ty));
        double spx = sx0 + ds.skinOpacity * (sx1 - sx0);
        ctx->setFrameColor(pal.accent); ctx->setLineWidth(2.6);
        ctx->drawLine(CPoint(sx0, ty), CPoint(spx, ty));
        ctx->setFillColor(pal.handle); ctx->setFrameColor(pal.ink); ctx->setLineWidth(1.2);
        ctx->drawEllipse(CRect(spx - 6, ty - 6, spx + 6, ty + 6), kDrawFilledAndStroked);

        std::string skinNote = ds.customSkinPath.empty() ? "Skin: Default Paper Sketch" : ("Skin: " + pathToUtf8(utf8ToPath(ds.customSkinPath).filename()));
        ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(skinNote), CRect(32, 482, 344, 514), kLeftText, true);

        // Center Panel: Main Page Widget Visibility & Portable Pack Export
        drawPanel(ctx, CRect(370, 130, 712, 524), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("MAIN PAGE WIDGETS (SHOW / HIDE)"), CRect(382, 136, 700, 156), kLeftText, true);
        ctx->drawString(UTF8String("PORTABLE .KORTEX PACKAGER"), CRect(382, 400, 700, 420), kLeftText, true);
        ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String("Saves WAVs into ./Samples & Skin into ./Skins"), CRect(382, 484, 700, 510), kCenterText, true);

        // Right Panel: Live Drag & Place Preview Blueprint
        drawPanel(ctx, CRect(724, 130, kBaseWidth - 20, 524), 5.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontHeader); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("LIVE DRAG & PLACE PREVIEW"), CRect(736, 136, 1080, 156), kLeftText, true);

        designPreviewRect = CRect(736, 162, kBaseWidth - 32, 488);
        drawPanel(ctx, designPreviewRect, 4.0, pal.bg, pal.ink, 1.2);

        const char* boxNames[6] = { "DYN", "EXPR", "SUPER DIAL", "METER", "ARTICULATIONS", "CONTROLS" };
        for (int i = 0; i < 6; ++i) {
            CRect br = getDesignPreviewWidgetRect(i, ds);
            bool hi = (draggingDesignWidget == i);
            drawPanel(ctx, br, 3.0, hi ? pal.accent : pal.panel, hi ? pal.ink : pal.accent, hi ? 2.0 : 1.3);
            ctx->setFont(fontSmall);
            ctx->setFontColor(hi ? CColor(255, 255, 255, 255) : pal.ink);
            ctx->drawString(UTF8String(boxNames[i]), br, kCenterText, true);
        }

        ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String("Drag boxes above to move widgets on Main Page"), CRect(736, 496, kBaseWidth - 32, 518), kCenterText, true);

        // Draw Design Page buttons
        for (const auto& btn : pageButtons) {
            bool act = false;
            char dynLbl[64];
            const char* lbl = btn.label;
            if (btn.id >= kActDesignTmpl0 && btn.id < kActDesignTmpl0 + 3) {
                act = (ds.templateId == (btn.id - kActDesignTmpl0));
            } else if (btn.id == kActDesignTitleCycle) {
                std::snprintf(dynLbl, sizeof(dynLbl), "TITLE: %s (CLICK)", ds.libraryTitle.c_str());
                lbl = dynLbl;
            } else if (btn.id >= kActDesignVis0 && btn.id < kActDesignVis0 + 8) {
                int w = btn.id - kActDesignVis0;
                act = ds.widgetVisible[w];
                std::snprintf(dynLbl, sizeof(dynLbl), "%s: %s", btn.label, act ? "ON" : "OFF");
                lbl = dynLbl;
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
        drawKeyboardStrip(ctx, pal, keyboardRect, 24, 84, 36);
    }

    void drawKeyboardStrip(CDrawContext* ctx, const ThemePalette& pal, const CRect& rect,
                           int startNote, int endNote, int numWhite) {
        double wWidth = rect.getWidth() / numWhite;
        int wIdx = 0;
        for (int n = startNote; n <= endNote; ++n) {
            if (isBlackKey(n)) continue;
            bool held = (n == mouseHeldNote) || engine->isMidiNoteHeld(n);
            bool isKs = (n >= 24 && n < 24 + kNumArticulations);
            CRect kr(rect.left + wIdx * wWidth, rect.top,
                     rect.left + (wIdx + 1) * wWidth - 1, rect.bottom);
            ctx->setFillColor(held ? pal.accent : (isKs ? pal.panelAlt : pal.keyWhite));
            ctx->setFrameColor(pal.ink);
            ctx->setLineWidth(1.0);
            ctx->drawRect(kr, kDrawFilledAndStroked);
            if (n % 12 == 0 && rect.getHeight() > 36) {
                ctx->setFont(fontSmall); ctx->setFontColor(pal.muted);
                ctx->drawString(UTF8String(midiNoteToString(n)), CRect(kr.left, kr.bottom - 16, kr.right, kr.bottom - 2), kCenterText, true);
            }
            ++wIdx;
        }
        wIdx = 0;
        double bWidth = wWidth * 0.60;
        double bHeight = rect.getHeight() * 0.58;
        for (int n = startNote; n <= endNote; ++n) {
            if (!isBlackKey(n)) { ++wIdx; continue; }
            bool held = (n == mouseHeldNote) || engine->isMidiNoteHeld(n);
            double cx = rect.left + wIdx * wWidth;
            CRect kr(cx - bWidth * 0.5, rect.top, cx + bWidth * 0.5, rect.top + bHeight);
            ctx->setFillColor(held ? pal.accent : pal.keyBlack);
            ctx->setFrameColor(pal.ink);
            ctx->setLineWidth(1.0);
            ctx->drawRect(kr, kDrawFilledAndStroked);
        }
    }

    void drawSettingsModal(CDrawContext* ctx, const ThemePalette& pal) {
        ctx->setFillColor(CColor(0, 0, 0, 120));
        ctx->drawRect(getViewSize(), kDrawFilled);

        CRect modal(90, 56, kBaseWidth - 90, kBaseHeight - 36);
        drawPanel(ctx, modal, 8.0, pal.panel, pal.ink, 1.8);

        ctx->setFont(fontTitle); ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("SETTINGS - 10 THEMES, DEFAULT SWITCH & ENGINE"), CRect(modal.left + 20, modal.top + 10, modal.right - 60, modal.top + 42), kLeftText, true);

        drawActionBtn(ctx, pal, CRect(modal.right - 50, modal.top + 14, modal.right - 16, modal.top + 40), "X", false);

        for (int t = 0; t < kNumThemes; ++t) {
            const ThemePalette& tp = getThemePalette(t);
            int col = t % 5;
            int row = t / 5;
            double cardW = 166.0, cardH = 122.0, gapX = 14.0;
            double startX = modal.left + 22.0 + col * (cardW + gapX);
            double startY = modal.top + 52.0 + row * (cardH + 14.0);
            CRect card(startX, startY, startX + cardW, startY + cardH);

            bool isActive = (t == activeTheme);
            bool isDefault = (t == prefs.defaultTheme);
            drawPanel(ctx, card, 5.0, tp.bg, isActive ? pal.accent : tp.ink, isActive ? 2.5 : 1.1);

            CRect dRect(card.left + 12, card.top + 12, card.left + 56, card.top + 56);
            ctx->setFillColor(tp.panel); ctx->setFrameColor(tp.accent); ctx->setLineWidth(1.6);
            ctx->drawEllipse(dRect, kDrawFilledAndStroked);

            if (isActive)  drawActionBtn(ctx, pal, CRect(card.right - 62, card.top + 8, card.right - 8, card.top + 26), "ACTIVE", true);
            if (isDefault) drawActionBtn(ctx, pal, CRect(card.right - 68, card.top + 30, card.right - 8, card.top + 48), "DEFAULT", false);

            ctx->setFont(fontSmall); ctx->setFontColor(tp.ink);
            ctx->drawString(UTF8String(tp.name), CRect(card.left + 8, card.bottom - 26, card.right - 8, card.bottom - 6), kCenterText, true);
        }

        double rowY = modal.top + 328.0;
        bool curIsDefault = (activeTheme == prefs.defaultTheme) &&
                            (std::abs(currentZoom - prefs.defaultZoom) < 0.02) &&
                            (paperTextureOn == prefs.paperTexture);

        drawActionBtn(ctx, pal, CRect(modal.left + 22, rowY, modal.left + 188, rowY + 32), curIsDefault ? "DEFAULT: ON" : "SET AS DEFAULT", curIsDefault);
        drawActionBtn(ctx, pal, CRect(modal.left + 198, rowY, modal.left + 332, rowY + 32), "USE DEFAULT", false);
        drawActionBtn(ctx, pal, CRect(modal.left + 342, rowY, modal.left + 478, rowY + 32), "RESET FACTORY", false);

        drawActionBtn(ctx, pal, CRect(modal.left + 492, rowY, modal.left + 612, rowY + 32), paperTextureOn ? "PAPER: ON" : "PAPER: OFF", paperTextureOn);
        drawActionBtn(ctx, pal, CRect(modal.left + 622, rowY, modal.left + 722, rowY + 32),
                      engine->getParameter(kParamEcoMode) > 0.5f ? "ECO: ON" : "ECO: OFF", engine->getParameter(kParamEcoMode) > 0.5f);
        drawActionBtn(ctx, pal, CRect(modal.left + 732, rowY, modal.left + 848, rowY + 32),
                      engine->getParameter(kParamCubicInterp) > 0.5f ? "CUBIC: ON" : "CUBIC: OFF", engine->getParameter(kParamCubicInterp) > 0.5f);

        char polyBuf[24];
        std::snprintf(polyBuf, sizeof(polyBuf), "POLY: %d", engine->getMaxVoicesLimit());
        drawActionBtn(ctx, pal, CRect(modal.left + 858, rowY, modal.right - 20, rowY + 32), polyBuf, false);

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
        CRect modal(90, 56, kBaseWidth - 90, kBaseHeight - 36);
        if (CRect(modal.right - 50, modal.top + 14, modal.right - 16, modal.top + 40).pointInside(p) || !modal.pointInside(p)) {
            settingsOpen = false;
            return;
        }
        for (int t = 0; t < kNumThemes; ++t) {
            int col = t % 5, row = t / 5;
            double startX = modal.left + 22.0 + col * 180.0;
            double startY = modal.top + 52.0 + row * 136.0;
            if (CRect(startX, startY, startX + 166.0, startY + 122.0).pointInside(p)) {
                activeTheme = t;
                return;
            }
        }
        double rowY = modal.top + 328.0;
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
        if (CRect(modal.left + 492, rowY, modal.left + 612, rowY + 32).pointInside(p)) { paperTextureOn = !paperTextureOn; return; }
        if (CRect(modal.left + 622, rowY, modal.left + 722, rowY + 32).pointInside(p)) {
            setParamFromUI(kParamEcoMode, engine->getParameter(kParamEcoMode) > 0.5f ? 0.0f : 1.0f); return;
        }
        if (CRect(modal.left + 732, rowY, modal.left + 848, rowY + 32).pointInside(p)) {
            setParamFromUI(kParamCubicInterp, engine->getParameter(kParamCubicInterp) > 0.5f ? 0.0f : 1.0f); return;
        }
        if (CRect(modal.left + 858, rowY, modal.right - 20, rowY + 32).pointInside(p)) {
            float cur = engine->getParameter(kParamPolyLimit);
            float next = (cur < 0.2f) ? 0.33f : ((cur < 0.5f) ? 0.66f : ((cur < 0.8f) ? 1.0f : 0.0f));
            setParamFromUI(kParamPolyLimit, next);
            return;
        }
        double zY = rowY + 42.0;
        const double zVals[6] = { 0.50, 0.75, 1.00, 1.25, 1.50, 1.75 };
        for (int i = 0; i < 6; ++i) {
            double zx = modal.left + 22.0 + i * 74.0;
            if (CRect(zx, zY, zx + 66.0, zY + 30.0).pointInside(p) && onZoomChange) {
                onZoomChange(zVals[i]); return;
            }
        }
    }

    // ===== 2D PIANO MAPPING INTERACTION =====
    enum MapDragMode { kMapDragNone = 0, kMapDragLeft, kMapDragRight, kMapDragTop, kMapDragBottom };

    CRect zoneToMapRect(const SampleZone& z) const {
        double x0 = mapGridRect.left + (static_cast<double>(std::max(0, z.lowKey - 24)) / 84.0) * mapGridRect.getWidth();
        double x1 = mapGridRect.left + (static_cast<double>(std::min(84, z.highKey - 24 + 1)) / 84.0) * mapGridRect.getWidth();
        double yTop = mapGridRect.bottom - (static_cast<double>(z.highVel) / 127.0) * mapGridRect.getHeight();
        double yBot = mapGridRect.bottom - (static_cast<double>(std::max(0, z.lowVel - 1)) / 127.0) * mapGridRect.getHeight();
        if (x1 - x0 < 10.0) x1 = x0 + 10.0;
        if (yBot - yTop < 10.0) yTop = yBot - 10.0;
        return CRect(x0 + 1.0, yTop + 1.0, x1 - 1.0, yBot - 1.0);
    }

    bool handleEditMapMouseDown(const CPoint& p) {
        if (!mapGridRect.pointInside(p)) return false;
        auto snap = engine->getZoneSnapshot();
        if (!snap) return false;
        int curArt = engine->getActiveArticulation();

        for (int i = static_cast<int>(snap->zones.size()) - 1; i >= 0; --i) {
            const auto& z = snap->zones[i];
            if (z->articulation != curArt) continue;
            if (rrFilter > 0 && z->rrIndex != rrFilter) continue;
            CRect zr = zoneToMapRect(*z);
            if (zr.pointInside(p)) {
                selectedZoneIdx = i;
                if (std::abs(p.x - zr.left) < 8.0) mapDragMode = kMapDragLeft;
                else if (std::abs(p.x - zr.right) < 8.0) mapDragMode = kMapDragRight;
                else if (std::abs(p.y - zr.top) < 7.0) mapDragMode = kMapDragTop;
                else if (std::abs(p.y - zr.bottom) < 7.0) mapDragMode = kMapDragBottom;
                else mapDragMode = kMapDragNone;
                return true;
            }
        }
        return false;
    }

    void handleEditMapMouseMove(const CPoint& p) {
        if (selectedZoneIdx < 0) return;
        double nx = std::max(0.0, std::min(1.0, (p.x - mapGridRect.left) / std::max(1.0, mapGridRect.getWidth())));
        double ny = std::max(0.0, std::min(1.0, (mapGridRect.bottom - p.y) / std::max(1.0, mapGridRect.getHeight())));
        int keyVal = std::max(0, std::min(127, 24 + static_cast<int>(std::round(nx * 84.0))));
        int velVal = std::max(1, std::min(127, static_cast<int>(std::round(ny * 127.0))));
        int zIdx = selectedZoneIdx;
        MapDragMode mode = mapDragMode;

        engine->mutateZones([zIdx, mode, keyVal, velVal](std::vector<std::shared_ptr<SampleZone>>& zones) {
            if (zIdx < 0 || zIdx >= static_cast<int>(zones.size())) return;
            auto& z = *zones[zIdx];
            if (mode == kMapDragLeft) z.lowKey = std::min(z.highKey, keyVal);
            else if (mode == kMapDragRight) z.highKey = std::max(z.lowKey, keyVal);
            else if (mode == kMapDragTop) z.highVel = std::max(z.lowVel + 1, velVal);
            else if (mode == kMapDragBottom) z.lowVel = std::min(z.highVel - 1, velVal);
        });
    }

    // ===== WAVE EDITOR MARKER DRAGGING (0=S, 1=S.MOD, 2=L1, 3=L2, 4=E) =====
    bool handleWaveMouseDown(const CPoint& p) {
        if (!waveRect.pointInside(p) || selectedZoneIdx < 0) return false;
        auto snap = engine->getZoneSnapshot();
        if (!snap || selectedZoneIdx >= static_cast<int>(snap->zones.size())) return false;
        const auto& z = *snap->zones[selectedZoneIdx];
        if (z.totalFrames == 0) return false;

        int wSpan = static_cast<int>(waveRect.getWidth()) - 12;
        double viewSpan = 1.0 / waveZoom;
        double viewStart = std::max(0.0, std::min(1.0 - viewSpan, waveScroll));
        auto frameToX = [&](uint32_t fr) -> double {
            double norm = static_cast<double>(fr) / static_cast<double>(z.totalFrames);
            return waveRect.left + 6.0 + ((norm - viewStart) / viewSpan) * wSpan;
        };

        uint32_t eFr = (z.endOffsetFrames > 0 && z.endOffsetFrames <= z.totalFrames) ? z.endOffsetFrames : z.totalFrames - 1;
        double xs[5] = {
            frameToX(z.startOffsetFrames),
            frameToX(z.startOffsetFrames + z.startModFrames),
            frameToX(z.loopStart),
            frameToX(z.loopEnd),
            frameToX(eFr)
        };
        int best = -1;
        double bestDist = 18.0;
        for (int m = 0; m < 5; ++m) {
            if ((m == 2 || m == 3) && z.loopMode == kLoopOff) continue;
            double d = std::abs(p.x - xs[m]);
            if (d < bestDist) { bestDist = d; best = m; }
        }
        if (best >= 0) {
            waveDragMarker = best;
            return true;
        }
        return false;
    }

    void handleWaveMouseMove(const CPoint& p) {
        if (selectedZoneIdx < 0 || waveDragMarker < 0) return;
        int wSpan = static_cast<int>(waveRect.getWidth()) - 12;
        double viewSpan = 1.0 / waveZoom;
        double viewStart = std::max(0.0, std::min(1.0 - viewSpan, waveScroll));
        double rel = std::max(0.0, std::min(1.0, (p.x - (waveRect.left + 6.0)) / std::max(1, wSpan)));
        double norm = std::max(0.0, std::min(1.0, viewStart + rel * viewSpan));

        int zIdx = selectedZoneIdx;
        int mk = waveDragMarker;
        bool zc = zeroCrossSnapOn;
        engine->mutateZones([this, zIdx, mk, norm, zc](std::vector<std::shared_ptr<SampleZone>>& zones) {
            if (zIdx < 0 || zIdx >= static_cast<int>(zones.size())) return;
            auto& z = *zones[zIdx];
            if (z.totalFrames < 128) return;
            uint32_t fr = static_cast<uint32_t>(norm * static_cast<double>(z.totalFrames - 1));
            if (zc) fr = engine->findZeroCrossingInZone(z, fr);

            if (mk == 0) {
                uint32_t maxS = (z.endOffsetFrames > 64) ? (z.endOffsetFrames - 64) : (z.totalFrames - 64);
                z.startOffsetFrames = std::min(maxS, fr);
            } else if (mk == 1) {
                z.startModFrames = (fr > z.startOffsetFrames) ? (fr - z.startOffsetFrames) : 0;
            } else if (mk == 2) {
                z.loopStart = std::min<uint32_t>((z.loopEnd > 64u ? z.loopEnd - 64u : 0u), fr);
            } else if (mk == 3) {
                z.loopEnd = std::max<uint32_t>(z.loopStart + 64u, std::min<uint32_t>(z.totalFrames - 1u, fr));
            } else if (mk == 4) {
                z.endOffsetFrames = std::max<uint32_t>(z.startOffsetFrames + 64u, std::min<uint32_t>(z.totalFrames, fr));
            }
        });
    }

    // ===== 16-STEP OSTINATO ARP BARS =====
    bool handleArpBarsClick(const CPoint& p) {
        if (!arpBarsRect.pointInside(p)) return false;
        isDraggingArpBars = true;
        double stepW = (arpBarsRect.getWidth() - 12.0) / 16.0;
        int idx = static_cast<int>((p.x - (arpBarsRect.left + 6.0)) / std::max(1.0, stepW));
        idx = std::max(0, std::min(15, idx));
        float val = static_cast<float>((arpBarsRect.bottom - 14.0 - p.y) / std::max(1.0, arpBarsRect.getHeight() - 20.0));
        val = std::max(0.0f, std::min(1.0f, val));
        if (val < 0.06f) val = 0.0f;
        engine->setArpStep(idx, val);
        return true;
    }

    // ===== DESIGN PAGE DRAG & PLACE PREVIEW =====
    CRect getDesignPreviewWidgetRect(int idx, const DesignLayoutState& ds) const {
        static const double kBase[6][4] = {
            { 0.30, 0.06, 0.09, 0.52 }, // 0: Dynamics
            { 0.40, 0.06, 0.09, 0.52 }, // 1: Expression
            { 0.52, 0.06, 0.24, 0.52 }, // 2: Super Dial
            { 0.80, 0.06, 0.08, 0.52 }, // 3: Meter
            { 0.04, 0.64, 0.34, 0.30 }, // 4: Articulations
            { 0.42, 0.64, 0.54, 0.30 }  // 5: Controls
        };
        double pw = designPreviewRect.getWidth();
        double ph = designPreviewRect.getHeight();
        double x = designPreviewRect.left + kBase[idx][0] * pw + (ds.widgetDx[idx] / 1100.0) * pw;
        double y = designPreviewRect.top  + kBase[idx][1] * ph + (ds.widgetDy[idx] / 410.0) * ph;
        double w = kBase[idx][2] * pw;
        double h = kBase[idx][3] * ph;
        return CRect(x, y, x + w, y + h);
    }

    bool handleDesignPreviewMouseDown(const CPoint& p) {
        if (!designPreviewRect.pointInside(p)) return false;
        DesignLayoutState ds = engine->getDesignState();
        for (int i = 5; i >= 0; --i) {
            if (getDesignPreviewWidgetRect(i, ds).pointInside(p)) {
                draggingDesignWidget = i;
                designDragStartPos = p;
                designDragOrigDx = ds.widgetDx[i];
                designDragOrigDy = ds.widgetDy[i];
                return true;
            }
        }
        return false;
    }

    void handleDesignPreviewMouseMove(const CPoint& p) {
        if (draggingDesignWidget < 0) return;
        double pw = std::max(1.0, designPreviewRect.getWidth());
        double ph = std::max(1.0, designPreviewRect.getHeight());
        float newDx = static_cast<float>(designDragOrigDx + ((p.x - designDragStartPos.x) / pw) * 1100.0);
        float newDy = static_cast<float>(designDragOrigDy + ((p.y - designDragStartPos.y) / ph) * 410.0);
        newDx = std::max(-120.0f, std::min(120.0f, newDx));
        newDy = std::max(-60.0f, std::min(60.0f, newDy));
        DesignLayoutState ds = engine->getDesignState();
        ds.widgetDx[draggingDesignWidget] = newDx;
        ds.widgetDy[draggingDesignWidget] = newDy;
        engine->setDesignState(ds);
    }

    void updateSkinOpacityFromPoint(const CPoint& p) {
        float v = static_cast<float>((p.x - 40.0) / (336.0 - 40.0));
        v = std::max(0.0f, std::min(1.0f, v));
        DesignLayoutState ds = engine->getDesignState();
        ds.skinOpacity = v;
        engine->setDesignState(ds);
    }

    void handleAction(int id) {
        if (id == kActTabMain)        { currentPage = 0; rebuildControlsForPage(); return; }
        if (id == kActTabMix)         { currentPage = 1; rebuildControlsForPage(); return; }
        if (id == kActTabEdit)        { currentPage = 2; rebuildControlsForPage(); return; }
        if (id == kActTabDesign)      { currentPage = 3; rebuildControlsForPage(); return; }
        if (id == kActSettingsGear)   { settingsOpen = !settingsOpen; return; }
        if (id == kActEco)            { setParamFromUI(kParamEcoMode, engine->getParameter(kParamEcoMode) > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActPurge)          { engine->purgeUnusedArticulations(); return; }
        if (id == kActPanic)          { engine->panicAllVoices(); return; }
        if (id == kActLoadWav)        { openWavDialog(); return; }
        if (id == kActClearZones)     { engine->clearAllZones(); selectedZoneIdx = -1; return; }
        if (id == kActSavePreset)     { openPresetDialog(true, false); return; }
        if (id == kActCollectPack)    { openPresetDialog(true, true); return; }
        if (id == kActLoadPreset)     { openPresetDialog(false, false); return; }
        if (id == kActArpOn)          { setParamFromUI(kParamArpOn, engine->getParameter(kParamArpOn) > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActMultiOutOn)     { setParamFromUI(kParamMultiOutOn, engine->getParameter(kParamMultiOutOn) > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActFakeRR)         { setParamFromUI(kParamFakeRR, engine->getParameter(kParamFakeRR) > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActFakeVel)        { setParamFromUI(kParamFakeVel, engine->getParameter(kParamFakeVel) > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActOneShot)        { setParamFromUI(kParamOneShot, engine->getParameter(kParamOneShot) > 0.5f ? 0.0f : 1.0f); return; }

        if (id == kActZoomCycle && onZoomChange) {
            const double steps[6] = { 0.50, 0.75, 1.00, 1.25, 1.50, 1.75 };
            int nextIdx = 2;
            for (int i = 0; i < 6; ++i) if (std::abs(currentZoom - steps[i]) < 0.04) { nextIdx = (i + 1) % 6; break; }
            onZoomChange(steps[nextIdx]);
            return;
        }

        // Articulations & Multi-Out Bus cycling
        if (id >= kActArt0 && id < kActArt0 + kNumArticulations) {
            setParamFromUI(kParamArticulation, static_cast<float>(id - kActArt0) / static_cast<float>(kNumArticulations - 1));
            return;
        }
        if (id >= kActArtBus0 && id < kActArtBus0 + kNumArticulations) {
            int a = id - kActArtBus0;
            engine->setArtOutputBus(a, (engine->getArtOutputBus(a) + 1) % kMaxOutputBuses);
            return;
        }
        if (id >= kActDrumPad0 && id < kActDrumPad0 + 8) {
            int n = 36 + (id - kActDrumPad0);
            mouseHeldNote = n;
            engine->noteOn(n, 0.90f);
            return;
        }

        // Mix Page Mic Presets & Channel Controls
        if (id == kActMicPresetClose) {
            activeMicPreset = 0;
            setParamFromUI(kParamMicC, 0.92f); setParamFromUI(kParamMicT, 0.35f);
            setParamFromUI(kParamMicA, 0.15f); setParamFromUI(kParamMicO, 0.10f);
            setParamFromUI(kParamMicCOn, 1.0f); setParamFromUI(kParamMicTOn, 1.0f);
            setParamFromUI(kParamMicAOn, 0.0f); setParamFromUI(kParamMicOOn, 0.0f);
            setParamFromUI(kParamEasyMix, 0.10f); return;
        }
        if (id == kActMicPresetClassic) {
            activeMicPreset = 1;
            setParamFromUI(kParamMicC, 0.85f); setParamFromUI(kParamMicT, 0.72f);
            setParamFromUI(kParamMicA, 0.45f); setParamFromUI(kParamMicO, 0.30f);
            setParamFromUI(kParamMicCOn, 1.0f); setParamFromUI(kParamMicTOn, 1.0f);
            setParamFromUI(kParamMicAOn, 1.0f); setParamFromUI(kParamMicOOn, 0.0f);
            setParamFromUI(kParamEasyMix, 0.25f); return;
        }
        if (id == kActMicPresetWide) {
            activeMicPreset = 2;
            setParamFromUI(kParamMicC, 0.65f); setParamFromUI(kParamMicT, 0.82f);
            setParamFromUI(kParamMicA, 0.62f); setParamFromUI(kParamMicO, 0.78f);
            setParamFromUI(kParamMicCOn, 1.0f); setParamFromUI(kParamMicTOn, 1.0f);
            setParamFromUI(kParamMicAOn, 1.0f); setParamFromUI(kParamMicOOn, 1.0f);
            setParamFromUI(kParamEasyMix, 0.55f); return;
        }
        if (id == kActMicPresetEpic) {
            activeMicPreset = 3;
            setParamFromUI(kParamMicC, 0.50f); setParamFromUI(kParamMicT, 0.85f);
            setParamFromUI(kParamMicA, 0.90f); setParamFromUI(kParamMicO, 0.82f);
            setParamFromUI(kParamMicCOn, 1.0f); setParamFromUI(kParamMicTOn, 1.0f);
            setParamFromUI(kParamMicAOn, 1.0f); setParamFromUI(kParamMicOOn, 1.0f);
            setParamFromUI(kParamEasyMix, 0.80f); return;
        }

        if (id >= kActMicCOn && id <= kActMicOOn) {
            ParamID pid = static_cast<ParamID>(kParamMicCOn + (id - kActMicCOn));
            setParamFromUI(pid, engine->getParameter(pid) > 0.5f ? 0.0f : 1.0f); return;
        }
        if (id >= kActMicCMute && id <= kActMicOMute) {
            int m = id - kActMicCMute; engine->setMicMute(m, !engine->getMicMute(m)); return;
        }
        if (id >= kActMicCSolo && id <= kActMicOSolo) {
            int m = id - kActMicCSolo; engine->setMicSolo(m, !engine->getMicSolo(m)); return;
        }
        if (id >= kActMicCBus && id <= kActMicOBus) {
            int m = id - kActMicCBus; engine->setMicOutputBus(m, (engine->getMicOutputBus(m) + 1) % kMaxOutputBuses); return;
        }
        if (id == kActEqOn)     { setParamFromUI(kParamEqOn,     engine->getParameter(kParamEqOn)     > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActWidthOn)  { setParamFromUI(kParamWidthOn,  engine->getParameter(kParamWidthOn)  > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActPunchOn)  { setParamFromUI(kParamPunchOn,  engine->getParameter(kParamPunchOn)  > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActReverbOn) { setParamFromUI(kParamReverbOn, engine->getParameter(kParamReverbOn) > 0.5f ? 0.0f : 1.0f); return; }

        // Edit Page Sub-Tabs & Batch Tools
        if (id == kActEditSubWave) { editSubTab = 0; rebuildControlsForPage(); return; }
        if (id == kActEditSubEnv)  { editSubTab = 1; rebuildControlsForPage(); return; }
        if (id == kActEditSubFake) { editSubTab = 2; rebuildControlsForPage(); return; }
        if (id == kActAutoMap)     { engine->autoMapActiveArticulation(); return; }
        if (id == kActSplitVel)    { engine->autoSplitVelocityForZone(selectedZoneIdx); return; }
        if (id == kActFillGaps)    { engine->fillKeyGapsActiveArticulation(); return; }
        if (id == kActCycleRrFilter) { rrFilter = (rrFilter + 1) % 4; return; }
        if (id == kActDeleteZone && selectedZoneIdx >= 0) {
            int zIdx = selectedZoneIdx;
            engine->mutateZones([zIdx](std::vector<std::shared_ptr<SampleZone>>& zs) {
                if (zIdx >= 0 && zIdx < static_cast<int>(zs.size())) zs.erase(zs.begin() + zIdx);
            }, "Removed selected zone.");
            selectedZoneIdx = -1;
            return;
        }

        // Zone Inspector mutations
        if (selectedZoneIdx >= 0 && id >= kActZoneRootMinus && id <= kActZoneVelXfadeToggle) {
            int zIdx = selectedZoneIdx;
            engine->mutateZones([zIdx, id](std::vector<std::shared_ptr<SampleZone>>& zs) {
                if (zIdx < 0 || zIdx >= static_cast<int>(zs.size())) return;
                auto& z = *zs[zIdx];
                if (id == kActZoneRootMinus)      z.rootKey = std::max(0, z.rootKey - 1);
                else if (id == kActZoneRootPlus)  z.rootKey = std::min(127, z.rootKey + 1);
                else if (id == kActZoneGainMinus) z.gainDb = std::max(-18.0f, z.gainDb - 1.0f);
                else if (id == kActZoneGainPlus)  z.gainDb = std::min(12.0f, z.gainDb + 1.0f);
                else if (id == kActZonePanCycle) {
                    if (z.pan < -0.35f) z.pan = -0.25f;
                    else if (z.pan < -0.10f) z.pan = 0.0f;
                    else if (z.pan < 0.10f) z.pan = 0.25f;
                    else if (z.pan < 0.35f) z.pan = 0.50f;
                    else z.pan = -0.50f;
                }
                else if (id == kActZoneTuneMinus) z.tuneCents = std::max(-100.0f, z.tuneCents - 5.0f);
                else if (id == kActZoneTunePlus)  z.tuneCents = std::min(100.0f, z.tuneCents + 5.0f);
                else if (id == kActZoneChokeCycle)z.chokeGroup = (z.chokeGroup + 1) % 5;
                else if (id == kActZoneBusCycle)  z.outputBus = (z.outputBus >= kMaxOutputBuses - 1) ? -1 : (z.outputBus + 1);
                else if (id == kActZoneRevToggle) z.reverse = !z.reverse;
                else if (id == kActZonePhaseToggle)   z.phaseInvert = !z.phaseInvert;
                else if (id == kActZoneRelTrigToggle) z.releaseTrigger = !z.releaseTrigger;
                else if (id == kActZoneVelXfadeToggle)z.velXfade = !z.velXfade;
            });
            return;
        }

        // Wave Editor toolbar actions
        if (id == kActWaveLoopMode && selectedZoneIdx >= 0) {
            int zIdx = selectedZoneIdx;
            engine->mutateZones([zIdx](std::vector<std::shared_ptr<SampleZone>>& zs) {
                if (zIdx < 0 || zIdx >= static_cast<int>(zs.size())) return;
                auto& z = *zs[zIdx];
                z.loopMode = (z.loopMode + 1) % 4;
                z.hasLoop = (z.loopMode != kLoopOff);
                if (z.hasLoop && z.loopEnd <= z.loopStart + 64 && z.totalFrames > 256) {
                    z.loopStart = z.totalFrames / 4;
                    z.loopEnd = (z.totalFrames * 3) / 4;
                }
            });
            return;
        }
        if (id == kActWaveZeroCross) { zeroCrossSnapOn = !zeroCrossSnapOn; return; }
        if (id == kActWaveAutoTrim)  { engine->autoTrimZone(selectedZoneIdx); return; }
        if (id == kActWaveNorm)      { engine->autoNormalizeZone(selectedZoneIdx); return; }
        if (id == kActWaveAudition)  { engine->auditionZone(selectedZoneIdx); return; }
        if (id == kActWaveZoomIn)    { waveZoom = std::min(16.0, waveZoom * 2.0); return; }
        if (id == kActWaveZoomOut)   { waveZoom = std::max(1.0, waveZoom * 0.5); if (waveZoom <= 1.01) waveScroll = 0.0; return; }

        // Env / Vel / Arp / RR controls
        if (id == kActCycleMode) {
            int cur = static_cast<int>(std::round(engine->getParameter(kParamPlaybackMode) * 2.0f));
            setParamFromUI(kParamPlaybackMode, static_cast<float>((cur + 1) % 3) / 2.0f); return;
        }
        if (id == kActCycleChoke) {
            int cur = static_cast<int>(std::round(engine->getParameter(kParamChokeGroup) * 4.0f));
            setParamFromUI(kParamChokeGroup, static_cast<float>((cur + 1) % 5) / 4.0f); return;
        }
        if (id == kActVelSCurveToggle) { setParamFromUI(kParamVelSCurve, engine->getParameter(kParamVelSCurve) > 0.5f ? 0.0f : 1.0f); return; }
        if (id == kActVelCurveLinear)  { setParamFromUI(kParamVelCurve, 0.50f); setParamFromUI(kParamVelSCurve, 0.0f); return; }
        if (id == kActRrModeCycle) {
            int cur = static_cast<int>(std::round(engine->getParameter(kParamRrMode) * 2.0f));
            setParamFromUI(kParamRrMode, static_cast<float>((cur + 1) % 3) / 2.0f); return;
        }
        if (id == kActArpRateCycle) {
            float cur = engine->getParameter(kParamArpRate);
            setParamFromUI(kParamArpRate, (cur < 0.33f) ? 0.50f : ((cur < 0.66f) ? 1.00f : 0.00f)); return;
        }
        if (id == kActArpScaleCycle) {
            int cur = static_cast<int>(std::round(engine->getParameter(kParamArpScale) * 3.0f));
            setParamFromUI(kParamArpScale, static_cast<float>((cur + 1) % 4) / 3.0f); return;
        }
        if (id == kActArpOctToggle) { setParamFromUI(kParamArpOct, engine->getParameter(kParamArpOct) > 0.5f ? 0.0f : 1.0f); return; }

        // Design Page controls
        if (id >= kActDesignTmpl0 && id < kActDesignTmpl0 + 3) {
            DesignLayoutState ds = engine->getDesignState();
            ds.templateId = id - kActDesignTmpl0;
            engine->setDesignState(ds);
            return;
        }
        if (id == kActDesignTitleCycle) {
            static constexpr const char* kTitles[6] = {
                "KORTEX", "CINE STRINGS", "TAMIL FOLK PERC", "NOISE FOLEY", "SCORING BRASS", "STUDIO KEYS"
            };
            DesignLayoutState ds = engine->getDesignState();
            int cur = 0;
            for (int i = 0; i < 6; ++i) if (ds.libraryTitle == kTitles[i]) { cur = i; break; }
            ds.libraryTitle = kTitles[(cur + 1) % 6];
            engine->setDesignState(ds);
            return;
        }
        if (id == kActDesignLoadSkin) { openSkinDialog(); return; }
        if (id == kActDesignClearSkin) {
            DesignLayoutState ds = engine->getDesignState();
            ds.customSkinPath.clear();
            engine->setDesignState(ds);
            refreshCustomSkinBitmap();
            return;
        }
        if (id == kActDesignResetLayout) {
            DesignLayoutState ds = engine->getDesignState();
            ds.widgetVisible = { true, true, true, true, true, true, true, true };
            ds.widgetDx = { 0, 0, 0, 0, 0, 0 };
            ds.widgetDy = { 0, 0, 0, 0, 0, 0 };
            engine->setDesignState(ds);
            return;
        }
        if (id >= kActDesignVis0 && id < kActDesignVis0 + 8) {
            DesignLayoutState ds = engine->getDesignState();
            int w = id - kActDesignVis0;
            ds.widgetVisible[w] = !ds.widgetVisible[w];
            engine->setDesignState(ds);
            return;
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

    void openSkinDialog() {
        if (!getFrame()) return;
        if (auto selector = VSTGUI::owned(CNewFileSelector::create(getFrame(), CNewFileSelector::kSelectFile))) {
            selector->setTitle("Kortex Design - Load Background Skin (.PNG / .JPG)");
            selector->addFileExtension(CFileExtension("PNG Image", "png"));
            selector->addFileExtension(CFileExtension("JPEG Image", "jpg"));
            selector->run([this](CNewFileSelector* sel) {
                if (sel->getNumSelectedFiles() > 0) {
                    if (auto p = sel->getSelectedFile(0)) {
                        DesignLayoutState ds = engine->getDesignState();
                        ds.customSkinPath = p;
                        engine->setDesignState(ds);
                        refreshCustomSkinBitmap();
                        invalid();
                    }
                }
            });
        }
    }

    void openPresetDialog(bool isSave, bool collectAssets) {
        if (!getFrame()) return;
        auto style = isSave ? CNewFileSelector::kSelectSaveFile : CNewFileSelector::kSelectFile;
        if (auto selector = VSTGUI::owned(CNewFileSelector::create(getFrame(), style))) {
            selector->setTitle(isSave ? (collectAssets ? "Collect & Save Portable Pack (.kortex)" : "Save Kortex Preset (.kortex)")
                                      : "Load Kortex Preset (.kortex)");
            selector->setDefaultExtension(CFileExtension("Kortex Preset", "kortex"));
            selector->addFileExtension(CFileExtension("Kortex Preset", "kortex"));
            selector->run([this, isSave, collectAssets](CNewFileSelector* sel) {
                if (sel->getNumSelectedFiles() > 0) {
                    if (auto p = sel->getSelectedFile(0)) {
                        std::string path(p);
                        if (isSave) {
                            if (path.size() < 7 || path.substr(path.size() - 7) != ".kortex") path += ".kortex";
                            engine->saveKortexPreset(path, collectAssets);
                        } else {
                            engine->loadKortexPreset(path);
                            refreshCustomSkinBitmap();
                            rebuildControlsForPage();
                            invalid();
                        }
                    }
                }
            });
        }
    }

    void drawHexEmblem(CDrawContext* ctx, const CPoint& center, double rad, const CColor& stroke, const CColor& accent) {
        if (auto path = VSTGUI::owned(ctx->createGraphicsPath())) {
            for (int i = 0; i < 6; ++i) {
                double ang = (i * 60.0 - 30.0) * (kPi / 180.0);
                double px = center.x + std::cos(ang) * rad;
                double py = center.y + std::sin(ang) * rad;
                if (i == 0) path->beginSubpath(CPoint(px, py));
                else path->addLine(CPoint(px, py));
            }
            path->closeSubpath();
            ctx->setFrameColor(stroke);
            ctx->setLineWidth(1.4);
            ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
        }
        ctx->setFrameColor(accent);
        ctx->setLineWidth(1.1);
        for (int i = 0; i < 6; i += 2) {
            double a1 = (i * 60.0 - 30.0) * (kPi / 180.0);
            double a2 = ((i + 3) * 60.0 - 30.0) * (kPi / 180.0);
            ctx->drawLine(CPoint(center.x + std::cos(a1) * rad, center.y + std::sin(a1) * rad),
                          CPoint(center.x + std::cos(a2) * rad, center.y + std::sin(a2) * rad));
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
        if (id == kParamTune) { std::snprintf(buf, sizeof(buf), "%+.0f ct", (v - 0.5f) * 200.0f); return buf; }
        if (id == kParamTone) { std::snprintf(buf, sizeof(buf), "%+.0f%%", (v - 0.5f) * 200.0f); return buf; }
        if (id == kParamVelCurve) {
            if (std::abs(v - 0.5f) < 0.04f) return "Linear";
            std::snprintf(buf, sizeof(buf), v < 0.5f ? "Soft %.0f%%" : "Hard %.0f%%", std::abs(v - 0.5f) * 200.0f);
            return buf;
        }
        if (id == kParamMasterPan) {
            float p = (v - 0.5f) * 200.0f;
            if (std::abs(p) < 1.0f) return "C";
            std::snprintf(buf, sizeof(buf), p < 0 ? "%.0fL" : "%.0fR", std::abs(p));
            return buf;
        }
        if (id == kParamTightness) { std::snprintf(buf, sizeof(buf), "%.0f ms", v * 120.0f); return buf; }
        if (id == kParamRelease)   { std::snprintf(buf, sizeof(buf), "%.0f ms", (0.015f + v * v * 3.985f) * 1000.0f); return buf; }
        if (id == kParamGlideMs)   { std::snprintf(buf, sizeof(buf), "%.0f ms", 5.0f + v * 295.0f); return buf; }
        if (id == kParamEqLow || id == kParamEqMid || id == kParamEqAir) {
            std::snprintf(buf, sizeof(buf), "%+.1f dB", (v - 0.5f) * 18.0f); return buf;
        }
        std::snprintf(buf, sizeof(buf), "%.0f%%", v * 100.0f);
        return buf;
    }

    void drawSliderControl(CDrawContext* ctx, const ThemePalette& pal, const SliderControlDef& c, float val, bool hi) {
        if (c.kind == kKindHeroDial) {
            double cx = c.rect.left + c.rect.getWidth() * 0.5;
            double cy = c.rect.top + c.rect.getHeight() * 0.5 - 8.0;
            double r = std::min(c.rect.getWidth(), c.rect.getHeight()) * 0.36;

            int ticks = 48;
            for (int i = 0; i <= ticks; ++i) {
                double frac = static_cast<double>(i) / ticks;
                double ang = (135.0 + frac * 270.0) * (kPi / 180.0);
                double px = cx + std::cos(ang) * (r + 14.0);
                double py = cy + std::sin(ang) * (r + 14.0);
                ctx->setFillColor(frac <= val ? pal.accent : pal.muted);
                ctx->drawEllipse(CRect(px - 2.2, py - 2.2, px + 2.2, py + 2.2), kDrawFilled);
            }

            ctx->setFillColor(pal.handle);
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
            double r = std::min(16.0, c.rect.getHeight() * 0.28);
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
                ctx->drawEllipse(CRect(cx - 1.8, py - 1.8, cx + 1.8, py + 1.8), kDrawFilled);
            }
            double thumbY = botY - val * (botY - topY);
            drawPanel(ctx, CRect(cx - 12, thumbY - 7, cx + 12, thumbY + 7), 4.0, pal.handle, pal.ink, 1.5);

            ctx->setFont(fontSmall); ctx->setFontColor(pal.ink);
            ctx->drawString(UTF8String(c.label), CRect(c.rect.left - 8, c.rect.bottom - 26, c.rect.right + 8, c.rect.bottom - 12), kCenterText, true);
            ctx->setFontColor(pal.muted);
            ctx->drawString(UTF8String(formatVal(c.paramId, val)), CRect(c.rect.left - 8, c.rect.bottom - 12, c.rect.right + 8, c.rect.bottom + 2), kCenterText, true);
            return;
        }

        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(c.label), CRect(c.rect.left + 2, c.rect.top, c.rect.right - 56, c.rect.top + 14), kLeftText, true);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String(formatVal(c.paramId, val)), CRect(c.rect.right - 68, c.rect.top, c.rect.right - 2, c.rect.top + 14), kRightText, true);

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

    int hitTestKeyboardRect(const CPoint& p, const CRect& rect, int startNote, int endNote, int numWhite) const {
        if (!rect.pointInside(p)) return -1;
        double wWidth = rect.getWidth() / numWhite;
        double bWidth = wWidth * 0.60;
        double bHeight = rect.getHeight() * 0.58;

        int wIdx = 0;
        for (int n = startNote; n <= endNote; ++n) {
            if (!isBlackKey(n)) { ++wIdx; continue; }
            double cx = rect.left + wIdx * wWidth;
            if (CRect(cx - bWidth * 0.5, rect.top, cx + bWidth * 0.5, rect.top + bHeight).pointInside(p)) return n;
        }
        wIdx = 0;
        for (int n = startNote; n <= endNote; ++n) {
            if (isBlackKey(n)) continue;
            if (CRect(rect.left + wIdx * wWidth, rect.top, rect.left + (wIdx + 1) * wWidth, rect.bottom).pointInside(p)) return n;
            ++wIdx;
        }
        return -1;
    }

    EditController* controller = nullptr;
    SamplerEngine* engine = nullptr;
    std::function<void(double)> onZoomChange;
    SharedPointer<KortexDropTarget> dropTarget;
    SharedPointer<CBitmap> customSkinBitmap;
    std::string loadedSkinPath;

    SharedPointer<CFontDesc> fontTitle, fontHeader, fontBody, fontSmall;
    GlobalUserPrefs prefs{};
    int activeTheme = 0;
    bool paperTextureOn = true;
    int currentPage = 0;     // 0=MAIN, 1=MIX, 2=EDIT, 3=DESIGN
    int editSubTab = 0;      // 0=WAVE, 1=ENV+VEL, 2=FAKE+ARP
    int activeMicPreset = 1; // Classic
    int rrFilter = 0;        // 0=ALL, 1..3=RR1..3
    int selectedZoneIdx = -1;
    bool zeroCrossSnapOn = true;
    double waveZoom = 1.0;
    double waveScroll = 0.0;
    bool settingsOpen = false;
    double currentZoom = 1.0;

    std::vector<SliderControlDef> topControls, pageControls;
    std::vector<ActionBtnDef> topButtons, presetButtons, pageTabs, pageButtons;
    CRect keyboardRect, mapGridRect, editMiniKeyRect, waveRect, arpBarsRect, designPreviewRect, skinOpacityRect;

    SliderControlDef draggingCtl{};
    bool isDraggingCtl = false;
    bool isDraggingSkinOpacity = false;
    bool isDraggingArpBars = false;
    MapDragMode mapDragMode = kMapDragNone;
    int waveDragMarker = -1;
    int draggingDesignWidget = -1;
    CPoint designDragStartPos{};
    float designDragOrigDx = 0.0f, designDragOrigDy = 0.0f;

    double dragStartX = 0.0, dragStartY = 0.0;
    float dragStartVal = 0.0f;
    int mouseHeldNote = -1;
    std::string hoverText = "Creator Mode  |  Drag & Drop .WAV onto Mapping Grid or load .kortex presets";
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
