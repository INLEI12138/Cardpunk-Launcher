#ifdef CARDPUNK
#include "cardpunk.h"
#include "app_registry.h"
#include "cardpunk_assets.h"
#include "display.h"
#include "idf/idf_wifi.h"
#include "idf/launcher_platform.h"
#include "mykeyboard.h"
#include "onlineLauncher.h"
#include "settings.h"
#include <algorithm>

uint8_t cpText = 0;
uint8_t cpBg = 0;
bool cpGlitch = true;

static const char TITLE[] = "CARDPUNK";
static const int T_SC = 4, T_GAP = 4, T_SL = 2, T_W = 200; // title scale, gap, slant, width

void cpDefaults() {
    cpText = 0;
    cpBg = 0;
    cpGlitch = true;
    cpApplyColors();
}

void cpApplyColors() {
    if (cpText >= sizeof(cp_text) / sizeof(cp_text[0])) cpText = 0;
    if (cpBg >= sizeof(cp_bg) / sizeof(cp_bg[0])) cpBg = 0;
    FGCOLOR = cp_text[cpText].c;
    BGCOLOR = cp_bg[cpBg].c;
    ALCOLOR = CP_BLUE;
    odd_color = cp_text[cpText].l;
    even_color = cp_text[cpText].d;
}

// Background with dim scanlines every 4 px (aligned to the screen, so patches match)
static void scanRect(int x, int y, int w, int h) {
    tft->fillRect(x, y, w, h, BGCOLOR);
    const uint16_t s = cp_bg[cpBg].s;
    for (int yy = y + ((4 - (y & 3)) & 3); yy < y + h; yy += 4) tft->fillRect(x, yy, w, 1, s);
}

static void frame() {
    const int W = tftWidth, H = tftHeight;
    tft->fillRect(5, 3, W - 10, 1, CP_RED);
    tft->fillRect(5, H - 4, W - 10, 1, CP_RED);
    tft->fillRect(3, 5, 1, H - 10, CP_RED);
    tft->fillRect(W - 4, 5, 1, H - 10, CP_RED);
    tft->fillRect(4, 4, 1, 1, CP_RED);
    tft->fillRect(W - 5, 4, 1, 1, CP_RED);
    tft->fillRect(4, H - 5, 1, 1, CP_RED);
    tft->fillRect(W - 5, H - 5, 1, 1, CP_RED);
}

static void decor() {
    const int W = tftWidth, H = tftHeight;
    tft->fillRect(8, 20, 22, 1, CP_RED);
    tft->fillRect(8, 24, 10, 1, CP_RED);
    tft->fillRect(8, H - 25, 30, 1, CP_RED);
    tft->fillRect(8, H - 19, 14, 1, CP_RED);
    tft->fillRect(W - 38, H - 25, 30, 1, CP_RED);
    tft->fillRect(W - 22, H - 19, 14, 1, CP_RED);
    tft->fillRect(W - 68, H - 31, 60, 1, CP_DRED);
}

/* ---------- pixel title font ---------- */
static const CpGlyph *glyph(char c) {
    for (const CpGlyph &g : cp_glyphs)
        if (g.c == c) return &g;
    return nullptr;
}

// One glyph row of the first n chars of s, runs of set bits drawn as single rects
static void
wordRow(const char *s, int n, int x, int y, int sc, int gap, int sl, int r, int dx, uint16_t col) {
    for (int i = 0; s[i] && i < n; i++) {
        const CpGlyph *g = glyph(s[i]);
        if (!g) continue;
        const uint8_t b = g->rows[r];
        const int bx = x + i * (5 * sc + gap) + (6 - r) * sl + dx;
        int k = 0;
        while (k < 5) {
            if (b & (16 >> k)) {
                int st = k;
                while (k < 5 && (b & (16 >> k))) k++;
                tft->fillRect(bx + st * sc, y + r * sc, (k - st) * sc, sc, col);
            } else k++;
        }
    }
}

static void titleRow(int x, int y, int r, int dx) {
    tft->fillRect(0, y + r * T_SC, tftWidth, T_SC, BGCOLOR);
    wordRow(TITLE, 8, x, y, T_SC, T_GAP, T_SL, r, dx - 2, CP_RED);
    wordRow(TITLE, 8, x, y, T_SC, T_GAP, T_SL, r, dx, FGCOLOR);
}

