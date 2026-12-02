#include <nds.h>
#include <fat.h>
#include <sys/stat.h>

#include <cstdio>
#include <exception>
#include <new>

#include "dsi_clock.h"
#include "gen/classes.h"

namespace {
using namespace gow;
constexpr int displayWidth = 256;
constexpr int displayHeight = 192;
constexpr int scaleWidths[] = {144, 192, 224, 256};
constexpr const char16_t* scaleLabels[] = {
  u"Scale: Fit", u"Scale: Large", u"Scale: Extra large", u"Scale: Full width",
};
constexpr int scaleCount = sizeof scaleWidths / sizeof scaleWidths[0];
constexpr char scalePath[] = "/gow-betrayal/scale.cfg";
int scale = 1;
int sourceColumns[displayWidth];
int sourceRows[displayHeight];
int mappedWidth = 0, mappedHeight = 0, mappedScale = -1;
bool showFps = false;
bool showHelp = true;
bool storageReady = false;
PrintConsole console;

void present(const Surface& screen) {
  const int width = scaleWidths[scale];
  const int offset = (displayWidth - width) / 2;
  if (mappedWidth != screen.w || mappedHeight != screen.h || mappedScale != scale) {
    for (int x = 0; x < width; ++x) sourceColumns[x] = x * screen.w / width;
    for (int y = 0; y < displayHeight; ++y) sourceRows[y] = y * screen.h / displayHeight;
    mappedWidth = screen.w;
    mappedHeight = screen.h;
    mappedScale = scale;
  }
  for (int y = 0; y < displayHeight; ++y) {
    const uint32_t* src = screen.px.data() + sourceRows[y] * screen.pitch();
    auto* dst = reinterpret_cast<volatile uint32_t*>(BG_GFX + y * displayWidth + offset);
    for (int x = 0; x < width; x += 2) {
      const uint32_t a = src[sourceColumns[x]];
      const uint32_t b = src[sourceColumns[x + 1]];
      const uint32_t lo = 0x8000u | (a >> 3 & 31) | (a >> 6 & 0x3e0) | (a >> 9 & 0x7c00);
      const uint32_t hi = 0x8000u | (b >> 3 & 31) | (b >> 6 & 0x3e0) | (b >> 9 & 0x7c00);
      *dst++ = lo | (hi << 16);
    }
  }
}

void bottomScreen() {
  consoleClear();
  std::printf("Betrayal\n\n%s mode\n", isDSiMode() ? "DSi" : "DS");
  if (showHelp)
    std::printf("\nD-pad  Move / menu\nA      Jump / select\nB      Attack / QTE OK\nY      Roll / back\nX / R  Change weapon\nL      Upgrade / magic\nSTART  Pause / skip\n");
}

struct Controls {
  bool sent[8]{};
  bool jumpFire = false;

  void poll(Game& game) {
    scanKeys();
    const uint32_t held = keysHeld();
    const bool menu = Game::state != 100;
    const bool jump = (held & KEY_A) != 0;
    if (jump && !menu && Game::qteActive && game.qteDirection == 2) jumpFire = true;
    if (!jump || menu || !Game::qteActive) jumpFire = false;
    constexpr int codes[] = {-1, -2, -3, -4, -5, -6, -7, 35};
    const bool now[] = {
      (held & KEY_UP) || (!menu && jump && !jumpFire),
      (held & KEY_DOWN) || (!menu && (held & KEY_Y)),
      (held & KEY_LEFT) != 0,
      (held & KEY_RIGHT) != 0,
      (held & KEY_B) || jumpFire,
      (held & (KEY_X | KEY_R)) || (menu && jump),
      (held & KEY_START) || (menu && (held & KEY_Y)),
      (held & (KEY_L | KEY_SELECT)) != 0,
    };
    for (unsigned i = 0; i < sizeof codes / sizeof codes[0]; ++i)
      if (sent[i] != now[i]) game.platformKey(codes[i], sent[i] = now[i]);
  }
};

void errorScreen(const char* message) {
  if (storageReady) {
    if (FILE* log = std::fopen("/gow-betrayal/error.log", "a")) {
      std::fprintf(log, "%s\n", message);
      std::fclose(log);
    }
  }
  consoleClear();
  std::printf("Betrayal\n\n%s\n\nPress START to exit.\n", message);
  do {
    swiWaitForVBlank();
    scanKeys();
  } while (!(keysDown() & KEY_START));
}
}

