#include "flagship_games.h"
#include "../hw/display.h"
#include "../hw/input.h"
#include "../core/storage.h"
#include "../net/net_client.h"
#include "../gfx/colors.h"
#include <Arduino.h>
#include <WiFi.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

class WordleGame : public IApp {
public:
  // Clean 160x108 Color Wordle with Home Wi-Fi Daily Word + Dictionary Guard
  uint16_t pal[16] = {};
  static constexpr uint8_t W_BG     = 0;
  static constexpr uint8_t W_CARD   = 1;
  static constexpr uint8_t W_BDR    = 2;
  static constexpr uint8_t W_WHITE  = 3;
  static constexpr uint8_t W_MISS   = 4;
  static constexpr uint8_t W_GOLD   = 5;
  static constexpr uint8_t W_GREEN  = 6;
  static constexpr uint8_t W_CYAN   = 7;
  static constexpr uint8_t W_RED    = 8;

  // Compact crisp 3x5 glyph bitmaps for clear 160x108 keyboard & tiles
  static constexpr int MAX_ROWS = 6;
  char grid[MAX_ROWS][6] = {};
  uint8_t marks[MAX_ROWS][5] = {}; // 0=empty, 1=miss, 2=present, 3=exact
  uint8_t keyState[26] = {};
  char target[6] = "CRANE";
  int row = 0, col = 0;
  int kbIdx = 0; // 0..25 = 'A'..'Z', 26 = GO, 27 = DEL
  bool won = false, over = false;
  bool onlineOk = false;
  uint8_t wifiPhase = 0; // 0=idle/off, 1=async connecting, 2=settled
  uint32_t dayBucketCache = 1;
  uint32_t overWait = 0;
  char statusMsg[32] = "ONLINE / OFFLINE READY";
  uint32_t statusUntil = 0;

  // Built-in rich target & accepted word dictionary (~160 words for target & validation)
  static const char* const TARGETS[];
  static const int TARGET_COUNT;
  static const char* const EXTRA_VALID[];
  static const int EXTRA_COUNT;

  void buildPalette() {
    pal[W_BG]    = rgb565(  8,  10,  16);
    pal[W_CARD]  = rgb565( 22,  26,  38);
    pal[W_BDR]   = rgb565( 58,  68,  92);
    pal[W_WHITE] = rgb565(246, 248, 255);
    pal[W_MISS]  = rgb565( 48,  54,  68);
    pal[W_GOLD]  = rgb565(232, 168,  32);
    pal[W_GREEN] = rgb565( 42, 212, 136);
    pal[W_CYAN]  = rgb565(  0, 212, 255);
    pal[W_RED]   = rgb565(255,  72, 104);
    for (int i = 9; i < 16; i++) pal[i] = col::BLACK;
  }

  static bool extractWord5(const String& body, char out[6]) {
    for (int i = 0; i < (int)body.length(); i++) {
      if (isalpha((unsigned char)body[i])) {
        int j = 0;
        while (i + j < (int)body.length() && isalpha((unsigned char)body[i + j]) && j < 6) j++;
        if (j == 5) {
          for (int k = 0; k < 5; k++) out[k] = (char)toupper((unsigned char)body[i + k]);
          out[5] = 0;
          return true;
        }
        i += j;
      }
    }
    return false;
  }

  bool isKnownWord(const char* w) const {
    for (int i = 0; i < TARGET_COUNT; i++) if (strcmp(w, TARGETS[i]) == 0) return true;
    for (int i = 0; i < EXTRA_COUNT; i++) if (strcmp(w, EXTRA_VALID[i]) == 0) return true;
    if (strcmp(w, target) == 0) return true;
    // Also validate live against dictionaryapi.dev if Wi-Fi connected
    if (onlineOk && WiFi.status() == WL_CONNECTED) {
      char url[72];
      char low[6];
      for (int i = 0; i < 5; i++) low[i] = (char)tolower((unsigned char)w[i]);
      low[5] = 0;
      snprintf(url, sizeof(url), "https://api.dictionaryapi.dev/api/v2/entries/en/%s", low);
      String resp;
      if (net::httpsGet(url, resp, 2800) && resp.indexOf("\"word\"") >= 0) return true;
    }
    return false;
  }