// Compact shortcut strip (5 per row) so the title keeps its place.
// Digits 1..9,0 still boot the matching app from the boot screen.
static int shortcuts(std::vector<MenuOptions> &opt) {
    const int n = opt.size(), cols = n < 5 ? n : 5, bw = (tftWidth - 8) / 5, bh = 12;
    tft->setTextSize(1);
    for (int i = 0; i < n && i < 10; i++) {
        const int x = 4 + (i % cols) * bw, y = 4 + (i / cols) * (bh + 2);
        opt[i].setCoords(x, y, bw - 2, bh);
        tft->drawRect(x, y, bw - 2, bh, CP_RED);
        tft->setTextColor(ALCOLOR, BGCOLOR);
        tft->drawString(i == 9 ? "0" : String(i + 1), x + 2, y + 2);
        tft->setTextColor(FGCOLOR, BGCOLOR);
        tft->drawString(opt[i].name.substring(0, (bw - 14) / 6), x + 10, y + 2);
    }
    return 4 + ((n > 10 ? 10 : n) + cols - 1) / cols * (bh + 2);
}

/* ---------- boot animation ---------- */
void cpBootFrame(bool reset) {
    static uint32_t t0 = 0, lastF = 0;
    static bool settled = false;
    static int bars[10][4];
    static int nb = 0, torn = -1, topY = 0;
    if (reset) {
        t0 = 0;
        return;
    }
    const uint32_t now = launcherMillis();
    if (t0 && now - lastF < 35) return; // ~30 fps is plenty, leave time for input
    lastF = now;
    const int W = tftWidth, H = tftHeight, TX = (W - T_W) / 2;
    if (!t0) {
        t0 = now;
        settled = false;
        nb = 0;
        torn = -1;
        tft->fillScreen(BGCOLOR);
        topY = 0;
        std::vector<MenuOptions> &sc = launcherBootAppShortcuts();
        if (!sc.empty()) topY = shortcuts(sc);
    }
    const int TY = topY > 28 ? topY + 4 : 32;
    const uint32_t e = now - t0;
    const uint32_t T = 1000 + (bootToApp ? bootTimer * 1000 : 0);
    const uint32_t GI = cpGlitch ? (T / 2 < 600 ? T / 2 : 600) : 0;

    if (e < GI) { // glitch-in: torn rows settling, flashing red bars
        for (int i = 0; i < nb; i++) tft->fillRect(bars[i][0], bars[i][1], bars[i][2], bars[i][3], BGCOLOR);
        nb = launcherRandom(4, 10);
        for (int i = 0; i < nb; i++) {
            int w = launcherRandom(10, 200), x = launcherRandom(0, W - w);
            int y = launcherRandom(topY, H - 6), h = launcherRandom(1, 6);
            bars[i][0] = x;
            bars[i][1] = y;
            bars[i][2] = w;
            bars[i][3] = h;
            tft->fillRect(x, y, w, h, launcherRandom(0, 3) == 0 ? CP_RED : CP_DRED);
        }
        const int p = e * 100 / GI; // 0..99
        const int amp = 40 * (100 - p) / 100 + 3;
        for (int r = 0; r < 7; r++) {
            if ((int)launcherRandom(0, 100) > 30 + 65 * p / 100) {
                tft->fillRect(0, TY + r * T_SC, W, T_SC, BGCOLOR);
                continue;
            }
            titleRow(TX, TY, r, (int)launcherRandom(0, amp * 2 + 1) - amp);
        }
        tft->display(false);
        return;
    }

    if (!settled) {
        settled = true;
        for (int i = 0; i < nb; i++) tft->fillRect(bars[i][0], bars[i][1], bars[i][2], bars[i][3], BGCOLOR);
        nb = 0;
        for (int r = 0; r < 7; r++) titleRow(TX, TY, r, 0);
        String app = launcherSelectedBootAppName();
        if (!app.isEmpty()) {
            tft->setTextSize(1);
            tft->setTextColor(ALCOLOR, BGCOLOR);
            tft->drawCentreString(app.substring(0, 34), W / 2, H - 38, 1);
        }
        tft->drawRect(40, H - 27, W - 80, 9, CP_RED);
        if (cpGlitch) { // a few static red bars on the edges
            tft->fillRect(0, H - 50, 26, 2, CP_RED);
            tft->fillRect(W - 40, TY - 8, 40, 1, CP_RED);
            tft->fillRect(W - 18, H - 46, 18, 3, CP_DRED);
        }
    }
    const uint32_t s = e - GI;
    const int uw = s >= 250 ? T_W : (int)(T_W * s / 250);
    tft->fillRect(TX, TY + 32, uw, 2, CP_RED);
    tft->fillRect(TX + T_W - 40, TY + 36, uw / 5, 1, CP_RED);
    int n = s < 150 ? 0 : (s - 150) / 60;
    if (n > 8) n = 8;
    for (int r = 0; n && r < 7; r++) wordRow("LAUNCHER", n, TX, TY + 40, 1, 2, 0, r, 0, odd_color);
    const uint32_t q = e >= T ? 100 : e * 100 / T;
    tft->fillRect(42, H - 25, (W - 84) * q / 100, 5, ALCOLOR);

    if (cpGlitch) { // occasional single-row tear that heals next frame
        if (torn >= 0) {
            titleRow(TX, TY, torn, 0);
            torn = -1;
        } else if (launcherRandom(0, 100) < 4) {
            torn = launcherRandom(0, 7);
            titleRow(TX, TY, torn, (int)launcherRandom(0, 17) - 8);
        }
    }
    tft->display(false);
}

