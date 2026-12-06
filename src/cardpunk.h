// Cardpunk theme: boot animation, icon carousel main menu, APPS list and
// theme settings (text colour, background colour, glitch effects).
// Only compiled when the board env defines CARDPUNK.
#pragma once
#ifdef CARDPUNK
#include <globals.h>
#include <vector>

#define CP_RED 0xE0A5  // frames and red lines
#define CP_DRED 0x5800 // selected row / dim red lines
#define CP_BLUE 0x55FF // components (ALCOLOR)

extern uint8_t cpText; // index into the text colour presets
extern uint8_t cpBg;   // index into the background colour presets
extern bool cpGlitch;  // glitch / flicker effects on or off

void cpApplyColors();
void cpDefaults();
void cpBootFrame(bool reset);
void cpDrawMainMenu(std::vector<MenuOptions> &opt, int index, bool forceFullRedraw);
void cpAppsMenu();
void cpSettingsItems(std::vector<Option> &opts);
void cpWifiMenu();        // scan / add / forget networks, auto-connect toggle
void cpWifiBootConnect(); // background connect to the best saved network at boot
#endif