double dsiNowMs() {
  static uint32_t last = 0;
  static uint64_t elapsed = 0;
  const uint32_t now = cpuGetTiming();
  elapsed += uint32_t(now - last);
  last = now;
  return double(elapsed * 1000 / BUS_CLOCK);
}

gow::String gow::Port::label(int row) {
  if (row == 0) return String(scaleLabels[scale]);
  if (row == 1) return String(showHelp ? u"Controls: on" : u"Controls: off");
  return String(showFps ? u"FPS counter: on" : u"FPS counter: off");
}

void gow::Port::change(int row, int) {
  if (row == 0) {
    scale = (scale + 1) % scaleCount;
    dmaFillHalfWords(0x8000, BG_GFX, displayWidth * displayHeight * 2);
    if (FILE* config = std::fopen(scalePath, "wb")) {
      std::fputc('0' + scale, config);
      std::fclose(config);
    }
  } else if (row == 1) {
    showHelp = !showHelp;
    bottomScreen();
  } else if (row == 2) {
    showFps = !showFps;
    bottomScreen();
  }
}

int gow::Port::viewWidth() { return 240; }
int gow::Port::displayFps() { return 0; }

gow::Arr<int> gow::Port::extendMenu(const Arr<int>& table) {
  constexpr int at = 22, added = 3;
  if (table.length() <= at) return table;
  Arr<int> extended(table.length() + added);
  for (int i = 0; i < table.length(); ++i) {
    int entry = table[i];
    const int target = (entry >> 8) & 255;
    if (target >= at) entry = (entry & ~0xff00) | ((target + added) << 8);
    extended[i < at ? i : i + added] = entry;
  }
  for (int i = 0; i < added; ++i) extended[at + i] = ((13 + i) << 26) | 0x3000000;
  return extended;
}

int main() {
  if (isDSiMode()) setCpuClock(true);
  defaultExceptionHandler();
  cpuStartTiming(0);
  videoSetMode(MODE_5_2D);
  vramSetBankA(VRAM_A_MAIN_BG);
  bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
  dmaFillHalfWords(0x8000, BG_GFX, displayWidth * displayHeight * 2);
  videoSetModeSub(MODE_0_2D);
  vramSetBankC(VRAM_C_SUB_BG);
  consoleInit(&console, 0, BgType_Text4bpp, BgSize_T_256x256, 31, 0, false, true);
  bottomScreen();

  if (!isDSiMode()) {
    errorScreen("Betrayal needs DSi mode.\nSelect DSi mode in your\nhomebrew launcher.");
    return 1;
  }

  storageReady = fatInitDefault();
  if (!storageReady) {
    errorScreen("Could not mount the SD card.\nLaunch from TWiLight Menu++.");
    return 1;
  }
  if (FILE* config = std::fopen(scalePath, "rb")) {
    const int stored = std::fgetc(config) - '0';
    std::fclose(config);
    if (stored >= 0 && stored < scaleCount) scale = stored;
  }
  Platform::dataDir = "/gow-betrayal/data";
  Platform::saveDir = "/gow-betrayal/saves";
  try {
    GOWMIDlet midlet;
    midlet.startApp();
    auto& game = *static_cast<Game*>(midlet.game);
    if (!game.ok() || !game.supportedBuild()) {
      errorScreen("Missing K800i 1.4.20 data.\nCopy the resource banks to\n/gow-betrayal/data");
      return 1;
    }

    Surface screen(240, 320);
    Controls input;
    double reportAt = dsiNowMs() + 1000;
    long painted = 0;
    while (!game.quit) {
      input.poll(game);
      const double start = dsiNowMs();
      const long previous = game.paintCount;
      const int wait = game.runFrame(start, screen);
      if (game.paintCount != previous) {
        swiWaitForVBlank();
        present(screen);
        ++painted;
      }
      if (start >= reportAt) {
        if (showFps) std::printf("\x1b[21;0HFrames/s: %2ld", painted);
        reportAt = start + 1000;
        painted = 0;
      }
      do {
        Player::pumpLoops();
        if (game.quit || dsiNowMs() >= start + wait) break;
        // Sleep one VBlank only when it fits before the next update.
        if (start + wait - dsiNowMs() > 17) swiWaitForVBlank();
        input.poll(game);
      } while (!game.quit);
    }
  } catch (const JavaException& e) {
    errorScreen(e.what);
    return 1;
  } catch (const std::bad_alloc&) {
    errorScreen("Ran out of memory.");
    return 1;
  } catch (const std::exception& e) {
    errorScreen(e.what());
    return 1;
  }
  return 0;
}
