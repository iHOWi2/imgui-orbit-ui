// Orbit UI: a compact touch menu for Dear ImGui.
//
// Collapsed, the menu is one round button (the hub). A tap lets the pages out as round tabs that fly around it
// like drops; a tap on a tab grows the settings panel out of that tab and lines the others up along its side,
// so changing the page takes one tap. Drag the hub or the panel title to move the menu, drag the panel corner
// to resize it, tap the hub to put everything away.
// Everything is drawn with ImDrawList and read from ImGuiIO, so the only dependency is imgui.h.
//
// Minimal use:
//     static void General() { ui::Toggle("Enabled", &enabled); ui::Slider("Speed", &speed, 0, 100); }
//     static const ui::Page pages[] = { { "General", ui::Glyph_Home, General }, { "Style", ui::Glyph_Drop, ui::StyleEditor } };
//     ui::Menu(pages, 2);          // every frame, between ImGui::NewFrame() and ImGui::Render()
#pragma once
#include "imgui.h"

namespace ui
{
    // ---- setup ------------------------------------------------------------------------------------------------

    struct Fonts
    {
        const void* body = nullptr;         // TTF used for text. Null falls back to the built-in ImGui font.
        int bodySize = 0;
        const void* title = nullptr;        // TTF used for page titles. Null falls back to body.
        int titleSize = 0;
        const ImWchar* ranges = nullptr;    // glyph ranges, null = Basic Latin + Latin-1
    };

    // Call once after ImGui::CreateContext(). The font data must stay alive as long as the context.
    void Init(const Fonts& fonts);

    // The fonts are baked for the current UI size. Before ImGui::NewFrame():
    //     if (ui::FontsDirty()) { io.Fonts->Clear(); /* your own fonts */ ui::AddFonts(); io.Fonts->Build(); /* recreate the font texture */ }
    bool FontsDirty();
    void AddFonts();

    // ---- style ------------------------------------------------------------------------------------------------

    struct Style
    {
        int theme = 0;                                      // 0 black, 1 white
        int accent = 1;                                     // 0 monochrome (follows the text colour), 1..7 preset, -1 custom
        ImVec4 custom = ImVec4(0.84f, 0.10f, 0.13f, 1.0f);  // accent colour used when accent == -1
        float scale = 1.0f;                                 // size of everything, 0.8 .. 1.3
        float rounding = 18.0f;                             // panel corner radius, in UI units
    };
    Style& GetStyle();
    void StyleEditor();                     // ready-made palette (theme, accent, size, rounding) for a page

    // ---- menu -------------------------------------------------------------------------------------------------

    struct Page
    {
        const char* title;
        const char* icon;                   // 7 rows of 7 characters, '#' is a dot. Null shows the first letter of the title.
        void (*draw)();                     // calls widgets; only runs while the page is shown
    };

    // A few ready icons for Page::icon.
    extern const char* const Glyph_Home;
    extern const char* const Glyph_Sliders;
    extern const char* const Glyph_Eye;
    extern const char* const Glyph_User;
    extern const char* const Glyph_Drop;
    extern const char* const Glyph_Info;
    extern const char* const Glyph_Gear;
    extern const char* const Glyph_Star;

    enum View
    {
        View_Closed,                        // only the hub
        View_Orbit,                         // the tabs around the hub
        View_Panel                          // the panel of one page, the tabs along its side
    };

    void Menu(const Page* pages, int count);    // draws and handles the whole menu, up to 8 pages
    View GetView();
    void SetView(View view);
    int GetPage();
    void SetPage(int index);
    void ResetLayout();                     // default position and size
    bool WantsInput();                      // true while the current touch belongs to the menu
    void Toast(const char* text);           // short message at the bottom of the panel

    // ---- widgets (inside Page::draw) --------------------------------------------------------------------------
    // Labels work like in ImGui: text after "##" is not shown but makes the id unique.

    enum ButtonStyle { Button_Default, Button_Accent, Button_Outline };
    enum Icon { Icon_Plus, Icon_Minus, Icon_Check, Icon_Close, Icon_Reset, Icon_Shift, Icon_Erase };

    void Header(const char* text);                          // small group title
    void Text(const char* text);                            // wrapped paragraph
    void Value(const char* label, const char* value);       // read-only row
    void Progress(const char* label, float fraction);
    void Separator();
    void Space(float units);
    void Columns(int count);                                // the next `count` widgets share one row

    bool Toggle(const char* label, bool* v);
    bool Checkbox(const char* label, bool* v);
    bool Radio(const char* label, int* v, int value);
    bool Slider(const char* label, float* v, float lo, float hi, const char* fmt = "%.0f");
    bool SliderInt(const char* label, int* v, int lo, int hi, const char* fmt = "%d");
    bool Range(const char* label, float* from, float* to, float lo, float hi, const char* fmt = "%.0f");
    bool Stepper(const char* label, int* v, int lo, int hi, int step = 1);
    bool Segmented(const char* label, int* index, const char* const* items, int count);
    bool Dropdown(const char* label, int* index, const char* const* items, int count);
    bool Chips(const char* label, unsigned* mask, const char* const* items, int count);     // multi-select, bit per item
    bool Swatches(const char* label, int* index, const ImU32* colors, int count);
    bool Color(const char* label, float rgba[4], bool alpha = true);
    bool Input(const char* label, char* buf, int bufSize);  // opens the built-in keyboard
    bool Button(const char* label, ButtonStyle style = Button_Default);
    bool IconButton(const char* id, Icon icon, ButtonStyle style = Button_Default);
    bool HoldButton(const char* label, float seconds = 0.8f);   // fires after being held
    bool BeginFold(const char* label, bool openByDefault = false);  // collapsible group; call EndFold() if it returns true
    void EndFold();
}