  void setBanner(const char* s, uint32_t ms = 1800) {
    strncpy(statusMsg, s, sizeof(statusMsg) - 1);
    statusMsg[sizeof(statusMsg) - 1] = 0;
    statusUntil = millis() + ms;
  }

  void init(AppContext& ctx) override {
    buildPalette();
    memset(grid, 0, sizeof(grid));
    memset(marks, 0, sizeof(marks));
    memset(keyState, 0, sizeof(keyState));
    row = 0; col = 0; kbIdx = 0;
    won = false; over = false; onlineOk = false; wifiPhase = 0; overWait = 0;

    dayBucketCache = (uint32_t)(millis() / 86400000UL) + 1;
    if (net::isClockSynced()) {
      dayBucketCache = (uint32_t)(time(nullptr) / 86400L);
    }

    // Immediate playable local target so UI starts at 60 FPS with zero Wi-Fi block!
    int idx = (int)((dayBucketCache ^ ctx.store.stats.totalPlayed ^ random(0, TARGET_COUNT)) % TARGET_COUNT);
    memcpy(target, TARGETS[idx], 6);

    if (net::isWifiConfigured(ctx.store.cfg)) {
      wifiPhase = 1;
      net::beginConnect(ctx.store.cfg);
      setBanner("WIFI CONNECTING... B:SKIP", 5000);
    } else {
      setBanner("LOCAL WORD BANK");
    }
  }
  void cleanup(AppContext& /*ctx*/) override {
    if (wifiPhase == 1) net::cancelConnect();
  }

