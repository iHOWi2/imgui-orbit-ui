// Orbit UI core: setup, theme, touch routing, the hub with its tabs, the panel and their animations.
#include "ui_internal.h"

namespace ui
{
Ctx g;

const ImVec4 kAccent[kAccentCount] = {
    ImVec4(1.00f, 1.00f, 1.00f, 1), ImVec4(0.84f, 0.10f, 0.13f, 1), ImVec4(0.98f, 0.55f, 0.14f, 1), ImVec4(1.00f, 0.78f, 0.05f, 1),
    ImVec4(0.16f, 0.78f, 0.42f, 1), ImVec4(0.05f, 0.72f, 0.84f, 1), ImVec4(0.24f, 0.52f, 0.98f, 1), ImVec4(0.55f, 0.38f, 0.98f, 1),
};

const char* const Glyph_Home    = "...#... ..###.. .#####. ####### .##.##. .##.##. .##.##.";
const char* const Glyph_Sliders = ".#...#. .#...#. ###..#. .#...#. .#..### .#...#. .#...#.";
const char* const Glyph_Eye     = "....... ..###.. .#...#. #..#..# .#...#. ..###.. .......";
const char* const Glyph_User    = "..###.. ..###.. ..###.. ....... .#####. ####### #######";
const char* const Glyph_Drop    = "...#... ...#... ..###.. .#####. .#####. .#####. ..###..";
const char* const Glyph_Info    = "...#... ....... ..##... ...#... ...#... ...#... ..###..";
const char* const Glyph_Gear    = "...#... .#.#.#. ..###.. ###.### ..###.. .#.#.#. ...#...";
const char* const Glyph_Star    = "...#... ...#... ####### .#####. ..###.. .##.##. .#...#.";
static const ImVec4 kBg[2] = { ImVec4(0.047f, 0.047f, 0.055f, 1), ImVec4(0.985f, 0.985f, 0.990f, 1) };
static const ImVec4 kFg[2] = { ImVec4(0.960f, 0.960f, 0.970f, 1), ImVec4(0.055f, 0.055f, 0.070f, 1) };
static const float kFontUnits[F_Count] = { 10.5f, 13.5f, 20.0f };

// ---------------------------------------------------------------------------------------------------------------------
// maths, colour, per-widget state

void Spring::step(float to, float dt, float k, float z)
{
    const float c = 2.0f * sqrtf(k) * z;
    const int n = (int)(dt * 120.0f) + 1;       // small fixed steps keep it stable at a low frame rate
    const float h = dt / n;
    for (int i = 0; i < n; i++)
    {
        v += (k * (to - x) - c * v) * h;
        x += v * h;
    }
    if (fabsf(to - x) < 0.02f && fabsf(v) < 0.5f)
        snap(to);
}

float Ease(float t)
{
    t = 1.0f - Clamp01(t);
    return 1.0f - t * t * t;
}

float Approach(float v, float to, float speed)
{
    v += (to - v) * (1.0f - expf(-speed * g.dt));
    return fabsf(to - v) < 0.002f ? to : v;
}

ImVec4 Lerp4(const ImVec4& a, const ImVec4& b, float t)
{
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}

ImU32 ToU32(const ImVec4& c, float alpha)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * Clamp01(alpha)));
}

ImU32 LerpCol(ImU32 a, ImU32 b, float t)
{
    t = Clamp01(t);
    ImU32 out = 0;
    for (int s = 0; s < 32; s += 8)
    {
        const float ca = (float)((a >> s) & 255), cb = (float)((b >> s) & 255);
        out |= (ImU32)(ca + (cb - ca) * t + 0.5f) << s;
    }
    return out;
}

ImU32 Fade(ImU32 c, float alpha)
{
    const ImU32 a = (ImU32)((float)(c >> 24) * Clamp01(alpha) + 0.5f);
    return (c & 0x00FFFFFFu) | (a << 24);
}

ImU32 Ink(float a) { return ToU32(g.fg, a * g.alpha); }
ImU32 Paper(float a) { return ToU32(g.bg, a * g.alpha); }
ImU32 Acc(float a) { return ToU32(g.accent, a * g.alpha); }
ImU32 OnAcc(float a) { return ToU32(g.onAccent, a * g.alpha); }

float& Vars::at(ImGuiID id, float init)
{
    if (id == 0)
        id = 1;
    unsigned i = (id * 2654435761u) >> 20;      // 12 bits = N slots
    for (int n = 0; n < N; n++, i = (i + 1) & (N - 1))
    {
        if (key[i] == id)
            return val[i];
        if (key[i] == 0)
        {
            key[i] = id;
            val[i] = init;
            return val[i];
        }
    }
    return val[i];                              // table full: share a slot rather than fail
}

ImGuiID Hash(const char* s, ImGuiID seed)
{
    ImGuiID h = seed ^ 2166136261u;             // FNV-1a
    for (; *s; s++)
        h = (h ^ (unsigned char)*s) * 16777619u;
    return h;
}

const char* LabelEnd(const char* label)
{
    const char* p = strstr(label, "##");
    return p ? p : label + strlen(label);
}

float& Var(ImGuiID id, float init) { return g.vars.at(id, init); }

float Anim(ImGuiID id, float target, float speed)
{
    float& v = Var(id, target);
    v = Approach(v, target, speed);
    return v;
}

float Bounce(ImGuiID id, float target)
{
    float& x = Var(id, target);
    float& v = Var(id ^ 0x5bd1e995u, 0.0f);
    Spring s;
    s.x = x;
    s.v = v;
    s.step(target, g.dt, 420.0f, 0.62f);
    if (fabsf(target - s.x) < 0.002f && fabsf(s.v) < 0.02f)
        s.snap(target);
    x = s.x;
    v = s.v;
    return x;
}

// ---------------------------------------------------------------------------------------------------------------------
// drawing

void Fill(const Rect& r, ImU32 col, float rounding, ImDrawFlags flags)
{
    if ((col >> 24) != 0 && r.w() > 0 && r.h() > 0)
        g.dl->AddRectFilled(r.a, r.b, col, Min(rounding, Min(r.w(), r.h()) * 0.5f), flags);
}

