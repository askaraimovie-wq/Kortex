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
    CColor ink;        // Main border & text lines
    CColor muted;      // Secondary text
    CColor accent;     // Active highlight (gold/sepia/cyan/etc.)
    CColor handle;     // Fader / dial thumb
    CColor keyWhite;
    CColor keyBlack;
    bool lightPaper;
};

static inline const ThemePalette& getThemePalette(int idx) {
    static const ThemePalette kThemes[kNumThemes] = {
        // 0: Paper Sketch (Default) - Warm ivory sketch paper, charcoal ink, sepia-gold accent
        { "PAPER SKETCH",
          CColor(244, 238, 224, 255), CColor(238, 231, 215, 255), CColor(229, 220, 200, 255),
          CColor(42, 38, 34, 255),   CColor(115, 106, 94, 255),  CColor(178, 126, 48, 255),
          CColor(52, 47, 42, 255),   CColor(250, 246, 236, 255), CColor(58, 53, 47, 255), true },

        // 1: Abbey Obsidian - Luxury dark matte charcoal + warm gold
        { "ABBEY OBSIDIAN",
          CColor(22, 21, 19, 255),   CColor(32, 30, 27, 255),   CColor(42, 39, 35, 255),
          CColor(220, 186, 114, 255),CColor(148, 140, 126, 255), CColor(224, 188, 112, 255),
          CColor(245, 240, 230, 255),CColor(228, 222, 210, 255), CColor(30, 28, 26, 255), false },

        // 2: Blueprint Cyan - Architect navy + crisp cyan/ivory lines
        { "BLUEPRINT CYAN",
          CColor(18, 36, 56, 255),   CColor(24, 46, 70, 255),   CColor(32, 58, 86, 255),
          CColor(145, 215, 245, 255),CColor(118, 165, 195, 255), CColor(88, 208, 240, 255),
          CColor(230, 248, 255, 255),CColor(220, 238, 248, 255), CColor(16, 30, 46, 255), false },

        // 3: Dark Sketchbook - Matte black chalk & gold pencil lines
        { "DARK SKETCHBOOK",
          CColor(18, 18, 18, 255),   CColor(27, 27, 27, 255),   CColor(37, 37, 37, 255),
          CColor(225, 218, 202, 255),CColor(140, 136, 128, 255), CColor(214, 174, 92, 255),
          CColor(240, 235, 224, 255),CColor(220, 215, 205, 255), CColor(24, 24, 24, 255), false },

        // 4: Vintage Parchment - Aged antique manuscript + deep sepia ink
        { "VINTAGE PARCHMENT",
          CColor(232, 216, 186, 255),CColor(223, 205, 172, 255),CColor(212, 192, 156, 255),
          CColor(68, 46, 28, 255),   CColor(126, 98, 70, 255),  CColor(156, 86, 34, 255),
          CColor(62, 42, 26, 255),   CColor(242, 230, 206, 255), CColor(74, 52, 34, 255), true },

        // 5: Studio Slate - Cool graphite gray + sky blue
        { "STUDIO SLATE",
          CColor(34, 38, 44, 255),   CColor(44, 49, 57, 255),   CColor(56, 62, 72, 255),
          CColor(198, 210, 224, 255),CColor(136, 148, 164, 255), CColor(110, 185, 235, 255),
          CColor(235, 242, 248, 255),CColor(220, 226, 234, 255), CColor(26, 30, 36, 255), false },

        // 6: Midnight Neon - Pitch black + subtle emerald & amber
        { "MIDNIGHT NEON",
          CColor(12, 15, 16, 255),   CColor(20, 24, 27, 255),   CColor(28, 34, 38, 255),
          CColor(120, 215, 175, 255),CColor(110, 145, 138, 255), CColor(82, 214, 154, 255),
          CColor(225, 245, 235, 255),CColor(215, 228, 222, 255), CColor(15, 18, 20, 255), false },

        // 7: Nordic Frost - Clean light off-white + cool slate blue
        { "NORDIC FROST",
          CColor(238, 242, 246, 255),CColor(230, 235, 241, 255),CColor(220, 226, 234, 255),
          CColor(42, 54, 68, 255),   CColor(110, 124, 140, 255), CColor(48, 118, 196, 255),
          CColor(42, 54, 68, 255),   CColor(250, 252, 255, 255), CColor(46, 58, 72, 255), true },

        // 8: Forest Studio - Deep matte pine-olive + warm brass
        { "FOREST STUDIO",
          CColor(22, 30, 25, 255),   CColor(30, 40, 34, 255),   CColor(39, 52, 44, 255),
          CColor(196, 210, 190, 255),CColor(128, 145, 130, 255), CColor(208, 176, 96, 255),
          CColor(236, 240, 230, 255),CColor(220, 228, 218, 255), CColor(18, 25, 21, 255), false },

        // 9: Crimson Cinema - Dark velvet charcoal + ruby red & ivory
        { "CRIMSON CINEMA",
          CColor(26, 20, 22, 255),   CColor(36, 28, 30, 255),   CColor(48, 36, 39, 255),
          CColor(228, 196, 198, 255),CColor(154, 128, 132, 255), CColor(214, 78, 86, 255),
          CColor(245, 235, 236, 255),CColor(230, 222, 224, 255), CColor(22, 16, 18, 255), false }
    };
    if (idx < 0 || idx >= kNumThemes) return kThemes[0];
    return kThemes[idx];
}

