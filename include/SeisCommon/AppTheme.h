#pragma once
#include "imgui.h"
#include <filesystem>

// Application presentation service; contains no simulation state, GPU handles or solver parameters.
namespace AppUi {
// Series catalogue v3 uses stable keys; old numeric preferences are migrated on load.
enum class ThemeId { PaperSand, WarmIvory, ApricotGlow, RoseQuartz, SoftJade, ScientificLight, SilverMist,
    Graphite, GlacierBlue, Abyss, MatlabLight, RedYellowOrange, Count,
    CudaGreen=Graphite, OceanBlue=Abyss, MidnightViolet=Abyss, TealStudio=Abyss, ArcticLab=GlacierBlue, AmberLab=SoftJade };
enum class FunctionRole { Simulation, Source, Model, Acquisition, Display, Navigation, Warning, Danger };
struct ThemePalette {
    ImVec4 background, panel, raised, input, text, muted, accent, border;
    bool light = false;
};
// Return the selected application theme and its presentation colors.
ThemeId currentTheme();
// Return a palette without changing the current selection.
const ThemePalette& themePalette(ThemeId id);
// Return the current application's presentation palette.
const ThemePalette& palette();
// Read a validated saved preference and apply colors after creating ImGui/ImPlot contexts.
void initializeTheme();
// Apply a theme; optional persistence keeps regression checks from changing user preferences.
void setTheme(ThemeId id,bool persist=true);
// Draw a compact selector, retaining any disk-write error for an adjacent explanatory tooltip.
bool drawThemeSelector(const char* label,float width=200.0f);
// Draw the theme submenu for workspace menus.
void drawThemeMenu();
// Stable keys and bounded theme preference loading, also used by isolated regression fixtures.
const char* themeKey(ThemeId id);
const char* themeName(ThemeId id);
bool loadAppearancePreferences(const std::filesystem::path& path);
// Series glass material controls. Scientific plotting surfaces remain opaque.
int glassFinish();
int glassQuality();
float glassStrength();
bool glassMotion();
void setGlassAppearance(int finish,float strength,bool motion,int quality,bool persist=true);
void drawAppearanceControls();
// Lightweight rounded material for home cards/toolbars, independent of simulation data.
void drawMaterialSurface(ImDrawList* draw,ImVec2 at,ImVec2 size,float radius,bool hovered=false);
// Convert a semantic color to a draw-list color with an optional opacity multiplier.
ImU32 color(ImVec4 value,float opacity=1.0f);
// Return a stable functional accent, with a darker variant for readable light-theme labels.
ImVec4 functionColor(FunctionRole role);
// Tint local controls and tabs by purpose without modifying the saved theme or simulation state.
class FunctionStyleScope {
public:
    explicit FunctionStyleScope(FunctionRole role,bool prominent=false);
    ~FunctionStyleScope();
    FunctionStyleScope(const FunctionStyleScope&)=delete;
    FunctionStyleScope& operator=(const FunctionStyleScope&)=delete;
private:
    int colorCount=0;
    ThemeId themeOnEntry=ThemeId::WarmIvory;
};
// Preserve readable text over legacy dark simulation canvases while the selected theme is light.
class ThemePanelScope {
public:
    // Restore active theme colors locally inside an enclosing legacy contrast scope.
    ThemePanelScope();
    // Balance all local color overrides without changing the selected theme.
    ~ThemePanelScope();
    ThemePanelScope(const ThemePanelScope&)=delete;
    ThemePanelScope& operator=(const ThemePanelScope&)=delete;
};
class LegacyContrastScope {
public:
    // Scope only presentation colors; selected preference and simulation state remain application owned.
    explicit LegacyContrastScope(bool legacyCanvas);
    // Restore the active application colors after rendering the legacy route.
    ~LegacyContrastScope();
    LegacyContrastScope(const LegacyContrastScope&)=delete;
    LegacyContrastScope& operator=(const LegacyContrastScope&)=delete;
private:
    int colorCount=0;
    ThemeId themeOnEntry=ThemeId::WarmIvory;
};
} // namespace AppUi