void Stroke(const Rect& r, ImU32 col, float rounding, float thickness)
{
    if ((col >> 24) != 0 && r.w() > 0 && r.h() > 0)
        g.dl->AddRect(r.a, r.b, col, Min(rounding, Min(r.w(), r.h()) * 0.5f), 0, thickness);
}

ImVec2 TextSize(int font, const char* s, const char* end)
{
    return g.font[font]->CalcTextSizeA(g.fontPx[font], FLT_MAX, 0.0f, s, end);
}

void Print(int font, ImVec2 pos, ImU32 col, const char* s, const char* end)
{
    if ((col >> 24) != 0)
        g.dl->AddText(g.font[font], g.fontPx[font], ImVec2(floorf(pos.x + 0.5f), floorf(pos.y + 0.5f)), col, s, end);
}

void DrawIcon(Icon icon, ImVec2 c, float s, ImU32 col, float th)
{
    ImDrawList* dl = g.dl;
    if ((col >> 24) == 0)
        return;
    switch (icon)
    {
    case Icon_Plus:
        dl->AddLine(ImVec2(c.x, c.y - s), ImVec2(c.x, c.y + s), col, th);
        dl->AddLine(ImVec2(c.x - s, c.y), ImVec2(c.x + s, c.y), col, th);
        break;
    case Icon_Minus:
        dl->AddLine(ImVec2(c.x - s, c.y), ImVec2(c.x + s, c.y), col, th);
        break;
    case Icon_Close:
        dl->AddLine(ImVec2(c.x - s * 0.8f, c.y - s * 0.8f), ImVec2(c.x + s * 0.8f, c.y + s * 0.8f), col, th);
        dl->AddLine(ImVec2(c.x - s * 0.8f, c.y + s * 0.8f), ImVec2(c.x + s * 0.8f, c.y - s * 0.8f), col, th);
        break;
    case Icon_Check:
    {
        const ImVec2 p[3] = { ImVec2(c.x - s, c.y + s * 0.05f), ImVec2(c.x - s * 0.3f, c.y + s * 0.7f), ImVec2(c.x + s, c.y - s * 0.65f) };
        dl->AddPolyline(p, 3, col, 0, th);
        break;
    }
    case Icon_Reset:
    {
        const float r = s * 0.9f, a1 = 1.4f * kPi, h = s * 0.55f;
        dl->PathArcTo(c, r, -0.15f * kPi, a1);
        dl->PathStroke(col, 0, th);
        const ImVec2 n(cosf(a1), sinf(a1)), t(-n.y, n.x), e(c.x + n.x * r, c.y + n.y * r);
        dl->AddLine(e, ImVec2(e.x - t.x * h + n.x * h * 0.8f, e.y - t.y * h + n.y * h * 0.8f), col, th);
        dl->AddLine(e, ImVec2(e.x - t.x * h - n.x * h * 0.8f, e.y - t.y * h - n.y * h * 0.8f), col, th);
        break;
    }
    case Icon_Shift:
    {
        const ImVec2 p[3] = { ImVec2(c.x - s * 0.8f, c.y), ImVec2(c.x, c.y - s * 0.8f), ImVec2(c.x + s * 0.8f, c.y) };
        dl->AddPolyline(p, 3, col, 0, th);
        dl->AddLine(ImVec2(c.x, c.y - s * 0.8f), ImVec2(c.x, c.y + s * 0.85f), col, th);
        break;
    }
    case Icon_Erase:
    {
        const ImVec2 p[3] = { ImVec2(c.x - s * 0.3f, c.y - s * 0.65f), ImVec2(c.x - s, c.y), ImVec2(c.x - s * 0.3f, c.y + s * 0.65f) };
        dl->AddPolyline(p, 3, col, 0, th);
        dl->AddLine(ImVec2(c.x - s, c.y), ImVec2(c.x + s, c.y), col, th);
        break;
    }
    }
}

void PushClip(Rect r)
{
    IM_ASSERT(g.clipN < IM_ARRAYSIZE(g.clips));
    if (g.clipN > 0)
        r = r.clip(g.clips[g.clipN - 1]);
    g.clips[g.clipN++] = r;
    g.clip = r;
    g.dl->PushClipRect(r.a, r.b, false);
}

void PopClip()
{
    g.dl->PopClipRect();
    g.clipN--;
    g.clip = g.clipN > 0 ? g.clips[g.clipN - 1] : Rect(-1e6f, -1e6f, 1e6f, 1e6f);
}

// ---------------------------------------------------------------------------------------------------------------------
// touch

// A tap is a touch that started and ended on the same rectangle without turning into a drag.
static bool InTouch(const Rect& r, int owner)
{
    return g.interactive && g.owner == owner && !g.moved && r.has(g.press) && (owner != Own_Content || g.clip.has(g.press));
}

bool Tapped(const Rect& r, int owner) { return g.released && InTouch(r, owner) && r.has(g.mouse); }
bool Held(const Rect& r, int owner) { return g.down && InTouch(r, owner); }

// ---------------------------------------------------------------------------------------------------------------------
// setup

static float Unit(ImVec2 screen)
{
    float base = screen.y > 0 ? screen.y : 1080.0f;
    if (screen.x > 0)
        base = Min(base, screen.x * 0.6f);    // only matters on a narrow window
    return base / 400.0f * Clamp(g.style.scale, 0.6f, 1.6f);
}

void Init(const Fonts& fonts)
{
    g.fonts = fonts;
    g.fontsDirty = true;
    for (int i = 0; i < F_Count; i++)
        g.font[i] = nullptr;
}

bool FontsDirty() { return g.fontsDirty; }

void AddFonts()
{
    ImGuiIO& io = ImGui::GetIO();
    g.fontU = Unit(io.DisplaySize);
    for (int i = 0; i < F_Count; i++)
    {
        const bool title = i == F_Title && g.fonts.title && g.fonts.titleSize > 0;
        const void* data = title ? g.fonts.title : g.fonts.body;
        const int size = title ? g.fonts.titleSize : g.fonts.bodySize;
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        cfg.SizePixels = Max(8.0f, floorf(kFontUnits[i] * g.fontU + 0.5f));
        if (data && size > 0)
            g.font[i] = io.Fonts->AddFontFromMemoryTTF((void*)data, size, cfg.SizePixels, &cfg, g.fonts.ranges);
        else
            g.font[i] = io.Fonts->AddFontDefault(&cfg);
    }
    g.fontsDirty = false;
}