/* ---------- main menu: one big icon at a time ---------- */
static const CpIcon *findIcon(const String &n) {
    String k = n.startsWith("PM") ? String("PM") : n;
    for (const CpIcon &i : cp_icons)
        if (k == i.name) return &i;
    return nullptr;
}

static const char *menuLabel(const String &n) {
    if (n == "SD") return "SD CARD";
    if (n == "OTA") return "ONLINE";
    if (n == "WUI") return "WEB UI";
    if (n == "USB") return "USB DISK";
    if (n == "CFG") return "CONFIG";
    if (n == "APP") return "APPS";
    if (n == "OFF") return "POWER OFF";
    if (n == "WIFI") return "WI-FI";
    if (n.startsWith("PM")) return "PARTITIONS";
    return n.c_str();
}

static void icon(const CpIcon *ic, int cx, int cy, int sc, uint16_t col, int jitter) {
    const int x0 = cx - ic->w * sc / 2, y0 = cy - ic->h * sc / 2;
    for (int r = 0; r < ic->h; r++) {
        const int dx = jitter ? (int)launcherRandom(0, jitter * 2 + 1) - jitter : 0;
        const uint16_t b = ic->rows[r];
        int k = 0;
        while (k < ic->w) {
            if (b & (1 << (ic->w - 1 - k))) {
                int st = k;
                while (k < ic->w && (b & (1 << (ic->w - 1 - k)))) k++;
                tft->fillRect(x0 + st * sc + dx, y0 + r * sc, (k - st) * sc, sc, col);
            } else k++;
        }
    }
}

void cpDrawMainMenu(std::vector<MenuOptions> &opt, int index, bool forceFullRedraw) {
    static int last = -1;
    const int n = opt.size();
    if (n < 1) return;
    const int W = tftWidth, cx = W / 2, cy = 54;
    // Same index again means we came back from an action onto a cleared screen
    const bool full = forceFullRedraw || last < 0 || last == index || last >= n;
    const bool moved = !full;
    last = index;
    for (auto &o : opt) o.resetCoords();

    if (full) {
        scanRect(0, 0, W, tftHeight);
        decor();
        frame();
        tft->setTextSize(1);
        tft->setTextColor(odd_color, BGCOLOR);
        tft->drawString("CARDPUNK", 10, 9);
        tft->setTextSize(2);
        tft->setTextColor(ALCOLOR);
        tft->drawString("<", 14, 46);
        tft->drawString(">", W - 26, 46);
        drawStatusIcons(true);
    }

    const MenuOptions &o = opt[index];
    const CpIcon *ic = findIcon(o.name);
    const uint16_t col = o.active ? FGCOLOR : DARKGREY;
    scanRect(36, 26, W - 72, 72);
    if (ic) {
        if (cpGlitch && moved) { // quick red tear before the icon settles
            icon(ic, cx, cy, 3, CP_RED, 8);
            tft->display(false);
            launcherDelayMs(45);
            scanRect(36, 26, W - 72, 52);
        }
        icon(ic, cx - 1, cy + 1, 3, CP_RED, 0);
        icon(ic, cx, cy, 3, col, 0);
    }
    tft->setTextSize(2);
    tft->setTextColor(col);
    tft->drawCentreString(menuLabel(o.name), cx, 81, 1);

    scanRect(40, 101, W - 80, 9);
    tft->setTextSize(1);
    tft->setTextColor(even_color);
    tft->drawCentreString(o.text, cx, 102, 1);

    const int dw = n > 10 ? 8 : 12, x0 = cx - n * dw / 2 + 1;
    for (int i = 0; i < n; i++) tft->fillRect(x0 + i * dw, 120, dw - 3, 3, i == index ? ALCOLOR : 0x11CA);
    tft->display(false);
}