struct GlobalUserPrefs {
    int defaultTheme = 0;       // 0 = Paper Sketch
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

    kActMicCOn = 160,
    kActMicTOn,
    kActMicAOn,
    kActMicOOn,
    kActEqOn,
    kActWidthOn,
    kActPunchOn,
    kActReverbOn,

    kActCloseSettings = 180,
    kActSetAsDefault,
    kActUseDefault,
    kActResetFactory,
    kActPaperTexture,
    kActModalEco,
    kActModalCubic,
    kActZoom50,
    kActZoom75,
    kActZoom100,
    kActZoom125,
    kActZoom150,
    kActZoom175,

    kActArt0 = 200,      // 200..205
    kActTheme0 = 300     // 300..309
};

class KortexDropTarget : public DropTargetAdapter {
public:
    using Callback = std::function<void(const std::vector<std::string>&)>;
    explicit KortexDropTarget(Callback cb) : callback(std::move(cb)) {}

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
    Callback callback;
};

class KortexProView : public CView {
public:
    KortexProView(const CRect& size, EditController* ctrl, SamplerEngine* eng,
                  std::function<void(double)> zoomCb)
        : CView(size), controller(ctrl), engine(eng), onZoomChange(std::move(zoomCb)) {
        fontTitle  = makeOwned<CFontDesc>("Segoe UI", 22, kBoldFace);
        fontHeader = makeOwned<CFontDesc>("Segoe UI", 12, kBoldFace);
        fontBody   = makeOwned<CFontDesc>("Segoe UI", 11, kNormalFace);
        fontSmall  = makeOwned<CFontDesc>("Segoe UI", 10, kNormalFace);

        prefs = loadGlobalUserPrefs();
        activeTheme = prefs.defaultTheme;
        paperTextureOn = prefs.paperTexture;

        dropTarget = makeOwned<KortexDropTarget>([this](const std::vector<std::string>& files) {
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
        std::snprintf(topStats, sizeof(topStats), "CPU %.1f%%   |   MEM %.1f MB   |   VOICES %d/%d",
                      engine->getCpuPercent(), engine->getRamMegabytes(),
                      engine->getActiveVoices(), engine->getMaxVoicesLimit());
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(topStats), CRect(34, 10, 315, 38), kLeftText, true);

        for (const auto& ctl : topControls) {
            drawSliderControl(ctx, pal, ctl, engine->getParameter(ctl.paramId), false);
        }
        for (const auto& btn : topButtons) {
            bool active = false;
            if (btn.id == kActEco) active = engine->getParameter(kParamEcoMode) > 0.5f;
            else if (btn.id == kActSettingsGear) active = settingsOpen;
            drawActionBtn(ctx, pal, btn.rect, btn.label, active);
        }

        // 3. Brand & Preset Header Bar (y: 46..82)
        drawPanel(ctx, CRect(10, 46, kBaseWidth - 10, 82), 5.0, pal.panel, pal.ink, 1.1);

        ctx->setFont(fontTitle);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String("KORTEX"), CRect(22, 48, 130, 80), kLeftText, true);

        char verBadge[32];
        std::snprintf(verBadge, sizeof(verBadge), "v%s", KORTEX_VERSION_STR);
        drawPanel(ctx, CRect(124, 54, 174, 74), 3.0, pal.panelAlt, pal.accent, 1.0);
        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.accent);
        ctx->drawString(UTF8String(verBadge), CRect(124, 54, 174, 74), kCenterText, true);

        ctx->setFont(fontSmall);
        ctx->setFontColor(pal.muted);
        ctx->drawString(UTF8String("NOISE MU6IX STUDIO"), CRect(184, 55, 330, 74), kLeftText, true);

        auto snap = engine->getZoneSnapshot();
        int zCount = snap ? static_cast<int>(snap->zones.size()) : 0;
        char presetLabel[128];
        if (zCount > 0) {
            std::snprintf(presetLabel, sizeof(presetLabel), "<  %s (%d zones)  >",
                          getArticulationName(engine->getActiveArticulation()), zCount);
        } else {
            std::snprintf(presetLabel, sizeof(presetLabel), "<  %s — Drop .WAV or Load Preset  >",
                          getArticulationName(engine->getActiveArticulation()));
        }
        drawPanel(ctx, CRect(340, 51, 860, 77), 4.0, pal.panelAlt, pal.ink, 1.0);
        ctx->setFont(fontBody);
        ctx->setFontColor(pal.ink);
        ctx->drawString(UTF8String(presetLabel), CRect(346, 51, 854, 77), kCenterText, true);

        for (const auto& btn : presetButtons) {
            drawActionBtn(ctx, pal, btn.rect, btn.label, false);
        }

        // 4. Centered 3-Page Switcher Tabs: MAIN | MIX | EDIT (y: 88..116)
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
            double delta = (draggingCtl.kind == kKindRotaryKnob)
                ? (dragStartY - p.y)
                : ((draggingCtl.rect.getHeight() > draggingCtl.rect.getWidth() * 1.4)
                    ? (dragStartY - p.y)
                    : (p.x - dragStartX));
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
        if (!foundDesc) for (const auto& b : pageButtons)  if (b.rect.pointInside