  void submitGuess(AppContext& ctx) {
    if (col < 5) {
      setBanner("NEED 5 LETTERS!");
      ctx.cue(CueType::HIT);
      return;
    }
    if (!isKnownWord(grid[row])) {
      setBanner("NOT IN WORD LIST");
      ctx.cue(CueType::HIT, 160, 80);
      return;
    }

    int counts[26] = {};
    for (int i = 0; i < 5; i++) counts[target[i] - 'A']++;

    int exact = 0;
    for (int i = 0; i < 5; i++) {
      if (grid[row][i] == target[i]) {
        marks[row][i] = 3;
        counts[grid[row][i] - 'A']--;
        keyState[grid[row][i] - 'A'] = 3;
        exact++;
      }
    }
    for (int i = 0; i < 5; i++) {
      if (marks[row][i] == 3) continue;
      int c = grid[row][i] - 'A';
      if (counts[c] > 0) {
        marks[row][i] = 2;
        counts[c]--;
        if (keyState[c] < 2) keyState[c] = 2;
      } else {
        marks[row][i] = 1;
        if (keyState[c] < 1) keyState[c] = 1;
      }
    }

    if (exact == 5) {
      won = true; over = true; overWait = millis();
      int32_t pts = (6 - row) * 200 + (onlineOk ? 200 : 100);
      setBanner("BRILLIANT!", 3000);
      ctx.awardTrophy(10); // LEXICON
      ctx.finishScore(pts, 35);
      return;
    }

    row++;
    col = 0;
    ctx.cue(CueType::SELECT, 160, 90);
    if (row >= MAX_ROWS) {
      over = true; overWait = millis();
      char msg[24];
      snprintf(msg, sizeof(msg), "WORD: %s", target);
      setBanner(msg, 4000);
      ctx.finishScore(50, 5);
    }
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (wifiPhase == 1) {
      if (ctx.in.pressedB() && col == 0 && row == 0) {
        net::cancelConnect();
        wifiPhase = 2;
        setBanner("OFFLINE WORD BANK");
        ctx.cue(CueType::BACK);
        return AppResult::RUNNING;
      }
      net::WifiConnState ws = net::pollConnect(4500);
      if (ws == net::WifiConnState::CONNECTED) {
        wifiPhase = 2;
        onlineOk = true;
        if (net::isClockSynced()) dayBucketCache = (uint32_t)(time(nullptr) / 86400L);
        if (row == 0 && col == 0) {
          char cached[6] = "";
          if (ctx.store.getCachedWord(dayBucketCache, cached)) {
            memcpy(target, cached, 6);
            setBanner("CACHED DAILY WORD");
          } else {
            String body;
            char fetched[6] = "";
            if (net::httpsGet("https://random-word-api.herokuapp.com/word?length=5", body, 2600) &&
                extractWord5(body, fetched)) {
              memcpy(target, fetched, 6);
              ctx.store.setCachedWord(dayBucketCache, target);
              setBanner("LIVE ONLINE WORD!");
            } else {
              setBanner("ONLINE DICT READY");
            }
          }
        } else {
          setBanner("ONLINE DICT READY");
        }
      } else if (ws == net::WifiConnState::FAILED) {
        wifiPhase = 2;
        setBanner("OFFLINE WORD BANK");
      }
    }

    if (over) {
      if ((millis() - overWait) > 1200 && (ctx.in.pressedA() || ctx.in.pressedB())) {
        return AppResult::GAME_OVER;
      }
      return AppResult::RUNNING;
    }

    Input& in = ctx.in;
    int8_t dx = in.dirPressedX();
    int8_t dy = in.dirPressedY();
    if (dx == 0 && in.repX(1)) dx = 1;
    if (dx == 0 && in.repX(-1)) dx = -1;

    if (dx != 0) { kbIdx = (kbIdx + (dx > 0 ? 1 : 27)) % 28; ctx.cue(CueType::MOVE); }
    if (dy != 0) { kbIdx = (kbIdx + (dy > 0 ? 10 : 18)) % 28; ctx.cue(CueType::MOVE); }

    if (in.pressedB()) {
      if (col > 0) {
        col--;
        grid[row][col] = 0;
        ctx.cue(CueType::BACK);
      }
    }

    if (in.pressedA()) {
      if (kbIdx < 26) {
        if (col < 5) {
          grid[row][col++] = (char)('A' + kbIdx);
          grid[row][col] = 0;
          ctx.cue(CueType::SELECT);
          if (col == 5) kbIdx = 26; // Auto-jump cursor to GO for crisp UX!
        } else {
          submitGuess(ctx);
        }
      } else if (kbIdx == 26) {
        submitGuess(ctx);
      } else {
        if (col > 0) { col--; grid[row][col] = 0; ctx.cue(CueType::BACK); }
      }
    }
    return AppResult::RUNNING;
  }