/* ---------- APPS: list of installed firmware, select to boot ---------- */
void cpAppsMenu() {
    std::vector<Option> o;
    for (const LauncherAppMetadata &a : launcherListInstalledApps()) {
        String l = a.label;
        o.push_back({a.name.isEmpty() ? a.label : a.name, [l]() { launcherBootAppByLabel(l.c_str()); }});
    }
    if (o.empty()) {
        displayError("No apps installed", true);
        return;
    }
    o.push_back({"Manage apps...", []() { launcherShowAppLauncher(); }, ALCOLOR});
    o.push_back({"Back", []() {}});
    loopOptions(o);
}

/* ---------- settings entries ---------- */
void cpSettingsItems(std::vector<Option> &opts) {
    opts.push_back({String("Text: ") + cp_text[cpText].name, []() {
                        std::vector<Option> o;
                        for (uint8_t i = 0; i < sizeof(cp_text) / sizeof(cp_text[0]); i++)
                            o.push_back({cp_text[i].name, [i]() { cpText = i; }, cp_text[i].c});
                        loopOptions(o, false, ALCOLOR, BGCOLOR, true, cpText);
                        cpApplyColors();
                        saveConfigs();
                    }});
    opts.push_back({String("BG: ") + cp_bg[cpBg].name, []() {
                        std::vector<Option> o;
                        for (uint8_t i = 0; i < sizeof(cp_bg) / sizeof(cp_bg[0]); i++)
                            o.push_back({cp_bg[i].name, [i]() { cpBg = i; }});
                        loopOptions(o, false, ALCOLOR, BGCOLOR, true, cpBg);
                        cpApplyColors();
                        saveConfigs();
                    }});
    opts.push_back({cpGlitch ? "[x] Glitch FX" : "[ ] Glitch FX", []() {
                        cpGlitch = !cpGlitch;
                        saveConfigs();
                    }});
    opts.push_back({"Preview Boot", []() { initDisplayLoop(); }});
}
/* ---------- Wi-Fi page ---------- */
static volatile bool wifiBusy = false; // background boot connect in progress
static String wifiSsid;                // network we last connected to

static void waitWifiBusy() {
    if (!wifiBusy) return;
    displayRedStripe("Connecting...");
    while (wifiBusy) launcherDelayMs(100);
}

static bool connectTo(const String &ssid, int auth) {
    if (!wifiConnect(ssid, auth)) return false;
    wifiSsid = ssid;
    displayRedStripe("Connected: " + ssid);
    launcherDelayMs(900);
    return true;
}

static void scanMenu() {
    waitWifiBusy();
    displayRedStripe("Scanning...");
    std::vector<LauncherWifiAp> nets;
    if (launcherWifiScan(nets) < 0) {
        displayError("WiFi scan failed", true);
        return;
    }
    std::sort(nets.begin(), nets.end(), [](const LauncherWifiAp &a, const LauncherWifiAp &b) {
        return a.rssi > b.rssi;
    });
    std::vector<Option> o;
    std::vector<String> seen;
    for (const LauncherWifiAp &ap : nets) {
        String ssid = ap.ssid.c_str();
        if (ssid.isEmpty() || std::find(seen.begin(), seen.end(), ssid) != seen.end()) continue;
        seen.push_back(ssid);
        String pwd;
        const bool saved = getWifiCredential(ssid, pwd);
        const int auth = static_cast<int>(ap.authmode);
        String label = String(ap.rssi) + " " + ssid + (saved ? " *" : "") + (auth ? "" : " (open)");
        o.push_back({label, [ssid, auth]() { connectTo(ssid, auth); }, saved ? ALCOLOR : FGCOLOR});
    }
    o.push_back({"Hidden SSID...", []() {
                     String ssid = keyboard("", 32, "Network name (SSID):");
                     if (ssid != String(KEY_ESCAPE) && !ssid.isEmpty()) connectTo(ssid, 8);
                 }});
    o.push_back({"Back", []() {}});
    loopOptions(o);
    returnToMenu = false;
}

