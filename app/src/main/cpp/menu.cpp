// Demo menu: six pages that together use every widget. Replace the page functions with your own.
#include "menu.h"
#include "ui/ui.h"
#include <math.h>
#include <stdio.h>

namespace
{
    struct State
    {
        // General
        bool enabled = true, notify = true, startSmall = false, remember = true;
        int mode = 1, profile = 0, slot = 3, side = 0;
        // Tuning
        float strength = 65, smoothing = 4.5f, distFrom = 40, distTo = 260, curve = 0.35f;
        int samples = 8;
        bool adaptive = true;
        // Visuals
        bool outline = true, glow = false;
        float outlineColor[4] = { 0.24f, 0.52f, 0.98f, 1.0f }, fillColor[4] = { 0.95f, 0.27f, 0.27f, 0.45f };
        unsigned layers = 0x0B;
        int textSize = 1;
        // Profiles
        char name[24] = "Default";
        int counter = 0;
        // Style
        int backdrop = 0;
    };
    State s;

    ImTextureID bgTex = 0;
    int bgW = 0, bgH = 0;

    void General()
    {
        static const char* const modes[] = { "Off", "Auto", "Manual" };
        static const char* const profiles[] = { "Default", "Balanced", "Performance", "Custom" };
        ui::Header("Main");
        ui::Toggle("Enabled", &s.enabled);
        ui::Toggle("Notifications", &s.notify);
        ui::Segmented("Mode", &s.mode, modes, 3);
        ui::Dropdown("Profile", &s.profile, profiles, 4);
        ui::Stepper("Slot", &s.slot, 1, 9);
        ui::Header("Startup");
        ui::Checkbox("Start collapsed", &s.startSmall);
        ui::Checkbox("Remember position", &s.remember);
        ui::Header("Menu side");
        ui::Radio("Right hand", &s.side, 0);
        ui::Radio("Left hand", &s.side, 1);
    }

    void Tuning()
    {
        ui::Slider("Strength", &s.strength, 0, 100, "%.0f%%");
        ui::Slider("Smoothing", &s.smoothing, 1, 10, "%.1f");
        ui::SliderInt("Samples", &s.samples, 1, 16);
        ui::Range("Distance", &s.distFrom, &s.distTo, 0, 400, "%.0f m");
        ui::Progress("Load", 0.5f + 0.4f * sinf((float)ImGui::GetTime() * 0.7f));
        if (ui::BeginFold("Advanced"))
        {
            ui::Slider("Curve", &s.curve, 0, 1, "%.2f");
            ui::Toggle("Adaptive", &s.adaptive);
            ui::EndFold();
        }
    }

    void Visuals()
    {
        static const char* const layers[] = { "Names", "Health", "Distance", "Icons", "Lines", "Boxes" };
        static const char* const sizes[] = { "Small", "Medium", "Large" };
        ui::Toggle("Outline", &s.outline);
        ui::Color("Outline colour", s.outlineColor, false);
        ui::Toggle("Glow", &s.glow);
        ui::Color("Fill colour", s.fillColor);
        ui::Chips("Layers", &s.layers, layers, 6);
        ui::Dropdown("Text size", &s.textSize, sizes, 3);
    }

    void Profiles()
    {
        ui::Input("Name", s.name, sizeof(s.name));
        ui::Columns(2);
        if (ui::Button("Save", ui::Button_Accent))
            ui::Toast("Profile saved");
        if (ui::Button("Load"))
            ui::Toast("Profile loaded");
        if (ui::Button("Export to clipboard", ui::Button_Outline))
            ui::Toast("Copied");
        if (ui::HoldButton("Hold to reset"))
        {
            s = State();
            ui::Toast("Settings reset");
        }
        ui::Header("Quick actions");
        ui::Columns(4);
        if (ui::IconButton("add", ui::Icon_Plus))
            s.counter++;
        if (ui::IconButton("remove", ui::Icon_Minus))
            s.counter--;
        if (ui::IconButton("apply", ui::Icon_Check, ui::Button_Accent))
            ui::Toast("Applied");
        if (ui::IconButton("clear", ui::Icon_Reset, ui::Button_Outline))
            s.counter = 0;
        char text[16];
        snprintf(text, sizeof(text), "%d", s.counter);
        ui::Value("Counter", text);
    }

    void StylePage()
    {
        static const char* const backdrops[] = { "Picture", "Dark", "Light" };
        ui::StyleEditor();
        ui::Segmented("Backdrop", &s.backdrop, backdrops, 3);
        if (ui::Button("Reset position and size", ui::Button_Outline))
            ui::ResetLayout();
    }

    void About()
    {
        ui::Text("Tap the round button to let the tabs out, tap a tab to open its page. Drag the button or the "
                 "page title to move the menu, drag the corner to resize it.");
        ui::Separator();
        char text[32];
        ui::Value("Dear ImGui", IMGUI_VERSION);
        snprintf(text, sizeof(text), "%.1f ms", 1000.0f / (ImGui::GetIO().Framerate > 1 ? ImGui::GetIO().Framerate : 60.0f));
        ui::Value("Frame", text);
        snprintf(text, sizeof(text), "%.0f x %.0f", ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
        ui::Value("Screen", text);
    }

    // Fills the screen behind the menu: the picture (cropped to cover) or a flat colour.
    void DrawBackdrop()
    {
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        if (s.backdrop == 0 && bgTex && bgW > 0 && bgH > 0)
        {
            const float screen = size.x / size.y, pic = (float)bgW / (float)bgH;
            ImVec2 uv0(0, 0), uv1(1, 1);
            if (pic > screen)
            {
                uv0.x = 0.5f - 0.5f * screen / pic;
                uv1.x = 0.5f + 0.5f * screen / pic;
            }
            else
            {
                uv0.y = 0.5f - 0.5f * pic / screen;
                uv1.y = 0.5f + 0.5f * pic / screen;
            }
            dl->AddImage(bgTex, ImVec2(0, 0), size, uv0, uv1);
        }
        else
            dl->AddRectFilled(ImVec2(0, 0), size, s.backdrop == 2 ? IM_COL32(226, 227, 232, 255) : IM_COL32(22, 23, 28, 255));
    }
}

void Menu::SetBackground(ImTextureID tex, int width, int height)
{
    bgTex = tex;
    bgW = width;
    bgH = height;
}

void Menu::Draw()
{
    static const ui::Page pages[] = {
        { "General", ui::Glyph_Home, General }, { "Tuning", ui::Glyph_Sliders, Tuning }, { "Visuals", ui::Glyph_Eye, Visuals },
        { "Profiles", ui::Glyph_User, Profiles }, { "Style", ui::Glyph_Drop, StylePage }, { "About", ui::Glyph_Info, About },
    };
    DrawBackdrop();
    ui::Menu(pages, IM_ARRAYSIZE(pages));
}