  static void drawChar3x5(Display& g, int x, int y, char c, uint8_t colIdx) {
    // 3x5 row-major MSB->LSB bitmaps (A..Z, > = Go arrow, < = Backspace arrow)
    static const uint16_t FONT3X5[28] = {
      0b010'101'111'101'101, 0b110'101'110'101'110, 0b011'100'100'100'011, 0b110'101'101'101'110, // A-D
      0b111'100'110'100'111, 0b111'100'110'100'100, 0b011'100'101'101'011, 0b101'101'111'101'101, // E-H
      0b111'010'010'010'111, 0b001'001'001'101'010, 0b101'101'110'101'101, 0b100'100'100'100'111, // I-L
      0b101'111'111'101'101, 0b110'101'101'101'101, 0b010'101'101'101'010, 0b110'101'110'100'100, // M-P
      0b010'101'101'111'001, 0b110'101'110'101'101, 0b011'100'010'001'110, 0b111'010'010'010'010, // Q-T
      0b101'101'101'101'111, 0b101'101'101'101'010, 0b101'101'111'111'101, 0b101'101'010'101'101, // U-X
      0b101'101'010'010'010, 0b111'001'010'100'111,                                               // Y-Z
      0b100'110'111'110'100, 0b001'011'111'011'001                                                // >, <
    };
    int idx = (c >= 'A' && c <= 'Z') ? (c - 'A') : ((c == '>') ? 26 : 27);
    uint16_t bits = FONT3X5[idx];
    for (int ry = 0; ry < 5; ry++) {
      for (int rx = 0; rx < 3; rx++) {
        int bit = 14 - (ry * 3 + rx);
        if ((bits >> bit) & 1) g.cfbPixel(x + rx, y + ry, colIdx);
      }
    }
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(W_BG);

    // 6x5 Wordle Grid centered at top
    for (int r = 0; r < MAX_ROWS; r++) {
      for (int c = 0; c < 5; c++) {
        int tx = 44 + c * 15, ty = 12 + r * 11;
        uint8_t mk = marks[r][c];
        uint8_t bg = (mk == 3) ? W_GREEN : ((mk == 2) ? W_GOLD : ((mk == 1) ? W_MISS : W_CARD));
        g.cfbRect(tx, ty, 13, 9, bg);
        g.cfbFrame(tx, ty, 13, 9, (r == row && c == col && !over) ? W_CYAN : (mk ? bg : W_BDR));
        if (grid[r][c]) {
          drawChar3x5(g, tx + 5, ty + 2, grid[r][c], W_WHITE);
        }
      }
    }

    // On-screen A-Z + GO + DEL Matrix Tracker (10 per row, clean spacing)
    for (int k = 0; k < 28; k++) {
      int kr = k / 10, kc = k % 10;
      int kx = 5 + kc * 15, ky = 80 + kr * 9;
      uint8_t st = (k < 26) ? keyState[k] : 0;
      uint8_t kbg = (st == 3) ? W_GREEN : ((st == 2) ? W_GOLD : ((st == 1) ? W_MISS : W_CARD));
      if (k == 26) kbg = W_GREEN;
      if (k == 27) kbg = W_RED;
      g.cfbRect(kx, ky, 13, 8, kbg);
      if (k == kbIdx) g.cfbFrame(kx, ky, 13, 8, W_WHITE);
      char ch = (k < 26) ? (char)('A' + k) : ((k == 26) ? '>' : '<');
      drawChar3x5(g, kx + 5, ky + 1, ch, (k == kbIdx || k >= 26 || st >= 2) ? W_WHITE : W_CYAN);
    }

    bool showBanner = (statusUntil > millis());
    g.flushCfb(pal, 16,
               showBanner ? statusMsg : (onlineOk ? "ONLINE WORDLE" : "LOCAL WORDLE"),
               over ? "A/B:END" : "B:DEL",
               &ctx.juice);
  }
};

const char* const WordleGame::TARGETS[] = {
  "ABOUT","ABOVE","ACTOR","ACUTE","ADMIT","ADOPT","ADULT","AFTER","AGAIN","AGENT",
  "AGREE","AHEAD","ALARM","ALBUM","ALERT","ALIKE","ALIVE","ALLOW","ALONE","ALONG",
  "ALTER","AMONG","ANGER","ANGLE","ANGRY","APART","APPLE","APPLY","ARENA","ARGUE",
  "ARISE","ARRAY","ASIDE","ASSET","AUDIO","AUDIT","AVOID","AWARD","AWARE","BADLY",
  "BAKER","BASES","BASIC","BASIS","BEACH","BEGAN","BEGIN","BEGUN","BEING","BELOW",
  "BENCH","BILLY","BIRTH","BLACK","BLAME","BLIND","BLOCK","BLOOD","BOARD","BOOST",
  "BOOTH","BOUND","BRAIN","BRAND","BREAD","BREAK","BREED","BRIEF","BRING","BROAD",
  "BROKE","BROWN","BUILD","BUILT","BUYER","CABLE","CALIF","CARRY","CATCH","CAUSE",
  "CHAIN","CHAIR","CHART","CHASE","CHEAP","CHECK","CHEST","CHIEF","CHILD","CHINA",
  "CHOSE","CIVIL","CLAIM","CLASS","CLEAN","CLEAR","CLICK","CLOCK","CLOSE","COACH",
  "COAST","COULD","COUNT","COURT","COVER","CRAFT","CRANE","CRASH","CREAM","CRIME",
  "CROSS","CROWD","CROWN","CURVE","CYCLE","DAILY","DANCE","DATED","DEALT","DEATH",
  "DEBUT","DELAY","DEPTH","DOING","DOUBT","DOZEN","DRAFT","DRAMA","DRAWN","DREAM",
  "DRESS","DRINK","DRIVE","DROVE","DYING","EAGER","EARLY","EARTH","EIGHT","ELITE",
  "EMPTY","ENEMY","ENJOY","ENTER","ENTRY","EQUAL","ERROR","EVENT","EVERY","EXACT"
};
const int WordleGame::TARGET_COUNT = (int)(sizeof(WordleGame::TARGETS) / sizeof(WordleGame::TARGETS[0]));