static void savedMenu() {
    std::vector<LauncherSavedWifiNetwork> saved = getSavedWifiNetworks();
    if (saved.empty()) {
        displayError("No saved networks", true);
        return;
    }
    std::vector<Option> o;
    for (const LauncherSavedWifiNetwork &n : saved) {
        String ssid = n.ssid;
        o.push_back({ssid, [ssid]() {
                         std::vector<Option> a = {
                             {"Connect",
                              [ssid]() {
                                  waitWifiBusy();
                                  connectTo(ssid, 8);
                              }                 },
                             {"Forget",
                              [ssid]() {
                                  removeWifiCredential(ssid);
                                  displayRedStripe("Forgot " + ssid);
                                  launcherDelayMs(900);
                              }                 },
                             {"Back",    []() {}},
                         };
                         loopOptions(a);
                     }});
    }
    o.push_back({"Back", []() {}});
    loopOptions(o);
    returnToMenu = false;
}

void cpWifiMenu() {
    if (!hostedWifiAvailable) {
        displayError("WiFi unavailable", true);
        return;
    }
    bool stay = true;
    while (stay) {
        const bool on = launcherWifiIsConnected();
        String st =
            wifiBusy ? String("Connecting...")
            : on ? (wifiSsid.isEmpty() ? String("Online") : wifiSsid) + " " + launcherWifiLocalIp().c_str()
                 : String("Offline");
        std::vector<Option> o = {
            {st, []() {}, ALCOLOR},
            {"Scan networks", []() { scanMenu(); }},
            {"Saved (" + String(getSavedWifiNetworks().size()) + ")", []() { savedMenu(); }},
            {autoConnect ? "[x] Auto-join" : "[ ] Auto-join", []() {
                 autoConnect = !autoConnect;
                 saveConfigs();
             }},
        };
        if (on) o.push_back({"Disconnect", []() { launcherWifiStop(); }});
        o.push_back({"Back", [&stay]() { stay = false; }});
        if (loopOptions(o) < 0) stay = false;
        returnToMenu = false;
    }
}

/* ---------- connect at boot, in the background so the menu stays usable ---------- */
#ifndef USE_NATIVE_SDL
struct WifiCred {
    String ssid, pwd;
};

static void wifiBootTask(void *arg) {
    std::vector<WifiCred> *creds = static_cast<std::vector<WifiCred> *>(arg);
    std::vector<LauncherWifiAp> nets;
    const WifiCred *best = nullptr;
    int bestRssi = -1000;
    if (launcherWifiScan(nets) > 0) {
        for (const LauncherWifiAp &ap : nets) {
            for (const WifiCred &c : *creds) {
                if (c.ssid == ap.ssid.c_str() && ap.rssi > bestRssi) {
                    best = &c;
                    bestRssi = ap.rssi;
                }
            }
        }
    }
    if (best && launcherWifiConnect(best->ssid.c_str(), best->pwd.c_str(), 15000)) wifiSsid = best->ssid;
    delete creds;
    wifiBusy = false;
    vTaskDelete(nullptr);
}
#endif

void cpWifiBootConnect() {
#ifndef USE_NATIVE_SDL
    if (!autoConnect || !hostedWifiAvailable || wifiBusy || launcherWifiIsConnected()) return;
    std::vector<WifiCred> *creds = new std::vector<WifiCred>();
    for (const LauncherSavedWifiNetwork &n : getSavedWifiNetworks()) {
        String pwd;
        if (getWifiCredential(n.ssid, pwd)) creds->push_back({n.ssid, pwd});
    }
    if (creds->empty()) {
        delete creds;
        return;
    }
    wifiBusy = true;
    if (xTaskCreate(wifiBootTask, "cp_wifi", 6144, creds, 1, nullptr) != pdPASS) {
        delete creds;
        wifiBusy = false;
    }
#endif
}
#endif
