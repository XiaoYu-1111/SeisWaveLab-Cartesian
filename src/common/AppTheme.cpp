#include "AppWidgets.h"
#include "AppTheme.h"
#include "ResourcePaths.h"
#include "implot.h"
#include <fstream>
#include <algorithm>
#include <cmath>

namespace AppUi {
namespace {
ThemeId selectedTheme=ThemeId::WarmIvory;
bool savedPreference=true;
int materialFinish=1,materialQuality=1;float materialStrength=.8f;bool materialMotion=true;
constexpr ThemePalette makePalette(ImVec4 background,ImVec4 panel,ImVec4 input,ImVec4 text,ImVec4 muted,ImVec4 accent,ImVec4 border,bool light) {
    return {background,panel,input,input,text,muted,accent,border,light};
}
constexpr const char* themeNames[]={"Light Sandpaper","Warm Ivory","Apricot Glow","Rose Quartz","Soft Jade","Scientific Light","Silver Mist","Graphite","Glacier Blue","Abyss","MATLAB Light","Red Yellow Orange"};
const ThemePalette palettes[]={
    makePalette({.945f,.925f,.880f,1},{.995f,.985f,.960f,1},{.920f,.905f,.865f,1},{.16f,.20f,.19f,1},{.32f,.37f,.33f,1},{.10f,.40f,.32f,1},{.68f,.70f,.63f,1},true),
    makePalette({.970f,.950f,.920f,1},{1,.990f,.970f,1},{.960f,.935f,.890f,1},{.22f,.18f,.15f,1},{.40f,.34f,.28f,1},{.64f,.31f,.12f,1},{.76f,.69f,.59f,1},true),
    makePalette({.985f,.925f,.860f,1},{1,.976f,.938f,1},{.980f,.930f,.860f,1},{.25f,.17f,.12f,1},{.44f,.33f,.25f,1},{.76f,.40f,.22f,1},{.83f,.68f,.54f,1},true),
    makePalette({.985f,.935f,.940f,1},{1,.983f,.983f,1},{1,.957f,.960f,1},{.26f,.13f,.17f,1},{.45f,.31f,.35f,1},{.66f,.24f,.38f,1},{.84f,.66f,.70f,1},true),
    makePalette({.940f,.970f,.940f,1},{.980f,.995f,.970f,1},{.870f,.930f,.870f,1},{.13f,.23f,.17f,1},{.29f,.40f,.32f,1},{.12f,.43f,.28f,1},{.65f,.76f,.67f,1},true),
    makePalette({.930f,.950f,.970f,1},{.990f,.995f,1,1},{.880f,.920f,.960f,1},{.12f,.18f,.24f,1},{.30f,.38f,.46f,1},{.035f,.36f,.64f,1},{.65f,.74f,.82f,1},true),
    makePalette({.900f,.910f,.920f,1},{.980f,.985f,.990f,1},{.930f,.945f,.950f,1},{.16f,.19f,.21f,1},{.34f,.39f,.42f,1},{.36f,.43f,.48f,1},{.66f,.70f,.73f,1},true),
    makePalette({.065f,.070f,.080f,1},{.105f,.115f,.130f,1},{.170f,.180f,.200f,1},{.93f,.94f,.96f,1},{.65f,.68f,.73f,1},{.72f,.77f,.84f,1},{.31f,.34f,.39f,1},false),
    makePalette({.890f,.945f,.985f,1},{.975f,.990f,1,1},{.960f,.980f,1,1},{.09f,.15f,.23f,1},{.28f,.36f,.45f,1},{.025f,.38f,.82f,1},{.61f,.73f,.85f,1},true),
    makePalette({.025f,.045f,.080f,1},{.055f,.095f,.150f,1},{.090f,.150f,.220f,1},{.91f,.95f,.99f,1},{.58f,.69f,.80f,1},{.28f,.77f,.94f,1},{.25f,.43f,.59f,1},false),
    makePalette({.940f,.940f,.940f,1},{.985f,.985f,.985f,1},{1,1,1,1},{.12f,.12f,.14f,1},{.36f,.37f,.39f,1},{0,.447f,.741f,1},{.69f,.70f,.72f,1},true),
    makePalette({1,.950f,.865f,1},{1,.990f,.965f,1},{1,.962f,.895f,1},{.28f,.15f,.10f,1},{.44f,.30f,.21f,1},{.76f,.10f,.08f,1},{.84f,.61f,.30f,1},true),
};
constexpr const char* themeKeys[]={"paper","ivory","apricot","rose","jade","scientific","mist","graphite","glacier","abyss","matlab","red-yellow-orange"};
constexpr int legacyThemes[]={7,9,7,5,9,9,4,0,8,1};
static_assert(sizeof(themeNames)/sizeof(*themeNames)==int(ThemeId::Count));
static_assert(sizeof(palettes)/sizeof(*palettes)==int(ThemeId::Count));
static_assert(sizeof(themeKeys)/sizeof(*themeKeys)==int(ThemeId::Count));

// Blend opaque semantic colors for consistent control states across light and dark palettes.
ImVec4 blend(ImVec4 a,ImVec4 b,float weight) {
    return {a.x+(b.x-a.x)*weight,a.y+(b.y-a.y)*weight,a.z+(b.z-a.z)*weight,1};
}

// Apply semantic colors while retaining the application's font sizes and spacing configuration.
void configureThemeStyle(ImGuiStyle& style) {
    const auto& p=palette();
    if(p.light) ImGui::StyleColorsLight(&style);else ImGui::StyleColorsDark(&style);
    style.WindowPadding = {12, 10};
    style.FramePadding = {8, 5};
    style.ItemSpacing = {8, 7};
    style.FrameRounding = 7;
    style.TabRounding = 8;
    style.GrabRounding = 7;
    style.ChildRounding = 12;
    style.PopupRounding = 16;
    style.WindowRounding = 14;
    style.FrameBorderSize = 0;
    style.WindowBorderSize=style.PopupBorderSize=1;
    style.DisabledAlpha = .65f;
    auto *c = style.Colors;
    c[ImGuiCol_Text] = p.text;
    c[ImGuiCol_TextDisabled] = p.muted;
    c[ImGuiCol_WindowBg] = p.panel;
    c[ImGuiCol_ChildBg] = p.panel;
    c[ImGuiCol_PopupBg] = p.panel;
    if(glassQuality()>0&&glassBackdropReady()) c[ImGuiCol_PopupBg].w=.08f;
    c[ImGuiCol_Border] = {p.border.x,p.border.y,p.border.z,p.light?.4f:.48f};
    c[ImGuiCol_FrameBg] = p.input;
    c[ImGuiCol_FrameBgHovered] = blend(p.input, p.accent, .2f);
    c[ImGuiCol_FrameBgActive] = blend(p.input, p.accent, .35f);
    c[ImGuiCol_Button] = p.input;
    c[ImGuiCol_ButtonHovered] = blend(p.input, p.accent, .13f);
    c[ImGuiCol_ButtonActive] = blend(p.input, p.accent, .26f);
    c[ImGuiCol_Header] = blend(p.panel, p.accent, .15f);
    c[ImGuiCol_HeaderHovered] = blend(p.panel, p.accent, .3f);
    c[ImGuiCol_HeaderActive] = blend(p.panel, p.accent, .45f);
    c[ImGuiCol_Tab] = blend(p.background,p.panel,.35f);
    c[ImGuiCol_TabSelected] = p.panel;
    c[ImGuiCol_TabHovered] = blend(p.panel, p.accent, .12f);
    c[ImGuiCol_TabDimmed] = p.panel;
    c[ImGuiCol_TabDimmedSelected] = p.input;
    c[ImGuiCol_TabSelectedOverline] = p.accent;
    c[ImGuiCol_TitleBg] = p.background;
    c[ImGuiCol_TitleBgActive] = p.input;
    c[ImGuiCol_MenuBarBg] = p.background;
    c[ImGuiCol_CheckMark] = p.accent;
    c[ImGuiCol_SliderGrab] = p.accent;
    c[ImGuiCol_SliderGrabActive] = blend(p.accent, p.text, .2f);
    c[ImGuiCol_PlotHistogram] = p.accent;
    c[ImGuiCol_Separator] = {p.border.x,p.border.y,p.border.z,.23f};
    c[ImGuiCol_DockingPreview] = {p.accent.x, p.accent.y, p.accent.z, .35f};
    c[ImGuiCol_DockingEmptyBg] = p.background;
    c[ImGuiCol_ScrollbarBg] = p.background;
    c[ImGuiCol_ScrollbarGrab] = p.border;
    c[ImGuiCol_TextSelectedBg] = {p.accent.x, p.accent.y, p.accent.z, .3f};
    if(selectedTheme==ThemeId::MatlabLight) {style.FrameRounding=style.TabRounding=3;c[ImGuiCol_PlotHistogram]={.85f,.325f,.098f,1};}
    if(selectedTheme==ThemeId::RedYellowOrange) {c[ImGuiCol_TabSelectedOverline]={1,.62f,.08f,1};c[ImGuiCol_SliderGrab]={.94f,.42f,.06f,1};}
}
// Apply the selected presentation style to the application and refresh ImPlot's automatic colors.
void applyTheme() {configureThemeStyle(ImGui::GetStyle());if(ImPlot::GetCurrentContext()) ImPlot::StyleColorsAuto();}
} // namespace

// Expose only presentation state; no simulation module owns this preference.
ThemeId currentTheme() {return selectedTheme;}
// Reject invalid persisted values before indexing the palette array.
const ThemePalette& themePalette(ThemeId id) {
    const int index=int(id);return palettes[index>=0&&index<int(ThemeId::Count)?index:0];
}
// Read the palette selected by the application toolbar.
const ThemePalette& palette() {return themePalette(selectedTheme);}
// Apply opacity consistently for both light and dark draw-list surfaces.
ImU32 color(ImVec4 value,float opacity) {value.w*=opacity;return ImGui::ColorConvertFloat4ToU32(value);}

// Keep functional colors consistent across themes while retaining readable luminance on each surface.
ImVec4 functionColor(FunctionRole role) {
    const bool light=palette().light;
    switch(role) {
    case FunctionRole::Simulation:return light?ImVec4(.20f,.46f,.23f,1):ImVec4(.40f,.78f,.43f,1);
    case FunctionRole::Model:return light?ImVec4(.24f,.39f,.64f,1):ImVec4(.42f,.63f,.93f,1);
    case FunctionRole::Display:return light?ImVec4(.12f,.46f,.45f,1):ImVec4(.25f,.76f,.73f,1);
    case FunctionRole::Acquisition:return light?ImVec4(.48f,.30f,.63f,1):ImVec4(.76f,.55f,.94f,1);
    case FunctionRole::Warning:return light?ImVec4(.66f,.42f,.12f,1):ImVec4(.95f,.70f,.28f,1);
    case FunctionRole::Danger:return light?ImVec4(.70f,.25f,.19f,1):ImVec4(.95f,.42f,.35f,1);
    default:return palette().accent;
    }
}

// Scope all purpose-dependent widget colors; labels retain the theme's high-contrast foreground.
FunctionStyleScope::FunctionStyleScope(FunctionRole role,bool prominent) {
    themeOnEntry=currentTheme();
    const auto& p=palette();const auto accent=functionColor(role);
    const auto push=[&](ImGuiCol slot,ImVec4 value){ImGui::PushStyleColor(slot,value);++colorCount;};
    (void)prominent;
    push(ImGuiCol_Button,blend(p.panel,accent,.19f));
    push(ImGuiCol_ButtonHovered,blend(p.panel,accent,.33f));
    push(ImGuiCol_ButtonActive,blend(p.panel,accent,.48f));
    push(ImGuiCol_Header,blend(p.panel,accent,.16f));
    push(ImGuiCol_HeaderHovered,blend(p.panel,accent,.29f));
    push(ImGuiCol_HeaderActive,blend(p.panel,accent,.42f));
    push(ImGuiCol_Border,blend(p.panel,accent,.28f));
}

// Return every pushed color even when a panel exits early or an operation throws.
FunctionStyleScope::~FunctionStyleScope() {
    ImGui::PopStyleColor(colorCount);
    if(currentTheme()!=themeOnEntry) applyTheme();
}

const char* themeKey(ThemeId id) {const int index=int(id);return themeKeys[index>=0&&index<int(ThemeId::Count)?index:1];}
const char* themeName(ThemeId id) {const int index=int(id);return themeNames[index>=0&&index<int(ThemeId::Count)?index:1];}
// Commit preferences only after validating the entire schema; numeric legacy indices never become new catalogue indices.
bool loadAppearancePreferences(const std::filesystem::path& path) {
    std::ifstream input(path);std::string signature;input>>signature;
    ThemeId theme=ThemeId::WarmIvory;int finish=1,quality=1;float strength=.8f;bool motion=true;
    if(signature=="SeisUiTheme1"||signature=="SeisUiTheme2") {
        int index=-1;if(!(input>>index)||index<0||index>=10) return false;
        theme=signature=="SeisUiTheme1"&&index==6?ThemeId::WarmIvory:ThemeId(legacyThemes[index]);
    } else if(signature=="SeisUiTheme3") {
        std::string key;int moving=-1;
        if(!(input>>key>>finish>>strength>>moving>>quality)||finish<0||finish>1||!std::isfinite(strength)||strength<0||strength>1||moving<0||moving>1||quality<0||quality>2) return false;
        int index=-1;for(int i=0;i<int(ThemeId::Count);++i) if(key==themeKeys[i]) index=i;
        if(index<0) return false;theme=ThemeId(index);motion=moving!=0;
    } else return false;
    selectedTheme=theme;materialFinish=finish;materialStrength=strength;materialMotion=motion;materialQuality=quality;applyTheme();return true;
}
// Use the series default when there is no valid saved selection.
void initializeTheme() {selectedTheme=ThemeId::WarmIvory;loadAppearancePreferences(getExecutableDirectory()/"ui_theme.ini");applyTheme();}
namespace {
void saveAppearance() {
    std::ofstream output(getExecutableDirectory()/"ui_theme.ini",std::ios::trunc);
    output<<"SeisUiTheme3 "<<themeKey(selectedTheme)<<' '<<materialFinish<<' '<<materialStrength<<' '<<materialMotion<<' '<<materialQuality<<'\n';
    output.flush();savedPreference=bool(output);
}
const char* toneName(int index) {return index<4?"Warm (4)":index<8?"Neutral (4)":index<10?"Cool (2)":"Application styles (2)";}
}
// Persist a small, versioned preference beside the executable, keeping generated files under outer out.
void setTheme(ThemeId id,bool persist) {
    if(int(id)<0||id>=ThemeId::Count) return;
    selectedTheme=id;applyTheme();
    if(persist) saveAppearance();
}
// Offer the same theme collection in the home screen and workspace display settings.
bool drawThemeSelector(const char* label,float width) {
    ImGui::SetNextItemWidth(width);
    bool changed=false;
    if(AppUi::Widgets::BeginCombo(label,themeName(currentTheme()),ImGuiComboFlags_HeightLarge)) {
        for(int index=0;index<int(ThemeId::Count);++index) {
            if(index==0||index==4||index==8||index==10) AppUi::Widgets::SeparatorText(toneName(index));
            ImGui::PushID(index);ImGui::ColorButton("##ThemeSwatch",palettes[index].accent,ImGuiColorEditFlags_NoTooltip,{12,12});ImGui::SameLine();
            if(AppUi::Widgets::Selectable(themeNames[index],currentTheme()==ThemeId(index))) {setTheme(ThemeId(index));changed=true;}
            if(currentTheme()==ThemeId(index)) ImGui::SetItemDefaultFocus();ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if(!savedPreference&&ImGui::IsItemHovered()) AppUi::Widgets::SetTooltip("Theme applied. Could not save ui_theme.ini beside the executable.");
    return changed;
}
// Reuse the selector choices in compact workspace menus.
void drawThemeMenu() {
    if(AppUi::Widgets::BeginMenu("Interface theme")) {
        for(int index=0;index<int(ThemeId::Count);++index) {
            if(index==0||index==4||index==8||index==10) AppUi::Widgets::SeparatorText(toneName(index));
            if(AppUi::Widgets::MenuItem(themeNames[index],nullptr,currentTheme()==ThemeId(index))) setTheme(ThemeId(index));
        }
        ImGui::Separator();drawAppearanceControls();
        ImGui::EndMenu();
    }
}
int glassFinish(){return materialFinish;}
int glassQuality(){return materialQuality;}
float glassStrength(){return materialStrength;}
bool glassMotion(){return materialMotion;}
void setGlassAppearance(int finish,float strength,bool motion,int quality,bool persist) {
    if(finish<0||finish>1||quality<0||quality>2||!std::isfinite(strength)) return;
    materialFinish=finish;materialStrength=std::clamp(strength,0.f,1.f);materialMotion=motion;materialQuality=quality;
    if(persist) saveAppearance();
}
void drawAppearanceControls() {
    AppUi::Widgets::SeparatorText("Glass material");
    int finish=materialFinish,quality=materialQuality;float strength=materialStrength;bool motion=materialMotion;
    bool changed=AppUi::Widgets::Combo("Material quality",&quality,"Opaque\0Economical glass\0Full glass\0");
    changed|=AppUi::Widgets::Combo("Finish",&finish,"Liquid / refractive\0Frosted / soft\0");
    changed|=AppUi::Widgets::SliderFloat("Effect strength",&strength,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    changed|=AppUi::Widgets::Checkbox("Toolbar hover highlight",&motion);
    if(changed) setGlassAppearance(finish,strength,motion,quality);
}
// Soft elevation, a restrained rim and local hover light reproduce the series material without changing plot values.
void drawMaterialSurface(ImDrawList* draw,ImVec2 at,ImVec2 size,float radius,bool hovered) {
    const auto& p=palette();const ImVec2 end(at.x+size.x,at.y+size.y);
    for(int i=6;i>0;--i) draw->AddRect({at.x-i*.5f,at.y+1-i*.15f},{end.x+i*.5f,end.y+1+i*.7f},IM_COL32(10,23,45,p.light?4:9),radius+i*.4f,0,1.5f);
    const auto base=materialQuality==0?p.panel:blend(p.background,p.panel,materialFinish?.78f:.60f);
    draw->AddRectFilled(at,end,color(base),radius);
    draw->AddRect(at,end,color(p.border,p.light?.38f:.55f),radius);
    draw->AddLine({at.x+radius,at.y+1.5f},{end.x-radius,at.y+1.5f},color(p.light?ImVec4(1,1,1,.9f):ImVec4(.75f,.92f,1,.25f)),1.2f);
    if(hovered&&materialMotion) draw->AddRectFilled(at,end,color(p.accent,.025f+.025f*materialStrength),radius);
}
// Legacy routes draw translucent panels over dark GL canvases; retain their text contrast locally.
ThemePanelScope::ThemePanelScope() {
    ImGuiStyle desired=ImGui::GetStyle();configureThemeStyle(desired);
    for(int i=0;i<ImGuiCol_COUNT;++i) ImGui::PushStyleColor(ImGuiCol(i),desired.Colors[i]);
}
// Restore the enclosing legacy canvas colors after drawing a modern themed tool window.
ThemePanelScope::~ThemePanelScope() {ImGui::PopStyleColor(ImGuiCol_COUNT);}

LegacyContrastScope::LegacyContrastScope(bool legacyCanvas) {
    themeOnEntry=currentTheme();
    if(!legacyCanvas||!palette().light) return;
    ImGuiStyle fallback=ImGui::GetStyle();ImGui::StyleColorsDark(&fallback);
    fallback.Colors[ImGuiCol_CheckMark]=palette().accent;
    fallback.Colors[ImGuiCol_SliderGrab]=palette().accent;
    for(int i=0;i<ImGuiCol_COUNT;++i) ImGui::PushStyleColor(ImGuiCol(i),fallback.Colors[i]);
    colorCount=ImGuiCol_COUNT;
}
// Restore the outer application theme without changing its persisted selection.
LegacyContrastScope::~LegacyContrastScope() {
    if(colorCount) ImGui::PopStyleColor(colorCount);
    if(currentTheme()!=themeOnEntry) applyTheme();
}
} // namespace AppUi