const char* const WordleGame::EXTRA_VALID[] = {
  "ADIEU","CRATE","SLATE","STARE","TRACE",
  "EXIST","EXTRA","FAITH","FALSE","FAULT","FIBER","FIELD","FIFTH","FIFTY","FIGHT",
  "FINAL","FIRST","FIXED","FLASH","FLEET","FLOOR","FLUID","FOCUS","FORCE","FORTH",
  "FORTY","FORUM","FOUND","FRAME","FRANK","FRAUD","FRESH","FRONT","FRUIT","FULLY",
  "FUNNY","GIANT","GIVEN","GLASS","GLOBE","GOING","GRACE","GRADE","GRAND","GRANT",
  "GRASS","GREAT","GREEN","GROSS","GROUP","GROWN","GUARD","GUESS","GUEST","GUIDE",
  "HAPPY","HARRY","HEART","HEAVY","HENCE","HENRY","HORSE","HOTEL","HOUSE","HUMAN",
  "IDEAL","IMAGE","INDEX","INNER","INPUT","ISSUE","JAPAN","JIMMY","JOINT","JONES",
  "JUDGE","KNOWN","LABEL","LARGE","LASER","LATER","LAUGH","LAYER","LEARN","LEASE",
  "LEAST","LEAVE","LEGAL","LEVEL","LEWIS","LIGHT","LIMIT","LINKS","LIVES","LOCAL",
  "LOGIC","LOOSE","LOWER","LUCKY","LUNCH","LYING","MAGIC","MAJOR","MAKER","MARCH",
  "MARIA","MATCH","MAYBE","MAYOR","MEANT","MEDIA","METAL","MIGHT","MINOR","MINUS",
  "MIXED","MODEL","MONEY","MONTH","MORAL","MOTOR","MOUNT","MOUSE","MOUTH","MOVIE",
  "MUSIC","NEEDS","NEVER","NEWLY","NIGHT","NOISE","NORTH","NOTED","NOVEL","NURSE",
  "OCCUR","OCEAN","OFFER","OFTEN","ORDER","OTHER","OUGHT","PAINT","PANEL","PAPER",
  "PARTY","PEACE","PETER","PHASE","PHONE","PHOTO","PIECE","PILOT","PITCH","PLACE",
  "PLAIN","PLANE","PLANT","PLATE","POINT","POUND","POWER","PRESS","PRICE","PRIDE",
  "PRIME","PRINT","PRIOR","PRIZE","PROOF","PROUD","PROVE","QUEEN","QUICK","QUIET",
  "QUITE","RADIO","RAISE","RANGE","RAPID","RATIO","REACH","REACT","READY","REFER",
  "RIGHT","RIVAL","RIVER","ROBIN","ROGER","ROMAN","ROUGH","ROUND","ROUTE","ROYAL",
  "RURAL","SCALE","SCENE","SCOPE","SCORE","SENSE","SERVE","SEVEN","SHALL","SHAPE",
  "SHARE","SHARP","SHEET","SHELF","SHELL","SHIFT","SHIRT","SHOCK","SHOOT","SHORT",
  "SHOWN","SIGHT","SINCE","SIXTH","SIXTY","SIZED","SKILL","SLEEP","SLIDE","SMALL",
  "SMART","SMILE","SMITH","SMOKE","SOLID","SOLVE","SORRY","SOUND","SOUTH","SPACE",
  "SPARE","SPEAK","SPEED","SPEND","SPENT","SPLIT","SPOKE","SPORT","STAFF","STAGE",
  "STAKE","STAND","START","STATE","STEAM","STEEL","STICK","STILL","STOCK","STONE",
  "STOOD","STORE","STORM","STORY","STRIP","STUCK","STUDY","STUFF","STYLE","SUGAR",
  "SUITE","SUPER","SWEET","TABLE","TAKEN","TASTE","TAXES","TEACH","TEETH","TERRY",
  "TEXAS","THANK","THEFT","THEIR","THEME","THERE","THESE","THICK","THING","THINK",
  "THIRD","THOSE","THREE","THREW","THROW","TIGHT","TIMES","TIRED","TITLE","TODAY",
  "TOPIC","TOTAL","TOUCH","TOUGH","TOWER","TRACK","TRADE","TRAIN","TREAT","TREND",
  "TRIAL","TRIED","TRIES","TRUCK","TRULY","TRUST","TRUTH","TWICE","UNDER","UNDUE",
  "UNION","UNITY","UNTIL","UPPER","UPSET","URBAN","USAGE","USUAL","VALID","VALUE",
  "VIDEO","VIRUS","VISIT","VITAL","VOICE","WASTE","WATCH","WATER","WHEEL","WHERE",
  "WHICH","WHILE","WHITE","WHOLE","WHOSE","WOMAN","WOMEN","WORLD","WORRY","WORSE",
  "WORST","WORTH","WOULD","WOUND","WRITE","WRONG","WROTE","YIELD","YOUNG","YOUTH",
  "AMBER","ANIME","APRON","AROMA","ATLAS","ATTIC","AZURE","BADGE","BAGEL","BALMY",
  "BANJO","BARGE","BASIL","BATON","BAYOU","BEAST","BERRY","BINGE","BISON","BLAZE",
  "BLIMP","BLINK","BLISS","BLITZ","BLOAT","BLOND","BLOOM","BLOWN","BLUFF","BLUNT",
  "BOAST","BONUS","BOOZE","BORAX","BOXER","BRAID","BRAKE","BRASH","BRASS","BRAVE",
  "BRAVO","BRAWL","BRIAR","BRICK","BRIDE","BRINE","BRINK","BRISK","BROIL","BROOD",
  "BROOK","BROOM","BRUSH","BUDDY","BUGGY","BUGLE","BULGE","BUMPY","BUNCH","BUNNY",
  "BURNT","BURST","CABIN","CACAO","CACHE","CACTI","CADET","CAMEL","CAMEO","CANDY",
  "CANOE","CANON","CAPER","CARGO","CAROL","CARVE","CATER","CEDAR","CHAFE","CHAFF",
  "CHALK","CHAMP","CHANT","CHAOS","CHARD","CHARM","CHASM","CHEEK","CHEER","CHESS",
  "CHICK","CHIDE","CHILI","CHILL","CHIME","CHIMP","CHIRP","CHOCK","CHOIR","CHOKE",
  "CHORD","CHORE","CHUCK","CHUMP","CHUNK","CHURN","CIDER","CIGAR","CINCH","CIRCA",
  "CIVIC","CLACK","CLAMP","CLANG","CLANK","CLASH","CLASP","CLEFT","CLERK","CRISP"
};
const int WordleGame::EXTRA_COUNT = (int)(sizeof(WordleGame::EXTRA_VALID) / sizeof(WordleGame::EXTRA_VALID[0]));

IApp* createWordleGame() { return new WordleGame(); }