Style& GetStyle() { return g.style; }

static void UpdateTheme()
{
    const Style& s = g.style;
    const int th = s.theme == 1 ? 1 : 0;
    ImVec4 acc = s.accent == 0 ? kFg[th] : s.accent > 0 ? kAccent[Min(s.accent, kAccentCount - 1)] : s.custom;
    acc.w = 1.0f;
    const float lum = 0.299f * acc.x + 0.587f * acc.y + 0.114f * acc.z;
    const ImVec4 on = lum > 0.62f ? ImVec4(0.05f, 0.05f, 0.06f, 1) : ImVec4(1, 1, 1, 1);
    const float k = g.themeSet ? 1.0f - expf(-10.0f * g.dt) : 1.0f;      // colours cross-fade when the theme changes
    g.bg = Lerp4(g.bg, kBg[th], k);
    g.fg = Lerp4(g.fg, kFg[th], k);
    g.accent = Lerp4(g.accent, acc, k);
    g.onAccent = Lerp4(g.onAccent, on, k);
    g.themeSet = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// geometry

static ImVec2 Hub() { return ImVec2(g.hx.x, g.hy.x); }
static float OrbitR() { return Clamp(60.0f + 6.0f * g.count, 84.0f, 108.0f) * g.u; }
static float RailStep() { return Min(44 * g.u, (g.size.y - (2 * kHub + 10) * g.u) / g.count); }
static float RailR() { return Max(4 * g.u, Min(19 * g.u, RailStep() * 0.5f - 2 * g.u)); }

static void PickSides()
{
    g.sx = g.home.x < g.screen.x * 0.5f ? 1 : -1;
    g.sy = g.home.y < g.screen.y * 0.5f ? 1 : -1;
}

// The panel hangs off the hub: the hub sits at the panel corner that points at the nearest screen corner.
static Rect PanelAt(ImVec2 hub)
{
    const float u = g.u;
    const float x = g.sx > 0 ? hub.x + (kHub + kGap) * u : hub.x - (kHub + kGap) * u - g.size.x;
    const float y = g.sy > 0 ? hub.y - kHub * u : hub.y + kHub * u - g.size.y;
    return Rect(x, y, x + g.size.x, y + g.size.y);
}

// Where tab k rests in a view, as an offset from the hub: on a circle around it, or in a column along the panel.
static ImVec2 Slot(int k, int view)
{
    const float u = g.u;
    if (view == View_Orbit)
    {
        const float a = -0.5f * kPi + 2 * kPi * k / g.count, r = OrbitR();
        return ImVec2(cosf(a) * r, sinf(a) * r);
    }
    if (view == View_Panel)
    {
        const int i = g.sy > 0 ? k : g.count - 1 - k;      // pages always read top to bottom
        return ImVec2(g.sx * (kHub * u - RailR()), g.sy * ((kHub + 6) * u + RailStep() * (i + 0.5f)));
    }
    return ImVec2(0, 0);
}

static ImVec2 TabPos(int k)
{
    const Bubble& b = g.bub[k];
    const float lag = (0.55f + 0.15f * (k % 4)) * (b.view == View_Panel ? 0.4f : 1.0f);
    return ImVec2(g.hx.x + b.x.x + g.sway.x * lag, g.hy.x + b.y.x + g.sway.y * lag);
}

// Name of a tab, shown while the tabs are around the hub. It hangs under the tab; the tabs at the very top carry it
// above, away from the strand. With tag == 0 the rectangle is hidden inside the tab.
static Rect TagRect(int k, ImVec2 c)
{
    const Bubble& b = g.bub[k];
    const float u = g.u, w = TextSize(F_Small, g.list[k].title).x * 0.5f + 8 * u, hw = b.r * 0.4f + (w - b.r * 0.4f) * b.tag;
    const float in = b.r * 0.55f, out = b.r * 0.9f + 17 * u * b.tag;
    if (Slot(k, View_Orbit).y < -0.7f * OrbitR())
        return Rect(c.x - hw, c.y - out, c.x + hw, c.y - in);
    return Rect(c.x - hw, c.y + in, c.x + hw, c.y + out);
}

static void ClampSize()
{
    const float u = g.u, m = 6 * u, rail = (2 * kHub + kGap) * u;
    const float maxW = Max(140 * u, g.screen.x * 0.72f - rail), maxH = Max(120 * u, g.screen.y - 2 * m);
    g.size.x = Clamp(g.size.x, Min(210 * u, maxW), maxW);
    g.size.y = Clamp(g.size.y, Min(Max(200.0f, 66.0f + 28.0f * g.count) * u, maxH), maxH);
}

// Nearest hub position at which the whole view is on the screen.
static ImVec2 Fit(ImVec2 p, int view)
{
    const float u = g.u, m = 6 * u, hub = kHub * u;
    float l = hub, t = hub, r = hub, b = hub;
    if (view == View_Orbit)
    {
        l = r = OrbitR() + (kBub + 16) * u;
        t = b = OrbitR() + (kBub + 21) * u;
    }
    else if (view == View_Panel)
    {
        (g.sx > 0 ? r : l) = hub + kGap * u + g.size.x;
        (g.sy > 0 ? b : t) = g.size.y - hub;
    }
    p.x = Clamp(p.x, m + l, Max(m + l, g.screen.x - m - r));
    p.y = Clamp(p.y, m + t, Max(m + t, g.screen.y - m - b));
    return p;
}

// ---------------------------------------------------------------------------------------------------------------------
// state changes

void SetPage(int index)
{
    if (!g.started)
    {
        g.page = Max(index, 0);
        return;
    }
    index = Clamp(index, 0, g.count - 1);
    if (index == g.page)
        return;
    if (g.view == View_Panel)
    {
        g.prev = g.page;
        g.switchDir = index > g.page ? 1.0f : -1.0f;
        g.switchT = 0;
        g.pages[index].appear = -0.09f;     // the new rows wait until the old ones are gone
    }
    g.page = index;
    g.kbId = g.openId = 0;
}

void SetView(View view)
{
    if (!g.started)
    {
        g.startView = view;
        return;
    }
    if (g.view == view)
        return;
    if (view == View_Panel)
    {
        if (g.grow.x < 50)
            PickSides();                    // only while the panel is out of sight
        g.prev = -1;
        g.switchDir = 1;
        g.pages[g.page].appear = -0.16f;    // rows come in once the panel has grown
    }
    g.view = view;
    g.viewT = 0;
    g.kbId = 0;
}

View GetView() { return (View)(g.started ? g.view : g.startView); }
int GetPage() { return g.page; }
void ResetLayout() { g.placed = false; }
bool WantsInput() { return g.owner > Own_Outside; }

void Toast(const char* text)
{
    snprintf(g.toast, sizeof(g.toast), "%s", text);
    g.toastT = 2.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// frame

static void BeginFrame(const Page* pages, int count)
{
    ImGuiIO& io = ImGui::GetIO();
    g.dl = ImGui::GetForegroundDrawList();
    g.dt = Clamp(io.DeltaTime, 0.0005f, 0.05f);
    g.time = fmodf(g.time + g.dt, 3600.0f);
    g.screen = io.DisplaySize;
    g.list = pages;
    g.alpha = 1.0f;
    g.clipN = 0;
    g.interactive = false;

    // The size slider is applied once the finger is up: a new size means new fonts.
    if (g.style.scale != g.scaleSeen)
        g.scaleUi = g.style.scale * 100.0f;
    else if (g.owner != Own_Widget && !g.down && fabsf(g.scaleUi * 0.01f - g.style.scale) > 0.004f)
        g.style.scale = g.scaleUi * 0.01f;
    g.scaleSeen = g.style.scale;

    g.u = Unit(g.screen);
    if (fabsf(g.u - g.fontU) > 0.004f)
        g.fontsDirty = true;
    for (int i = 0; i < F_Count; i++)
        g.fontPx[i] = Max(8.0f, floorf(kFontUnits[i] * g.u + 0.5f));
    UpdateTheme();

    if (g.count != count)
    {
        g.count = count;
        g.page = Clamp(g.page, 0, count - 1);
        g.prev = -1;
        for (int i = 0; i < kMaxPages; i++)
        {
            g.pages[i] = PageState();
            g.bub[i] = Bubble();
        }
    }
    if (!g.placed)
    {
        g.size = ImVec2(g.screen.x * 0.40f - (2 * kHub + kGap) * g.u, g.screen.y * 0.80f);
        ClampSize();
        g.home = ImVec2(g.screen.x - 64 * g.u, g.screen.y - 64 * g.u);
        PickSides();
        const ImVec2 at = Fit(g.home, g.view);
        g.hx.snap(at.x);
        g.hy.snap(at.y);
        g.placed = true;
    }
    ClampSize();
    if (!g.started)
    {
        g.started = true;
        SetView((View)g.startView);
    }

    // One pointer, tracked by hand: the position jumps between touches, so ImGui's own delta is no use here.
    const ImVec2 m = io.MousePos;
    const bool valid = m.x > -1e5f && m.y > -1e5f;
    g.pressed = valid && io.MouseClicked[0];
    g.released = io.MouseReleased[0] && g.owner != Own_None;
    g.down = valid && io.MouseDown[0] && (g.pressed || g.owner != Own_None);
    if (g.pressed)
    {
        g.press = g.mouse = m;
        g.delta = g.vel = ImVec2(0, 0);
        g.held = 0;
        g.moved = false;
        g.hDrag = 0;
    }
    else if (g.down)
    {
        g.delta = ImVec2(m.x - g.mouse.x, m.y - g.mouse.y);
        g.mouse = m;
        g.held += g.dt;
        g.vel.x += (g.delta.x / g.dt - g.vel.x) * 0.4f;
        g.vel.y += (g.delta.y / g.dt - g.vel.y) * 0.4f;
        const float dx = m.x - g.press.x, dy = m.y - g.press.y, slop = 7 * g.u;
        if (dx * dx + dy * dy > slop * slop)
            g.moved = true;
    }
    else
    {
        g.delta = ImVec2(0, 0);
        if (g.released && valid)
            g.mouse = m;
    }
}

// The tab under a point, -1 if there is none.
static int TabAt(ImVec2 p)
{
    const float u = g.u;
    for (int k = 0; k < g.count; k++)
    {
        const ImVec2 c = TabPos(k);
        if (g.view == View_Orbit)
        {
            const float dx = p.x - c.x, dy = p.y - c.y, r = (kBub + 7) * u;
            if (dx * dx + dy * dy < r * r || TagRect(k, c).pad(-4 * u, -4 * u).has(p))
                return k;
        }
        else if (g.view == View_Panel)
        {
            const float h = RailStep() * 0.5f;
            if (Rect(g.hx.x - (kHub + 3) * u, c.y - h, g.hx.x + (kHub + 3) * u, c.y + h).has(p))
                return k;
        }
    }
    return -1;
}

// Decides what a touch is: where it lands picks the owner, the first real movement may turn it into a drag.
static void Touch()
{
    const float u = g.u;
    if (g.pressed)
    {
        const ImVec2 hub = Hub();
        const Rect P = PanelAt(hub);
        const float dx = g.press.x - hub.x, dy = g.press.y - hub.y, reach = (kHub + 6) * u;
        g.owner = Own_Outside;
        if (dx * dx + dy * dy < reach * reach)
            g.owner = Own_Hub;
        else if (g.view == View_Panel && P.has(g.press))
        {
            const ImVec2 corner(g.sx > 0 ? P.b.x : P.a.x, g.sy > 0 ? P.b.y : P.a.y);    // the one away from the hub
            if (g.kbId && g.press.y >= P.b.y - kKeys * u * g.kbT)
                g.owner = Own_Keyboard;
            else if (fabsf(g.press.x - corner.x) < 28 * u && fabsf(g.press.y - corner.y) < 28 * u)
            {
                g.owner = Own_Resize;
                g.grab = g.size;
            }
            else if (g.press.y < P.a.y + kHead * u)
                g.owner = Own_Header;
            else
            {
                g.owner = Own_Content;
                g.pages[g.page].scrollV = 0;
            }
        }
        else if ((g.ownerTab = TabAt(g.press)) >= 0)
            g.owner = Own_Tab;
    }
    else if (g.down)
    {
        const ImVec2 d(g.mouse.x - g.press.x, g.mouse.y - g.press.y);
        if (g.moved)
        {
            if (g.owner == Own_Content)
            {
                if (fabsf(d.x) > fabsf(d.y) && g.hDrag)     // a sideways drag that began on a slider
                {
                    g.owner = Own_Widget;
                    g.ownerId = g.hDrag;
                }
                else
                    g.owner = Own_Scroll;
            }
            else if (g.owner == Own_Hub || g.owner == Own_Header || g.owner == Own_Tab)
            {
                g.owner = Own_Move;
                g.home = Hub();             // carry on from where the hub is drawn
            }
        }

        PageState& c = g.pages[g.page];
        if (g.owner == Own_Move)
        {
            g.home.x += g.delta.x;
            g.home.y += g.delta.y;
        }
        else if (g.owner == Own_Resize)     // the hub stays put, the far corner follows the finger
        {
            g.size = ImVec2(g.grab.x + g.sx * d.x, g.grab.y + g.sy * d.y);
            ClampSize();
        }
        else if (g.owner == Own_Scroll)
        {
            const float maxS = Max(0.0f, c.contentH - c.viewH);
            const bool past = c.scroll < 0 || c.scroll > maxS;
            c.scroll -= g.delta.y * (past ? 0.4f : 1.0f);       // rubber band past the ends
            c.scrollV = -g.vel.y;
        }
    }

    if (g.released)
    {
        if (g.owner == Own_Move)
        {
            g.home.x += g.vel.x * 0.12f;    // a short glide
            g.home.y += g.vel.y * 0.12f;
            g.home = Fit(g.home, View_Closed);
        }
        else if (g.owner == Own_Hub && !g.moved)
            SetView(g.view == View_Closed ? View_Orbit : View_Closed);
        else if (g.owner == Own_Tab && !g.moved && TabAt(g.mouse) == g.ownerTab)
        {
            if (g.view == View_Orbit)
            {
                g.page = g.ownerTab;
                SetView(View_Panel);
            }
            else
                SetPage(g.ownerTab);
        }
        // A tap anywhere but on a text field or the keyboard closes the keyboard (the field clears this flag).
        if (!g.moved && g.owner != Own_Keyboard)
            g.kbDismiss = true;
    }
}

// Advances everything that moves on its own: hub, tabs, panel growth, page change, scrolling.
static void Layout()
{
    const float u = g.u;
    g.viewT += g.dt;

    // Hub: glued to the finger while dragged, otherwise settling where the whole view fits on the screen.
    // `home` is where it was parked, so collapsing the menu brings the hub back there.
    const bool dragging = g.owner == Own_Move && g.down;
    if (dragging)
    {
        g.hx.snap(g.home.x);
        g.hy.snap(g.home.y);
    }
    else if (g.owner != Own_Resize)             // during a resize the hub holds still, so the corner stays under the finger
    {
        const ImVec2 at = Fit(g.home, g.view);
        g.hx.step(at.x, g.dt, 170.0f, 1.0f);
        g.hy.step(at.y, g.dt, 170.0f, 1.0f);
    }
    // While the menu is dragged the tabs trail behind a little, like something soft.
    const float lim = 14 * u;
    g.sway.x = Approach(g.sway.x, dragging ? Clamp(-g.vel.x * 0.02f, -lim, lim) : 0.0f, 10);
    g.sway.y = Approach(g.sway.y, dragging ? Clamp(-g.vel.y * 0.02f, -lim, lim) : 0.0f, 10);

    // Tabs follow a change of view one after another; each has its own spring.
    for (int k = 0; k < g.count; k++)
    {
        Bubble& b = g.bub[k];
        if (b.view != g.view && g.viewT >= k * (g.view == View_Orbit ? 0.045f : 0.022f))
            b.view = g.view;
        ImVec2 to = Slot(k, b.view);
        float r = kBub * u * 0.5f, stiff = 320.0f, damp = 1.0f;     // collapsed: straight back into the hub
        if (b.view == View_Orbit)
        {
            to.x += 2.2f * u * sinf(g.time * 1.3f + k * 1.9f);      // they never quite rest
            to.y += 2.2f * u * cosf(g.time * 1.1f + k * 2.6f);
            r = kBub * u;
            stiff = 200.0f;
            damp = 0.58f;                                           // fly out and bounce
        }
        else if (b.view == View_Panel)
        {
            r = RailR();
            stiff = 250.0f;
            damp = 0.80f;
        }
        b.x.step(to.x, g.dt, stiff, damp);
        b.y.step(to.y, g.dt, stiff, damp);
        b.r = Approach(b.r, r, 13);
        b.show = Approach(b.show, b.view != View_Closed ? 1.0f : 0.0f, 10);
        b.stem = Approach(b.stem, b.view == View_Panel ? 0.0f : 1.0f, 12);
        b.neck = Approach(b.neck, b.view == View_Panel && g.view == View_Panel && k == g.page ? 1.0f : 0.0f, 12);
        b.tag = Approach(b.tag, b.view == View_Orbit && g.view == View_Orbit && g.viewT > k * 0.045f + 0.22f ? 1.0f : 0.0f, 12);
    }

    // grow runs 0..1000: 0 is the tab, 1000 the full panel. Opening overshoots a little, closing does not.
    const bool open = g.view == View_Panel;
    g.grow.step(open ? 1000.0f : 0.0f, g.dt, open ? 240.0f : 300.0f, open ? 0.80f : 1.0f);
    g.kbT = Approach(g.kbT, g.kbId ? 1.0f : 0.0f, 13);
    g.switchT = Min(1.0f, g.switchT + g.dt / 0.30f);
    if (g.switchT >= 1)
        g.prev = -1;

    // Scrolling of the open page: inertia, then a pull back inside the limits.
    PageState& c = g.pages[g.page];
    c.appear += g.dt;
    if (g.owner != Own_Scroll)
    {
        c.scroll += c.scrollV * g.dt;
        c.scrollV *= expf(-3.5f * g.dt);
        if (fabsf(c.scrollV) < 4)
            c.scrollV = 0;
        const float lim2 = Clamp(c.scroll, 0.0f, Max(0.0f, c.contentH - c.viewH));
        if (c.scroll != lim2)
        {
            c.scroll += (lim2 - c.scroll) * (1.0f - expf(-14.0f * g.dt));
            c.scrollV *= expf(-25.0f * g.dt);
            if (fabsf(c.scroll - lim2) < 0.5f)
                c.scroll = lim2;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// liquid shapes

// Bridge between two circles, drawn in their colour so the three read as one shape.
// `spread` is the angle from the line of centres at which it leaves each circle, `mid` its half-width in the middle.
// Each side is one cubic curve that starts tangent to both circles.
static void Bridge(ImVec2 c1, float r1, ImVec2 c2, float r2, float mid, float spread, ImU32 col)
{
    const float dx = c2.x - c1.x, dy = c2.y - c1.y, d = sqrtf(dx * dx + dy * dy);
    if (d < fabsf(r1 - r2) + 1.0f || mid < 0.3f || r1 < 1 || r2 < 1)
        return;                                     // one circle is inside the other
    const ImVec2 a(dx / d, dy / d), n(-a.y, a.x);   // along the centres, across them
    float t1 = spread, t2 = spread;
    if (d < r1 + r2)                                // overlapping: leave the circles outside the shared part
    {
        t1 = Max(t1, acosf(Clamp((r1 * r1 + d * d - r2 * r2) / (2 * r1 * d), -1.0f, 1.0f)) + 0.25f);
        t2 = Max(t2, acosf(Clamp((r2 * r2 + d * d - r1 * r1) / (2 * r2 * d), -1.0f, 1.0f)) + 0.25f);
    }
    t1 = Min(t1, 1.45f);
    t2 = Min(t2, 1.45f);
    const float s1 = sinf(t1), k1 = cosf(t1), s2 = sinf(t2), k2 = cosf(t2);
    const float p0 = r1 * s1, p3 = r2 * s2;         // how far the ends are from the line of centres
    const float f0 = r1 * k1, f3 = d - r2 * k2;     // and where they are along it
    const float room = (f3 - f0) * 0.95f;
    if (room <= 0)
        return;                                     // the circles overlap so much that nothing is missing
    mid = Min(mid, Min(p0, p3));
    // Control points at distance q from the line put the middle of the curve at `mid`.
    const float q = Max((8 * mid - p0 - p3) / 6, -0.15f * (p0 + p3));
    float h1 = (p0 - q) / k1, h2 = (p3 - q) / k2;   // handle lengths along the tangents
    const float need = h1 * s1 + h2 * s2;
    if (need > room)                                // short of room the handles shrink and the bridge stays fat
    {
        h1 *= room / need;
        h2 *= room / need;
    }
    const float q1 = p0 - h1 * k1, q2 = p3 - h2 * k2, g1 = f0 + h1 * s1, g2 = f3 - h2 * s2;
    #define UI_PT(along, across) ImVec2(c1.x + a.x * (along) + n.x * (across), c1.y + a.y * (along) + n.y * (across))
    ImDrawList* dl = g.dl;
    dl->PathLineTo(UI_PT(f0, -p0));                 // this order is clockwise on screen, which the fill expects
    dl->PathBezierCubicCurveTo(UI_PT(g1, -q1), UI_PT(g2, -q2), UI_PT(f3, -p3), 14);
    dl->PathLineTo(UI_PT(f3, p3));
    dl->PathBezierCubicCurveTo(UI_PT(g2, q2), UI_PT(g1, q1), UI_PT(f0, p0), 14);
    dl->PathFillConcave(col);
    #undef UI_PT
}

// Icon made of dots on a 7 x 7 grid.
static void Glyph(const char* bits, const char* title, ImVec2 c, float size, ImU32 col)
{
    if ((col >> 24) == 0)
        return;
    if (!bits)                                      // no icon: the first letter of the title
    {
        int len = title[0] ? 1 : 0;
        while ((title[len] & 0xC0) == 0x80)
            len++;
        const ImVec2 ts = TextSize(F_Title, title, title + len);
        Print(F_Title, ImVec2(c.x - ts.x * 0.5f, c.y - g.fontPx[F_Title] * 0.5f), col, title, title + len);
        return;
    }
    const float cell = size / 7;
    for (int i = 0; *bits && i < 49; bits++)
    {
        if (*bits != '#' && *bits != '.')
            continue;
        if (*bits == '#')
            g.dl->AddCircleFilled(ImVec2(c.x + (i % 7 - 3) * cell, c.y + (i / 7 - 3) * cell), cell * 0.37f, col, 8);
        i++;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// drawing the menu

// Title of the open page. On a page change the old title leaves as the new one arrives.
static void TitleBar(const Page* pages, const Rect& P)
{
    const float u = g.u, t = g.switchT, a = g.alpha;
    const Rect H(P.a.x, P.a.y, P.b.x, P.a.y + kHead * u);
    const float x = H.a.x + kPad * u, y = H.mid().y - g.fontPx[F_Title] * 0.5f + u;
    PushClip(H);
    if (g.prev >= 0 && t < 0.4f)
    {
        g.alpha = a * (1.0f - t / 0.4f);
        Print(F_Title, ImVec2(x, y - g.switchDir * 10 * u * Ease(t / 0.4f)), Ink(1.0f), pages[g.prev].title);
    }
    const float come = g.prev >= 0 ? Ease((t - 0.25f) / 0.6f) : 1.0f;
    g.alpha = a * come;
    Print(F_Title, ImVec2(x, y + g.switchDir * 10 * u * (1.0f - come)), Ink(1.0f), pages[g.page].title);
    g.alpha = a;
    PopClip();
}

// Runs the widgets of one page. `live` is the open page; a page that is leaving is drawn without touches.
static void Content(const Page& page, PageState& c, const Rect& view, int index, float alpha, float shift, bool live)
{
    const float u = g.u;
    c.viewH = view.h();
    g.area = view;
    g.seed = Hash(page.title, 77u + (ImGuiID)index);
    g.cx = view.a.x + kPad * u;
    g.cw = view.w() - 2 * kPad * u;
    g.cy = view.a.y - c.scroll + shift;
    g.row = g.cols = g.foldN = 0;
    g.groupA = 1.0f;
    g.base = g.alpha = alpha;
    g.appear = live ? c.appear : 99.0f;
    g.rowDir = live ? g.switchDir : 0.0f;
    const bool was = g.interactive;
    g.interactive = was && live;
    const float y0 = g.cy;
    PushClip(view);
    page.draw();
    while (g.foldN > 0)
        EndFold();                              // forgive a missing EndFold()
    g.cols = 0;
    PopClip();
    g.interactive = was;
    c.contentH = g.cy - y0 + 8 * u;
}

// Rows fade out where they scroll under the title or the bottom edge, plus a thin position bar.
static void ScrollHints(const PageState& c, const Rect& view)
{
    const float u = g.u, maxS = Max(0.0f, c.contentH - c.viewH), fade = 14 * u;
    const ImU32 none = ToU32(g.bg, 0.0f);
    const float ft = Clamp01(c.scroll / fade), fb = Clamp01((maxS - c.scroll) / fade);
    if (ft > 0.01f)
        g.dl->AddRectFilledMultiColor(ImVec2(view.a.x + 1, view.a.y), ImVec2(view.b.x - 1, view.a.y + fade), Paper(ft), Paper(ft), none, none);
    if (fb > 0.01f)
        g.dl->AddRectFilledMultiColor(ImVec2(view.a.x + 1, view.b.y - fade), ImVec2(view.b.x - 1, view.b.y), none, none, Paper(fb), Paper(fb));
    if (maxS > 1)
    {
        const bool scrolling = g.owner == Own_Scroll || fabsf(c.scrollV) > 30;
        const float show = Anim(0xD0770000u, scrolling ? 1.0f : 0.0f, 7);
        const float h = Max(18 * u, view.h() * view.h() / c.contentH);
        const float y = view.a.y + 3 * u + (view.h() - 6 * u - h) * Clamp01(c.scroll / maxS);
        Fill(Rect(view.b.x - 5.5f * u, y, view.b.x - 3.5f * u, y + h), Ink(0.30f * show), u);
    }
}

// Hub, tabs, the strands between them and the panel body. All of it has one colour and is drawn twice:
// first slightly larger in the outline colour, then at its real size, which leaves a thin edge around the whole shape.
static void Body(const ImVec2* c, const Rect& P, const Rect& R, float rad, float e)
{
    const float u = g.u;
    const ImVec2 hub = Hub();
    const float hubR = kHub * u * (1.0f - 0.06f * Anim(0xD0740000u, g.owner == Own_Hub && g.down ? 1.0f : 0.0f, 18));
    const float rest = Max(OrbitR() - (kHub + kBub) * u, u);
    const ImU32 paper = ToU32(g.bg, 1.0f), edge = ToU32(Lerp4(g.bg, g.fg, 0.17f), 1.0f);
    ImDrawList* dl = g.dl;

    for (int pass = 0; pass < 2; pass++)
    {
        const float w = pass == 0 ? Max(1.0f, 0.9f * u) : 0.0f;
        const ImU32 col = pass == 0 ? edge : paper;
        if (e > 0.01f)
            dl->AddRectFilled(ImVec2(R.a.x - w, R.a.y - w), ImVec2(R.b.x + w, R.b.y + w), col, rad + w);
        for (int i = 0; i < g.count; i++)
        {
            const Bubble& b = g.bub[i];
            if (b.show < 0.01f)
                continue;                           // back inside the hub
            const float hold = Anim(0xD0780000u + (ImGuiID)i, g.owner == Own_Tab && g.ownerTab == i && g.down ? 1.0f : 0.0f, 18);
            const float r = b.r * (1.0f - 0.07f * hold);
            if (b.stem > 0.03f)                     // strand to the hub: fat while they touch, thin once the tab is out
            {
                const float dx = c[i].x - hub.x, dy = c[i].y - hub.y;
                const float s = Clamp01((sqrtf(dx * dx + dy * dy) - hubR - r) / rest), thin = s * (2.0f - s);
                Bridge(hub, hubR + w, c[i], r + w, (r * 0.6f * (1.0f - thin) + 1.7f * u) * b.stem + w, (1.05f - 0.65f * thin) * (0.35f + 0.65f * b.stem), col);
            }
            if (b.tag > 0.01f)
            {
                const Rect t = TagRect(i, c[i]);
                dl->AddRectFilled(ImVec2(t.a.x - w, t.a.y - w), ImVec2(t.b.x + w, t.b.y + w), col, 7 * u + w);
            }
            const float neck = b.neck * Clamp01((e - 0.7f) / 0.3f);
            if (neck > 0.03f)                       // the tab of the open page sticks to the panel
            {
                const ImVec2 in((g.sx > 0 ? P.a.x : P.b.x) + g.sx * r, c[i].y);
                Bridge(c[i], r + w, in, r + w, 0.5f * r * neck + w, 0.2f + 0.75f * neck, col);
            }
            dl->AddCircleFilled(c[i], r + w, col);
        }
        dl->AddCircleFilled(hub, hubR + w, col);
    }

    // Hub icon: nine dots. With the menu open the four edge ones leave, which turns the grid into a cross.
    const float open = Anim(0xD0730000u, g.view != View_Closed ? 1.0f : 0.0f, 12);
    for (int j = 0; j < 9; j++)
    {
        const int gx = j % 3 - 1, gy = j / 3 - 1;
        const bool centre = !gx && !gy, corner = gx && gy;
        const ImVec2 p(hub.x + gx * 8.5f * u, hub.y + gy * 8.5f * u);
        dl->AddCircleFilled(p, 2.8f * u, centre ? ToU32(g.accent, 1.0f) : ToU32(g.fg, corner ? 0.95f : 0.95f * (1.0f - open)), 12);
    }

    // Tab icons and names.
    for (int i = 0; i < g.count; i++)
    {
        const Bubble& b = g.bub[i];
        if (b.show < 0.01f)
            continue;
        const float hold = Var(0xD0780000u + (ImGuiID)i), sel = Anim(0xD0790000u + (ImGuiID)i, g.view == View_Panel && i == g.page ? 1.0f : 0.0f, 12);
        g.alpha = b.show;
        Glyph(g.list[i].icon, g.list[i].title, c[i], b.r * 1.12f, LerpCol(Ink(0.92f - 0.5f * (1.0f - b.stem)), Acc(), Max(sel, hold)));
        if (b.tag > 0.05f)
        {
            const Rect t = TagRect(i, c[i]);
            const char* name = g.list[i].title;
            g.alpha = b.tag * b.tag;
            const float y = t.a.y < c[i].y - b.r ? t.a.y + 3.2f * u : t.b.y - 3.2f * u - g.fontPx[F_Small];
            Print(F_Small, ImVec2(c[i].x - TextSize(F_Small, name).x * 0.5f, y), Ink(0.86f), name);
        }
    }
    g.alpha = 1.0f;
}

static void DrawMenu(const Page* pages)
{
    const float u = g.u, e = g.grow.x * 0.001f, k = Clamp01(e);
    const Rect P = PanelAt(Hub());
    ImVec2 c[kMaxPages];
    for (int i = 0; i < g.count; i++)
        c[i] = TabPos(i);

    // The panel grows out of the tab of its page and shrinks back into it.
    const ImVec2 o = c[g.page];
    const float tr = g.bub[g.page].r;
    const Rect R(floorf(o.x - tr + (P.a.x - o.x + tr) * e + 0.5f), floorf(o.y - tr + (P.a.y - o.y + tr) * e + 0.5f),
                 floorf(o.x + tr + (P.b.x - o.x - tr) * e + 0.5f), floorf(o.y + tr + (P.b.y - o.y - tr) * e + 0.5f));
    const float rad = Max(0.0f, Min(tr + (g.style.rounding * u - tr) * k, Min(R.w(), R.h()) * 0.5f));

    // soft shadow under the panel
    g.alpha = 1.0f;
    const float dark = (g.fg.x > g.bg.x ? 0.22f : 0.10f) * k;
    for (int s = 0; s < 6 && k > 0.02f; s++)
    {
        const float d = (s + 0.5f) * 1.5f * u, f = 1.0f - s / 6.0f;
        g.dl->AddRect(ImVec2(R.a.x - d, R.a.y - d + 1.5f * u), ImVec2(R.b.x + d, R.b.y + d + 1.5f * u),
                      IM_COL32(0, 0, 0, (int)(255 * dark * f * f)), rad + d, 0, 1.5f * u + 1.0f);
    }
    Body(c, P, R, rad, e);

    // The content keeps its final place and is revealed as the panel grows over it.
    const float a = Clamp01((e - 0.6f) / 0.35f);
    if (a > 0.01f)
    {
        PushClip(R);
        g.base = g.alpha = a;
        g.interactive = g.view == View_Panel && e > 0.97f;
        TitleBar(pages, P);

        const Rect view(P.a.x, P.a.y + kHead * u, P.b.x, P.b.y - Max(kFoot * u, kKeys * u * Ease(g.kbT)));
        if (view.h() > 2)
        {
            const float t = g.switchT;
            if (g.prev >= 0 && t < 0.35f && pages[g.prev].draw)
                Content(pages[g.prev], g.pages[g.prev], view, g.prev, a * (1.0f - t / 0.35f), -g.switchDir * 14 * u * Ease(t / 0.35f), false);
            if (pages[g.page].draw)
                Content(pages[g.page], g.pages[g.page], view, g.page, a, 0.0f, true);
            g.alpha = a;
            ScrollHints(g.pages[g.page], view);
        }

        // resize grip: a short arc in the corner away from the hub
        g.alpha = a * (g.sy > 0 ? 1.0f - g.kbT : 1.0f);
        const float rr = Max(g.style.rounding * u, 12 * u), mid = atan2f((float)g.sy, (float)g.sx);
        const float act = Anim(0xD0710000u, g.owner == Own_Resize ? 1.0f : 0.0f, 14);
        g.dl->PathArcTo(ImVec2((g.sx > 0 ? P.b.x - rr : P.a.x + rr), (g.sy > 0 ? P.b.y - rr : P.a.y + rr)), rr - 5 * u, mid - 0.12f * kPi, mid + 0.12f * kPi);
        g.dl->PathStroke(LerpCol(Ink(0.32f), Acc(), act), 0, 1.7f * u);

        if (g.kbT > 0.01f)
        {
            g.alpha = a;
            Keyboard(P);
        }
        PopClip();
    }
    if (g.kbId && !g.kbSeen)
        g.kbId = 0;                             // the text field is gone (scrolled away, folded, other page)
    g.kbSeen = false;
    g.interactive = false;
    g.alpha = 1.0f;
}

static void DrawToast()
{
    if (g.toastT <= 0)
        return;
    g.toastT -= g.dt;
    if (g.view != View_Panel)
        return;
    const float u = g.u, a = Min(Ease((2.0f - g.toastT) / 0.25f), Ease(g.toastT / 0.3f)) * Clamp01(g.grow.x * 0.001f);
    const Rect P = PanelAt(Hub());
    const float w = TextSize(F_Body, g.toast).x + 28 * u, h = 30 * u, mid = P.mid().x;
    const float y = P.b.y - kFoot * u - 8 * u - h + (1 - a) * 14 * u;
    const Rect r(mid - w * 0.5f, y, mid + w * 0.5f, y + h);
    g.alpha = a;
    Fill(r, Ink(1.0f), h * 0.5f);               // inverted colours, so it reads as a message and not as a control
    Print(F_Body, ImVec2(r.a.x + 14 * u, r.mid().y - g.fontPx[F_Body] * 0.5f), Paper(1.0f), g.toast);
    g.alpha = 1.0f;
}

void Menu(const Page* pages, int count)
{
    if (!pages || count <= 0 || !g.font[F_Body])
        return;
    BeginFrame(pages, Min(count, kMaxPages));
    Touch();
    Layout();
    DrawMenu(pages);
    DrawToast();

    if (g.kbDismiss)
        g.kbId = 0;
    g.kbDismiss = false;
    if (!g.down)
        g.owner = Own_None;
}
}
