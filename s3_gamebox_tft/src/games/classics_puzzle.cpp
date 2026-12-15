#include "classics_all.h"
#include "../hw/display.h"
#include "../hw/input.h"
#include "../core/storage.h"
#include "../gfx/colors.h"
#include "../gfx/assets.h"
#include <Arduino.h>
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

// =====================================================================
//  7. TETRIS HD (160x108 BEVELED 5x5 BLOCKS, 7-BAG, HOLD, NEXT, GHOST)
// =====================================================================
class TetrisGame : public IApp {
public:
  static constexpr int W = 10, H = 18;
  uint8_t board[H][W] = {};
  uint8_t bag[7] = {0,1,2,3,4,5,6}, bagIdx = 7;
  int curType = 0, nextType = 0, rot = 0, cx = 3, cy = 0, holdType = -1;
  int linesCleared = 0;
  bool holdUsed = false;
  float dropTmr = 0.0f, lockTmr = 0.0f;
  int32_t score = 0;

  static uint16_t shapeMask(int t, int r) {
    static const uint16_t P[7][4] = {
      {0x0F00,0x2222,0x00F0,0x4444}, // I
      {0x6600,0x6600,0x6600,0x6600}, // O
      {0x4E00,0x4640,0x0E40,0x4C40}, // T
      {0x6C00,0x4620,0x06C0,0x8C40}, // S
      {0xC600,0x2640,0x0C60,0x4C80}, // Z
      {0x8E00,0x6440,0x0E20,0x44C0}, // J
      {0x2E00,0x4460,0x0E80,0xC440}  // L
    };
    return P[t][r & 3];
  }
  static uint8_t pieceColor(int t) {
    static const uint8_t C[7] = { C_CYAN, C_YELLOW, C_MAGENTA, C_LIME, C_RED, C_BLUE, C_ORANGE };
    return C[t % 7];
  }
  bool fits(int t, int r, int px, int py) const {
    uint16_t m = shapeMask(t, r);
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
      if ((m >> (15 - (j * 4 + i))) & 1) {
        int gx = px + i, gy = py + j;
        if (gx < 0 || gx >= W || gy >= H) return false;
        if (gy >= 0 && board[gy][gx]) return false;
      }
    }
    return true;
  }
  int nextFromBag() {
    if (bagIdx >= 7) {
      for (int i = 0; i < 7; i++) bag[i] = (uint8_t)i;
      for (int i = 6; i > 0; i--) std::swap(bag[i], bag[random(0, i + 1)]);
      bagIdx = 0;
    }
    return bag[bagIdx++];
  }
  bool spawnPiece(int t = -1) {
    if (t >= 0) {
      curType = t;
    } else {
      curType = nextType;
      nextType = nextFromBag();
    }
    rot = 0; cx = 3; cy = -1; holdUsed = false; lockTmr = 0.0f;
    return fits(curType, rot, cx, cy);
  }
  void lockAndClear(AppContext& ctx) {
    uint16_t m = shapeMask(curType, rot);
    uint8_t col = pieceColor(curType);
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++)
      if ((m >> (15 - (j * 4 + i))) & 1 && cy + j >= 0) board[cy + j][cx + i] = col;
    int cleared = 0;
    for (int r = H - 1; r >= 0; r--) {
      bool full = true;
      for (int c = 0; c < W; c++) if (!board[r][c]) { full = false; break; }
      if (full) {
        cleared++;
        for (int k = r; k > 0; k--) memcpy(board[k], board[k - 1], W);
        memset(board[0], 0, W);
        r++;
      }
    }
    if (cleared) {
      linesCleared += cleared;
      score += cleared * cleared * 100;
      ctx.cue(cleared >= 4 ? CueType::POWERUP : CueType::SCORE);
    } else ctx.cue(CueType::MOVE);
  }
  void init(AppContext& /*ctx*/) override {
    memset(board, 0, sizeof(board)); bagIdx = 7; holdType = -1; score = 0; linesCleared = 0; dropTmr = 0;
    nextType = nextFromBag();
    spawnPiece();
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.dirPressedX() != 0 || ctx.in.repX(1) || ctx.in.repX(-1)) {
      int dx = ctx.in.dirPressedX() != 0 ? ctx.in.dirPressedX() : (ctx.in.repX(1) ? 1 : -1);
      if (fits(curType, rot, cx + dx, cy)) { cx += dx; lockTmr = 0.0f; }
    }
    if (ctx.in.pressedA()) {
      int nr = (rot + 1) & 3;
      if (fits(curType, nr, cx, cy)) { rot = nr; lockTmr = 0.0f; }
      else if (fits(curType, nr, cx - 1, cy)) { cx--; rot = nr; }
      else if (fits(curType, nr, cx + 1, cy)) { cx++; rot = nr; }
    }
    if (ctx.in.pressedB() && !holdUsed) {
      int tmp = holdType; holdType = curType;
      if (!spawnPiece(tmp)) { ctx.finishScore(score, (uint16_t)(score / 50)); return AppResult::GAME_OVER; }
      holdUsed = true;
    }
    if (ctx.in.dirPressedY() < 0) { // Hard Drop!
      while (fits(curType, rot, cx, cy + 1)) { cy++; score += 2; }
      lockAndClear(ctx);
      if (!spawnPiece()) {
        if (score >= 1000) ctx.awardTrophy(3);
        ctx.finishScore(score, (uint16_t)(score / 50)); return AppResult::GAME_OVER;
      }
      return AppResult::RUNNING;
    }
    float fallInt = (ctx.in.joyY() > 0) ? 0.05f : std::max(0.14f, 0.55f - score * 0.00012f);
    dropTmr += dt;
    if (dropTmr >= fallInt) {
      dropTmr = 0.0f;
      if (fits(curType, rot, cx, cy + 1)) { cy++; lockTmr = 0.0f; }
    }
    if (!fits(curType, rot, cx, cy + 1)) {
      lockTmr += dt;
      if (lockTmr >= 0.42f) {
        lockAndClear(ctx);
        if (!spawnPiece()) {
          if (score >= 1000) ctx.awardTrophy(3);
          ctx.finishScore(score, (uint16_t)(score / 50)); return AppResult::GAME_OVER;
        }
      }
    }
    return AppResult::RUNNING;
  }
  static void drawBevelCell(Display& g, int px, int py, uint8_t col) {
    g.cfbRect(px, py, 5, 5, col);
    g.cfbRect(px, py, 4, 1, C_WHITE);
    g.cfbRect(px, py, 1, 4, C_WHITE);
    g.cfbRect(px + 1, py + 4, 4, 1, C_DKGRAY);
    g.cfbRect(px + 4, py + 1, 1, 4, C_DKGRAY);
  }
  static void drawMiniPiece(Display& g, int ox, int oy, int type) {
    if (type < 0) return;
    uint16_t m = shapeMask(type, 0);
    uint8_t col = pieceColor(type);
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
      if ((m >> (15 - (j * 4 + i))) & 1) {
        int px = ox + i * 5, py = oy + j * 5;
        g.cfbRect(px, py, 4, 4, col);
        g.cfbPixel(px, py, C_WHITE);
      }
    }
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(C_BG);
    const int BX = 55, BY = 11;
    // Playfield frame + subtle dark grid dots
    g.cfbFrame(BX - 1, BY - 1, W * 5 + 2, H * 5 + 2, C_CYAN);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
      if (board[y][x]) drawBevelCell(g, BX + x * 5, BY + y * 5, board[y][x]);
      else if ((x & 1) && (y & 1)) g.cfbPixel(BX + x * 5 + 2, BY + y * 5 + 2, C_DKGRAY);
    }
    // Ghost shadow + Active piece
    int gy = cy; while (fits(curType, rot, cx, gy + 1)) gy++;
    uint16_t m = shapeMask(curType, rot);
    uint8_t col = pieceColor(curType);
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) if ((m >> (15 - (j * 4 + i))) & 1) {
      if (gy + j >= 0) g.cfbFrame(BX + (cx + i) * 5, BY + (gy + j) * 5, 5, 5, C_DKGRAY);
      if (cy + j >= 0) drawBevelCell(g, BX + (cx + i) * 5, BY + (cy + j) * 5, col);
    }
    // HOLD Box (left) & NEXT Box (right)
    g.cfbFrame(12, 20, 32, 30, holdUsed ? C_DKGRAY : C_GRAY);
    drawMiniPiece(g, 18, 26, holdType);
    g.cfbFrame(116, 20, 32, 30, C_CYAN);
    drawMiniPiece(g, 122, 26, nextType);
    // Line meter dots on left
    for (int i = 0; i < std::min(12, linesCleared); i++) {
      g.cfbRect(14 + (i % 4) * 7, 60 + (i / 4) * 5, 5, 3, C_GOLD);
    }

    char hudL[24], hudR[24];
    snprintf(hudL, sizeof(hudL), "SCR:%ld  L:%d", (long)score, linesCleared);
    snprintf(hudR, sizeof(hudR), "HLD/NXT  A:Rot B:Hld");
    g.flushCfb(PAL16, 16, hudL, hudR, &ctx.juice);
  }
};

// =====================================================================
//  13. SIMON SAYS (VISUAL COLOR QUADRANTS)
// =====================================================================
class SimonGame : public IApp {
public:
  uint8_t seq[48] = {}; int len = 1, showIdx = 0, playIdx = 0;
  bool showing = true; float stepT = 0.0f; int lit = -1;
  void init(AppContext& /*ctx*/) override {
    len = 1; seq[0] = (uint8_t)random(0, 4); showIdx = 0; playIdx = 0; showing = true; stepT = 0.45f; lit = seq[0];
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (showing) {
      stepT -= dt;
      if (stepT <= 0.0f) {
        if (lit >= 0) { lit = -1; stepT = 0.18f; }
        else {
          showIdx++;
          if (showIdx >= len) { showing = false; playIdx = 0; }
          else { lit = seq[showIdx]; stepT = 0.40f; }
        }
      }
    } else {
      int dir = -1;
      if (ctx.in.dirPressedY() < 0) dir = 0;
      else if (ctx.in.dirPressedX() > 0) dir = 1;
      else if (ctx.in.dirPressedY() > 0) dir = 2;
      else if (ctx.in.dirPressedX() < 0) dir = 3;
      if (dir >= 0) {
        lit = dir;
        if (dir == seq[playIdx]) {
          playIdx++; ctx.cue(CueType::SELECT);
          if (playIdx >= len) {
            if (len < 48) seq[len++] = (uint8_t)random(0, 4);
            showing = true; showIdx = 0; lit = seq[0]; stepT = 0.50f; ctx.cue(CueType::WIN);
          }
        } else {
          ctx.finishScore((len - 1) * 50, (uint16_t)(len * 3)); return AppResult::GAME_OVER;
        }
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    static const int BX[4] = { 54, 72, 54, 36 }, BY[4] = { 10, 26, 42, 26 };
    static const uint8_t BC[4] = { C_GREEN, C_RED, C_YELLOW, C_CYAN };
    for (int i = 0; i < 4; i++) {
      g.setDrawColor(lit == i ? BC[i] : (uint8_t)C_DKGRAY);
      g.drawBox(BX[i] + 1, BY[i] + 1, 18, 12);
      g.setDrawColor(lit == i ? (uint8_t)C_WHITE : BC[i]);
      g.drawFrame(BX[i], BY[i], 20, 14);
    }
    char sb[24]; snprintf(sb, sizeof(sb), "SIMON LV:%d", len);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.setDrawColor(C_CYAN); g.drawStr(showing ? 84 : 74, 7, showing ? "WATCH..." : "YOUR TURN");
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  16. 2048 (CRC32 NVS AUTO-SAVE)
// =====================================================================
class Game2048 : public IApp {
public:
  struct Save { uint16_t b[4][4]; uint32_t score; };
  static constexpr uint32_t MAGIC = 0x32303438UL;
  Save s = {};
  void spawnTile() {
    int empty[16], cnt = 0;
    for (int i = 0; i < 16; i++) if (s.b[i / 4][i % 4] == 0) empty[cnt++] = i;
    if (cnt) { int p = empty[random(0, cnt)]; s.b[p / 4][p % 4] = (random(0, 10) == 0) ? 4 : 2; }
  }
  void init(AppContext& ctx) override {
    if (!ctx.store.loadBlobCrc("sv_2048", MAGIC, 1, s)) {
      memset(&s, 0, sizeof(s)); spawnTile(); spawnTile();
    }
  }
  bool slideDir(int dx, int dy) {
    bool moved = false;
    for (int k = 0; k < 4; k++) {
      int line[4];
      for (int i = 0; i < 4; i++) {
        int r = (dy > 0) ? (3 - i) : ((dy < 0) ? i : k);
        int c = (dx > 0) ? (3 - i) : ((dx < 0) ? i : k);
        line[i] = s.b[r][c];
      }
      int out[4] = {}, w = 0; bool mergedLast = false;
      for (int i = 0; i < 4; i++) if (line[i]) {
        if (w > 0 && out[w - 1] == line[i] && !mergedLast) {
          out[w - 1] *= 2; s.score += out[w - 1]; mergedLast = true; moved = true;
        } else { out[w++] = line[i]; mergedLast = false; }
      }
      for (int i = 0; i < 4; i++) {
        int r = (dy > 0) ? (3 - i) : ((dy < 0) ? i : k);
        int c = (dx > 0) ? (3 - i) : ((dx < 0) ? i : k);
        if (s.b[r][c] != out[i]) moved = true;
        s.b[r][c] = (uint16_t)out[i];
      }
    }
    return moved;
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    int dx = ctx.in.dirPressedX(), dy = ctx.in.dirPressedY();
    if (dx || dy) {
      if (slideDir(dx, dy)) {
        spawnTile(); ctx.store.saveBlobCrc("sv_2048", MAGIC, 1, s); ctx.cue(CueType::MOVE);
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (s.b[r][c] >= 512) ctx.awardTrophy(12);
      }
    }
    if (ctx.in.pressedB()) {
      memset(&s, 0, sizeof(s)); spawnTile(); spawnTile();
      ctx.store.saveBlobCrc("sv_2048", MAGIC, 1, s);
    }
    bool canMove = false;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
      if (!s.b[r][c] || (r < 3 && s.b[r][c] == s.b[r + 1][c]) || (c < 3 && s.b[r][c] == s.b[r][c + 1])) canMove = true;
    }
    if (!canMove) { ctx.store.clearBlob("sv_2048"); ctx.finishScore((int32_t)s.score, 25); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    static const uint16_t TIER_BG[12] = {
      col::CARD,          rgb565(34, 72, 118),  rgb565(22, 118, 138), rgb565(216, 118, 28),
      rgb565(218, 72, 46),rgb565(204, 42, 84),  rgb565(172, 46, 178), rgb565(224, 172, 34),
      rgb565(242, 200, 52),col::CYAN,           col::GOLD,            col::WHITE
    };
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
      uint16_t v = s.b[r][c];
      int tier = v ? std::min(11, (int)__builtin_ctz(v)) : 0;
      uint16_t bg = TIER_BG[tier];
      int rx = 74 + c * 44, ry = 36 + r * 44;
      g.hdRoundRect(rx, ry, 40, 40, 6, bg);
      g.hdFrame(rx, ry, 40, 40, 6, v ? col::BORDER : col::SURFACE);
      if (v) {
        g.hdHLine(rx + 6, ry + 1, 28, shade565(bg, 45));
        char b[8]; snprintf(b, sizeof(b), "%u", v);
        uint16_t fg = (tier >= 7) ? col::BG_VOID : col::WHITE;
        g.hdText(rx + 20, ry + 25, (v >= 1000) ? 0 : 1, fg, b, true, tier < 7);
      }
    }
    char sb[32]; snprintf(sb, sizeof(sb), "SCORE %lu   B:Reset", (unsigned long)s.score);
    g.hdText(160, 230, 0, col::GOLD, sb, true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  23, 25, 26, 30 STRATEGY & CRC PUZZLE SUITE (MINES, 15-PUZZLE, SUDOKU, SOKOBAN)
// =====================================================================
class MinesweeperGame : public IApp {
public:
  static constexpr int GW = 10, GH = 8;
  uint8_t mines[GH][GW] = {}, state[GH][GW] = {}; // state: 0=hidden, 1=open, 2=flag
  int cx = 4, cy = 3; bool seeded = false;
  void seed(int sx, int sy) {
    memset(mines, 0, sizeof(mines));
    for (int m = 0; m < 12; ) {
      int x = (int)random(0, GW), y = (int)random(0, GH);
      if (!mines[y][x] && (abs(x - sx) > 1 || abs(y - sy) > 1)) { mines[y][x] = 1; m++; }
    }
    seeded = true;
  }
  void reveal(int x, int y) {
    if (x < 0 || x >= GW || y < 0 || y >= GH || state[y][x] == 1) return;
    state[y][x] = 1;
    int adj = 0;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
      if (x + dx >= 0 && x + dx < GW && y + dy >= 0 && y + dy < GH && mines[y + dy][x + dx]) adj++;
    if (adj == 0) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) reveal(x + dx, y + dy);
  }
  void init(AppContext& /*ctx*/) override { memset(mines, 0, sizeof(mines)); memset(state, 0, sizeof(state)); cx = 4; cy = 3; seeded = false; }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    cx = constrain(cx + ctx.in.dirPressedX(), 0, GW - 1);
    cy = constrain(cy + ctx.in.dirPressedY(), 0, GH - 1);
    if (ctx.in.pressedB() && state[cy][cx] != 1) { state[cy][cx] = (state[cy][cx] == 2) ? 0 : 2; ctx.cue(CueType::MOVE); }
    if (ctx.in.pressedA()) {
      if (!seeded) seed(cx, cy);
      if (mines[cy][cx]) { ctx.finishScore(40, 5); return AppResult::GAME_OVER; }
      reveal(cx, cy); ctx.cue(CueType::SELECT);
      int hiddenSafe = 0;
      for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) if (!mines[y][x] && state[y][x] != 1) hiddenSafe++;
      if (hiddenSafe == 0) { ctx.finishScore(400, 30); return AppResult::GAME_OVER; }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    static const uint16_t NUM_COL[9] = {
      col::MUTED, col::CYAN, col::GREEN, col::RED, rgb565(180, 96, 255), col::GOLD, col::ORANGE, col::WHITE, rgb565(255, 110, 180)
    };
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    int flags = 0;
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
      if (state[y][x] == 2) flags++;
      int rx = 60 + x * 20, ry = 36 + y * 22;
      bool open = (state[y][x] == 1);
      g.hdRoundRect(rx, ry, 18, 20, 3, open ? col::BG_VOID : col::SURFACE);
      g.hdFrame(rx, ry, 18, 20, 3, (x == cx && y == cy) ? col::CYAN : (open ? col::CARD : col::BORDER));
      if (!open) g.hdHLine(rx + 3, ry + 1, 12, col::RIM_DIM);
      if (state[y][x] == 2) g.hdText(rx + 9, ry + 15, 0, col::RED, "F", true);
      else if (open) {
        int adj = 0;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
          if (x + dx >= 0 && x + dx < GW && y + dy >= 0 && y + dy < GH && mines[y + dy][x + dx]) adj++;
        if (adj) { char nb[12]; snprintf(nb, sizeof(nb), "%d", adj); g.hdText(rx + 9, ry + 15, 0, NUM_COL[std::min(8, adj)], nb, true); }
      }
    }
    char hud[48];
    snprintf(hud, sizeof(hud), "MINES:12  FLAG:%d  A:Dig B:Flg", flags);
    g.hdText(160, 228, 0, col::GOLD, hud, true);
    g.hdFlush(true, &ctx.juice);
  }
};

class Puzzle15Game : public IApp {
public:
  struct Save { uint8_t b[16]; uint32_t moves; };
  static constexpr uint32_t MAGIC = 0x3135505AUL;
  Save s = {};
  void init(AppContext& ctx) override {
    if (!ctx.store.loadBlobCrc("sv_15p", MAGIC, 1, s)) {
      for (int i = 0; i < 15; i++) s.b[i] = (uint8_t)(i + 1);
      s.b[15] = 0; s.moves = 0;
      int ez = 15;
      for (int k = 0; k < 120; k++) {
        int r = ez / 4, c = ez % 4, d = (int)random(0, 4);
        int nr = r + (d == 0 ? 1 : (d == 1 ? -1 : 0)), nc = c + (d == 2 ? 1 : (d == 3 ? -1 : 0));
        if (nr >= 0 && nr < 4 && nc >= 0 && nc < 4) { std::swap(s.b[ez], s.b[nr * 4 + nc]); ez = nr * 4 + nc; }
      }
    }
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    int dx = ctx.in.dirPressedX(), dy = ctx.in.dirPressedY();
    if (dx || dy) {
      int ez = 0; while (ez < 16 && s.b[ez] != 0) ez++;
      int r = ez / 4 - dy, c = ez % 4 - dx;
      if (r >= 0 && r < 4 && c >= 0 && c < 4) {
        std::swap(s.b[ez], s.b[r * 4 + c]); s.moves++;
        ctx.store.saveBlobCrc("sv_15p", MAGIC, 1, s);
        ctx.cue(CueType::MOVE);
        bool win = (s.b[15] == 0);
        for (int i = 0; i < 15; i++) if (s.b[i] != i + 1) win = false;
        if (win) { ctx.store.clearBlob("sv_15p"); ctx.finishScore(std::max<int32_t>(100, 1000 - (int32_t)s.moves * 8), 30); return AppResult::GAME_OVER; }
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    for (int i = 0; i < 16; i++) if (s.b[i]) {
      int rx = 74 + (i % 4) * 44, ry = 36 + (i / 4) * 44;
      g.hdRoundRect(rx, ry, 40, 40, 6, s.b[i] == i + 1 ? col::CYAN_DIM : col::SURFACE);
      g.hdFrame(rx, ry, 40, 40, 6, col::CYAN);
      char tb[4]; snprintf(tb, sizeof(tb), "%u", s.b[i]);
      g.hdText(rx + 20, ry + 25, 2, col::WHITE, tb, true);
    }
    char sb[24]; snprintf(sb, sizeof(sb), "MOVES: %lu", (unsigned long)s.moves);
    g.hdText(160, 228, 0, col::GOLD, sb, true);
    g.hdFlush(true, &ctx.juice);
  }
};

class Sudoku6Game : public IApp {
public:
  struct Save { uint8_t b[36]; uint8_t fixed[36]; uint8_t cx, cy; };
  static constexpr uint32_t MAGIC = 0x53554436UL;
  Save s = {};
  void init(AppContext& ctx) override {
    if (!ctx.store.loadBlobCrc("sv_sud", MAGIC, 1, s)) {
      static const uint8_t PUZ[36] = {
        1,0,3,4,0,6, 4,5,0,1,2,0, 2,3,0,5,6,1, 5,0,1,2,0,4, 0,1,2,0,4,5, 6,4,0,3,0,2
      };
      for (int i = 0; i < 36; i++) { s.b[i] = PUZ[i]; s.fixed[i] = PUZ[i] ? 1 : 0; }
      s.cx = 1; s.cy = 0;
    }
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    s.cx = (uint8_t)constrain((int)s.cx + ctx.in.dirPressedX(), 0, 5);
    s.cy = (uint8_t)constrain((int)s.cy + ctx.in.dirPressedY(), 0, 5);
    int idx = s.cy * 6 + s.cx;
    if (!s.fixed[idx]) {
      if (ctx.in.pressedA()) { s.b[idx] = (uint8_t)((s.b[idx] % 6) + 1); ctx.store.saveBlobCrc("sv_sud", MAGIC, 1, s); ctx.cue(CueType::SELECT); }
      if (ctx.in.pressedB()) { s.b[idx] = 0; ctx.store.saveBlobCrc("sv_sud", MAGIC, 1, s); ctx.cue(CueType::BACK); }
    }
    bool done = true;
    for (int i = 0; i < 36; i++) if (s.b[i] == 0) done = false;
    if (done) {
      bool valid = true;
      for (int k = 0; k < 6; k++) {
        uint8_t rm = 0, cm = 0;
        for (int i = 0; i < 6; i++) { rm |= (uint8_t)(1 << s.b[k * 6 + i]); cm |= (uint8_t)(1 << s.b[i * 6 + k]); }
        if (rm != 0x7E || cm != 0x7E) valid = false;
      }
      if (valid) { ctx.store.clearBlob("sv_sud"); ctx.awardTrophy(13); ctx.finishScore(500, 30); return AppResult::GAME_OVER; }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    for (int r = 0; r < 6; r++) for (int c = 0; c < 6; c++) {
      int rx = 68 + c * 30 + (c >= 3 ? 4 : 0), ry = 36 + r * 30 + (r == 2 || r == 4 ? 2 : 0);
      bool sel = (r == s.cy && c == s.cx);
      int idx = r * 6 + c;
      g.hdRoundRect(rx, ry, 28, 28, 4, s.fixed[idx] ? col::CARD : col::SURFACE);
      if (sel) g.hdFrame(rx, ry, 28, 28, 4, col::CYAN);
      if (s.b[idx]) { char vb[4]; snprintf(vb, sizeof(vb), "%u", s.b[idx]); g.hdText(rx + 14, ry + 20, 1, s.fixed[idx] ? col::MUTED : col::GOLD, vb, true); }
    }
    g.hdText(160, 230, 0, col::MUTED, "A:1..6  B:Clear (CRC Saved)", true);
    g.hdFlush(true, &ctx.juice);
  }
};

class SokobanGame : public IApp {
public:
  struct Save { uint8_t lvl; uint8_t b[64]; int8_t px, py; };
  static constexpr uint32_t MAGIC = 0x534F4B4FUL;
  Save s = {};
  void loadLvl(uint8_t l) {
    static const char* const L[3][8] = {
      { "########","#..T...#","#..B...#","###.###.","#..P...#","#..B.T.#","#......#","########" },
      { "########","#.T..T.#","#.B..B.#","#..##..#","#..P...#","#......#","#......#","########" },
      { "########","#T....T#","#.B..B.#","#..P...#","#.B..T.#","#......#","#......#","########" }
    };
    s.lvl = l % 3;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
      char ch = L[s.lvl][y][x];
      uint8_t v = (ch == '#') ? 1 : ((ch == 'T') ? 2 : ((ch == 'B') ? 4 : 0));
      if (ch == 'P') { s.px = (int8_t)x; s.py = (int8_t)y; }
      s.b[y * 8 + x] = v;
    }
  }
  void init(AppContext& ctx) override {
    if (!ctx.store.loadBlobCrc("sv_sok", MAGIC, 1, s)) loadLvl(0);
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) { loadLvl(s.lvl); ctx.store.saveBlobCrc("sv_sok", MAGIC, 1, s); }
    int dx = ctx.in.dirPressedX(), dy = ctx.in.dirPressedY();
    if (dx || dy) {
      int nx = s.px + dx, ny = s.py + dy;
      if (nx >= 0 && nx < 8 && ny >= 0 && ny < 8 && s.b[ny * 8 + nx] != 1) {
        if (s.b[ny * 8 + nx] & 4) {
          int bx = nx + dx, by = ny + dy;
          if (bx >= 0 && bx < 8 && by >= 0 && by < 8 && !(s.b[by * 8 + bx] & 5)) {
            s.b[ny * 8 + nx] &= (uint8_t)~4; s.b[by * 8 + bx] |= 4;
            s.px = (int8_t)nx; s.py = (int8_t)ny;
          }
        } else { s.px = (int8_t)nx; s.py = (int8_t)ny; }
        ctx.store.saveBlobCrc("sv_sok", MAGIC, 1, s);
      }
      int left = 0;
      for (int i = 0; i < 64; i++) if ((s.b[i] & 2) && !(s.b[i] & 4)) left++;
      if (left == 0) {
        ctx.cue(CueType::WIN);
        if (s.lvl >= 2) { ctx.store.clearBlob("sv_sok"); ctx.finishScore(450, 30); return AppResult::GAME_OVER; }
        loadLvl(s.lvl + 1); ctx.store.saveBlobCrc("sv_sok", MAGIC, 1, s);
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
      uint8_t v = s.b[y * 8 + x]; int rx = 74 + x * 22, ry = 36 + y * 22;
      if (v == 1) g.hdRect(rx, ry, 20, 20, col::BORDER);
      else if (v & 2) g.hdDisc(rx + 10, ry + 10, 4, col::GOLD);
      if (v & 4) g.hdRoundRect(rx + 2, ry + 2, 16, 16, 3, (v & 2) ? col::GREEN : col::ORANGE);
    }
    g.hdDisc(74 + s.px * 22 + 10, 36 + s.py * 22 + 10, 6, col::CYAN);
    char sb[24]; snprintf(sb, sizeof(sb), "LVL %d/3  B:Reset", s.lvl + 1);
    g.hdText(160, 228, 0, col::MUTED, sb, true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  31..49 REMAINING STRATEGY & PUZZLE GAMES
// =====================================================================
class Connect4Game : public IApp {
public:
  uint8_t b[6][7] = {}; int colCur = 3, turn = 1;
  bool checkWin(uint8_t p) const {
    for (int r = 0; r < 6; r++) for (int c = 0; c < 7; c++) if (b[r][c] == p) {
      int dirs[4][2] = {{1,0},{0,1},{1,1},{1,-1}};
      for (int k = 0; k < 4; k++) {
        int n = 1;
        for (int s = 1; s < 4; s++) {
          int nr = r + dirs[k][1] * s, nc = c + dirs[k][0] * s;
          if (nr >= 0 && nr < 6 && nc >= 0 && nc < 7 && b[nr][nc] == p) n++; else break;
        }
        if (n >= 4) return true;
      }
    }
    return false;
  }
  bool drop(int c, uint8_t p) {
    for (int r = 5; r >= 0; r--) if (!b[r][c]) { b[r][c] = p; return true; }
    return false;
  }
  void init(AppContext& /*ctx*/) override { memset(b, 0, sizeof(b)); colCur = 3; turn = 1; }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (turn == 2 && !ctx.in.p2.active) {
      int c = 3;
      for (int k = 0; k < 7; k++) if (!b[0][k]) { c = k; if (random(0, 2)) break; }
      drop(c, 2);
      if (checkWin(2)) { ctx.finishScore(40, 5); return AppResult::GAME_OVER; }
      turn = 1; return AppResult::RUNNING;
    }
    int dx = (turn == 2 && ctx.in.p2.active) ? ctx.in.p2.dx : ctx.in.dirPressedX();
    bool go = (turn == 2 && ctx.in.p2.active) ? ctx.in.p2.edgeA : ctx.in.pressedA();
    static uint32_t p2MoveCd = 0;
    if (turn == 2 && ctx.in.p2.active && dx != 0) {
      if (millis() - p2MoveCd > 160) { colCur = constrain(colCur + dx, 0, 6); p2MoveCd = millis(); }
    } else if (turn == 1 && dx != 0) colCur = constrain(colCur + dx, 0, 6);

    if (go && drop(colCur, (uint8_t)turn)) {
      ctx.cue(CueType::SELECT);
      if (checkWin((uint8_t)turn)) { ctx.finishScore(turn == 1 ? 300 : 100, 25); return AppResult::GAME_OVER; }
      turn = (turn == 1) ? 2 : 1;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    g.hdDisc(64 + colCur * 32, 42, 8, turn == 1 ? col::CYAN : col::RED);
    for (int r = 0; r < 6; r++) for (int c = 0; c < 7; c++) {
      g.hdDisc(64 + c * 32, 66 + r * 26, 10, b[r][c] == 1 ? col::CYAN : (b[r][c] == 2 ? col::RED : col::CARD));
    }
    g.hdFlush(true, &ctx.juice);
  }
};

class MemoryMatchGame : public IApp {
public:
  uint8_t cards[16] = {}, rev[16] = {}; int cx = 0, cy = 0, pick1 = -1, pick2 = -1;
  uint32_t flipBackAt = 0; int32_t score = 0; int pairs = 0;
  void init(AppContext& /*ctx*/) override {
    for (int i = 0; i < 16; i++) { cards[i] = (uint8_t)(i / 2); rev[i] = 0; }
    for (int i = 15; i > 0; i--) std::swap(cards[i], cards[random(0, i + 1)]);
    cx = cy = 0; pick1 = pick2 = -1; score = 0; pairs = 0;
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (flipBackAt && (int32_t)(millis() - flipBackAt) >= 0) {
      flipBackAt = 0; rev[pick1] = rev[pick2] = 0; pick1 = pick2 = -1;
    }
    cx = constrain(cx + ctx.in.dirPressedX(), 0, 3); cy = constrain(cy + ctx.in.dirPressedY(), 0, 3);
    if (ctx.in.pressedA() && !flipBackAt) {
      int idx = cy * 4 + cx;
      if (rev[idx] == 0) {
        rev[idx] = 1; ctx.cue(CueType::SELECT);
        if (pick1 < 0) pick1 = idx;
        else {
          pick2 = idx;
          if (cards[pick1] == cards[pick2]) {
            rev[pick1] = rev[pick2] = 2; pairs++; score += 60; pick1 = pick2 = -1; ctx.cue(CueType::WIN);
            if (pairs >= 8) { ctx.finishScore(score, 25); return AppResult::GAME_OVER; }
          } else flipBackAt = millis() + 650;
        }
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    for (int i = 0; i < 16; i++) {
      int rx = 74 + (i % 4) * 44, ry = 36 + (i / 4) * 44;
      g.hdRoundRect(rx, ry, 40, 40, 6, rev[i] ? PAL16[2 + cards[i]] : col::SURFACE);
      if (i == cy * 4 + cx) g.hdFrame(rx, ry, 40, 40, 6, col::WHITE);
      if (rev[i]) { char c[4]; snprintf(c, sizeof(c), "%c", 'A' + cards[i]); g.hdText(rx + 20, ry + 26, 2, col::BG_VOID, c, true, false); }
    }
    g.hdFlush(true, &ctx.juice);
  }
};

class TowerDefGame : public IApp {
public:
  // 3 Distinct Towers: 1=Pulse($25), 2=Frost Slow($35), 3=Heavy Cannon($50), Upgrade Lv2/Lv3!
  struct Slot { uint8_t type, lv; float cd; };
  Slot slots[5] = {}; int cur = 0, selType = 1, gold = 70, hp = 10, wave = 1;
  struct En { float x; int hp, maxHp; float slowT; bool active; };
  En ens[8] = {}; float waveT = 0.0f; int spawned = 0; int32_t score = 0;

  void init(AppContext& /*ctx*/) override {
    memset(slots, 0, sizeof(slots)); memset(ens, 0, sizeof(ens));
    cur = 0; selType = 1; gold = 70; hp = 10; wave = 1; spawned = 0; waveT = 0; score = 0;
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.dirPressedX() != 0) cur = constrain(cur + ctx.in.dirPressedX(), 0, 4);
    if (ctx.in.pressedB()) { selType = (selType % 3) + 1; ctx.cue(CueType::MOVE); }
    if (ctx.in.pressedA()) {
      static const int COST[4] = { 0, 25, 35, 50 };
      if (slots[cur].type == 0 && gold >= COST[selType]) {
        gold -= COST[selType]; slots[cur] = { (uint8_t)selType, 1, 0 }; ctx.cue(CueType::POWERUP);
      } else if (slots[cur].type > 0 && slots[cur].lv < 3 && gold >= 40) {
        gold -= 40; slots[cur].lv++; ctx.cue(CueType::WIN);
      }
    }
    waveT += dt;
    if (spawned < 5 + wave && waveT >= 1.1f) {
      waveT = 0;
      for (int i = 0; i < 8; i++) if (!ens[i].active) {
        int mhp = 3 + wave * 2; ens[i] = { 0.0f, mhp, mhp, 0, true }; spawned++; break;
      }
    }
    for (int s = 0; s < 5; s++) if (slots[s].type) {
      slots[s].cd -= dt;
      if (slots[s].cd <= 0.0f) {
        float sx = 18.0f + s * 22.0f;
        for (int e = 0; e < 8; e++) if (ens[e].active && fabsf(ens[e].x - sx) < 22.0f) {
          ens[e].hp -= (slots[s].type == 3 ? 2 : 1) * slots[s].lv;
          if (slots[s].type == 2) ens[e].slowT = 2.0f;
          slots[s].cd = (slots[s].type == 1) ? 0.45f : ((slots[s].type == 3) ? 1.1f : 0.75f);
          if (ens[e].hp <= 0) { ens[e].active = false; gold += 12; score += 30; ctx.cue(CueType::SCORE); }
          break;
        }
      }
    }
    int activeE = 0;
    for (int e = 0; e < 8; e++) if (ens[e].active) {
      activeE++;
      if (ens[e].slowT > 0) ens[e].slowT -= dt;
      ens[e].x += (ens[e].slowT > 0 ? 10.0f : 20.0f) * dt;
      if (ens[e].x > 124.0f) { ens[e].active = false; hp--; ctx.cue(CueType::HIT); }
    }
    if (hp <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    if (spawned >= 5 + wave && activeE == 0) { wave++; spawned = 0; gold += 30; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawBox(0, 34, 128, 8);
    for (int s = 0; s < 5; s++) {
      int x = 14 + s * 22;
      g.setDrawColor(s == cur ? C_WHITE : C_DKGRAY); g.drawFrame(x, 22, 10, 10);
      if (slots[s].type) { g.setDrawColor(slots[s].type == 1 ? C_CYAN : (slots[s].type == 2 ? C_BLUE : C_ORANGE)); g.drawBox(x + 2, 24, 6, 6); }
    }
    for (int e = 0; e < 8; e++) if (ens[e].active) { g.setDrawColor(ens[e].slowT > 0 ? C_CYAN : C_RED); g.drawBox((int)ens[e].x, 36, 4, 4); }
    char sb[28]; snprintf(sb, sizeof(sb), "W%d $%d HP:%d T%d", wave, gold, hp, selType);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class RoguelikeGame : public IApp {
public:
  uint8_t map[10][16] = {}; // 0=floor, 1=wall, 2=stairs, 3=chest
  int px = 2, py = 2, hp = 20, floor = 1; int32_t score = 0;
  struct Mob { int x, y, hp; bool alive; };
  Mob mobs[4] = {};
  void genFloor() {
    for (int y = 0; y < 10; y++) for (int x = 0; x < 16; x++)
      map[y][x] = (y == 0 || y == 9 || x == 0 || x == 15 || ((x * 7 + y * 13 + floor) % 9 == 0)) ? 1 : 0;
    px = 2; py = 2; map[2][2] = 0; map[7][13] = 2; map[2][13] = 3;
    for (int i = 0; i < 4; i++) mobs[i] = { 4 + i * 3, 5 + (i & 1), 2 + floor, true };
  }
  void init(AppContext& /*ctx*/) override { hp = 20; floor = 1; score = 0; genFloor(); }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    int dx = ctx.in.dirPressedX(), dy = ctx.in.dirPressedY();
    if (dx || dy) {
      int nx = px + dx, ny = py + dy;
      bool hitMob = false;
      for (int i = 0; i < 4; i++) if (mobs[i].alive && mobs[i].x == nx && mobs[i].y == ny) {
        mobs[i].hp--; hitMob = true; ctx.cue(CueType::SHOOT);
        if (mobs[i].hp <= 0) { mobs[i].alive = false; score += 60; ctx.cue(CueType::SCORE); }
      }
      if (!hitMob && nx >= 0 && nx < 16 && ny >= 0 && ny < 10 && map[ny][nx] != 1) { px = nx; py = ny; }
      if (map[py][px] == 3) { map[py][px] = 0; hp = std::min(25, hp + 5); score += 80; ctx.cue(CueType::POWERUP); }
      if (map[py][px] == 2) { floor++; score += 150; genFloor(); ctx.cue(CueType::WIN); return AppResult::RUNNING; }
      for (int i = 0; i < 4; i++) if (mobs[i].alive) {
        int mdx = (px > mobs[i].x) ? 1 : ((px < mobs[i].x) ? -1 : 0);
        int mdy = (py > mobs[i].y) ? 1 : ((py < mobs[i].y) ? -1 : 0);
        if (abs(px - mobs[i].x) + abs(py - mobs[i].y) == 1) { hp -= 2; ctx.cue(CueType::HIT); }
        else if (map[mobs[i].y + mdy][mobs[i].x + mdx] == 0) { mobs[i].x += mdx; mobs[i].y += mdy; }
      }
      if (hp <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int y = 0; y < 10; y++) for (int x = 0; x < 16; x++) {
      if (map[y][x] == 1) { g.setDrawColor(C_DKGRAY); g.drawBox(x * 8, 8 + y * 5, 7, 4); }
      else if (map[y][x] == 2) { g.setDrawColor(C_CYAN); g.drawBox(x * 8 + 1, 9 + y * 5, 5, 3); }
      else if (map[y][x] == 3) g.drawSprite(x * 8, 8 + y * 5, SPR_CHEST_W, SPR_CHEST_H, SPR_CHEST);
    }
    g.drawSprite(px * 8, 8 + py * 5, SPR_HERO_W, SPR_HERO_H, SPR_HERO);
    for (int i = 0; i < 4; i++) if (mobs[i].alive) g.drawSprite(mobs[i].x * 8, 8 + mobs[i].y * 5, SPR_SLIME_W, SPR_SLIME_H, SPR_SLIME);
    char sb[24]; snprintf(sb, sizeof(sb), "F%d HP:%d  %ld", floor, hp, (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class MathBlitzGame : public IApp {
public:
  int a = 3, b = 4, ans = 7, opts[3] = {7,8,9}, cur = 0;
  float timeLeft = 30.0f; int32_t score = 0;
  void genQ() {
    a = (int)random(2, 20); b = (int)random(2, 16); ans = a + b;
    int corr = (int)random(0, 3);
    for (int i = 0; i < 3; i++) opts[i] = (i == corr) ? ans : (ans + (i - 1) * 3 + 1);
  }
  void init(AppContext& /*ctx*/) override { timeLeft = 30.0f; score = 0; cur = 0; genQ(); }
  AppResult update(AppContext& ctx, float dt) override {
    timeLeft -= dt;
    if (timeLeft <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    cur = (cur + ctx.in.dirPressedX() + 3) % 3;
    if (ctx.in.pressedA()) {
      if (opts[cur] == ans) { score += 50; timeLeft = std::min(35.0f, timeLeft + 1.5f); ctx.cue(CueType::SCORE); }
      else ctx.cue(CueType::HIT);
      genQ();
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    char qb[24]; snprintf(qb, sizeof(qb), "%d + %d = ?", a, b);
    g.hdText(160, 96, 3, col::WHITE, qb, true);
    for (int i = 0; i < 3; i++) {
      int bx = 36 + i * 86;
      g.hdRoundRect(bx, 134, 74, 42, 8, i == cur ? col::CYAN : col::SURFACE);
      char ob[12]; snprintf(ob, sizeof(ob), "%d", opts[i]);
      g.hdText(bx + 37, 162, 2, i == cur ? col::BG_VOID : col::GOLD, ob, true, i != cur);
    }
    char tb[24]; snprintf(tb, sizeof(tb), "%ds  SCORE %ld", (int)ceilf(timeLeft), (long)score);
    g.hdText(160, 220, 1, col::GOLD, tb, true);
    g.hdFlush(true, &ctx.juice);
  }
};

class BlackjackGame : public IApp {
public:
  int pSum = 0, dSum = 0, chips = 100; bool dealt = false;
  int drawCard() { int v = (int)random(1, 14); return std::min(10, v); }
  void init(AppContext& /*ctx*/) override { chips = 100; pSum = drawCard() + drawCard(); dSum = drawCard(); dealt = true; }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedA()) {
      pSum += drawCard(); ctx.cue(CueType::SELECT);
      if (pSum > 21) { chips -= 20; if (chips <= 0) { ctx.finishScore(0, 5); return AppResult::GAME_OVER; } pSum = drawCard() + drawCard(); dSum = drawCard(); ctx.cue(CueType::HIT); }
    }
    if (ctx.in.pressedB()) {
      while (dSum < 17) dSum += drawCard();
      if (dSum > 21 || pSum > dSum) { chips += 25; ctx.cue(CueType::WIN); }
      else if (pSum < dSum) { chips -= 20; ctx.cue(CueType::HIT); }
      if (chips <= 0 || chips >= 300) { ctx.finishScore(chips, 25); return AppResult::GAME_OVER; }
      pSum = drawCard() + drawCard(); dSum = drawCard();
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    char b1[28], b2[28], b3[28];
    snprintf(b1, sizeof(b1), "DEALER: %d", dSum);
    snprintf(b2, sizeof(b2), "YOU: %d", pSum);
    snprintf(b3, sizeof(b3), "CHIPS $%d   A:HIT  B:STAND", chips);
    g.hdText(160, 74, 2, col::RED, b1, true);
    g.hdText(160, 128, 3, col::CYAN, b2, true);
    g.hdText(160, 210, 1, col::GOLD, b3, true);
    g.hdFlush(true, &ctx.juice);
  }
};

class NonogramGame : public IApp {
public:
  uint8_t sol[5][5] = {}, usr[5][5] = {}; int cx = 0, cy = 0;
  void init(AppContext& /*ctx*/) override {
    memset(usr, 0, sizeof(usr)); cx = cy = 0;
    for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) sol[y][x] = (random(0, 2) == 0) ? 1 : 0;
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    cx = constrain(cx + ctx.in.dirPressedX(), 0, 4); cy = constrain(cy + ctx.in.dirPressedY(), 0, 4);
    if (ctx.in.pressedA()) { usr[cy][cx] = (usr[cy][cx] == 1) ? 0 : 1; ctx.cue(CueType::SELECT); }
    if (ctx.in.pressedB()) { usr[cy][cx] = (usr[cy][cx] == 2) ? 0 : 2; ctx.cue(CueType::MOVE); }
    bool ok = true;
    for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) if ((usr[y][x] == 1) != (sol[y][x] == 1)) ok = false;
    if (ok) { ctx.finishScore(350, 25); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    for (int r = 0; r < 5; r++) {
      int run = 0; for (int c = 0; c < 5; c++) run += sol[r][c];
      char rb[8]; snprintf(rb, sizeof(rb), "%d", run);
      g.hdText(72, 68 + r * 28, 1, col::GOLD, rb, true);
    }
    for (int c = 0; c < 5; c++) {
      int run = 0; for (int r = 0; r < 5; r++) run += sol[r][c];
      char cb[8]; snprintf(cb, sizeof(cb), "%d", run);
      g.hdText(104 + c * 28, 44, 1, col::GOLD, cb, true);
    }
    for (int r = 0; r < 5; r++) for (int c = 0; c < 5; c++) {
      int rx = 90 + c * 28, ry = 52 + r * 28;
      g.hdRoundRect(rx, ry, 25, 25, 4, usr[r][c] == 1 ? col::CYAN : col::SURFACE);
      if (r == cy && c == cx) g.hdFrame(rx, ry, 25, 25, 4, col::WHITE);
      if (usr[r][c] == 2) g.hdText(rx + 12, ry + 18, 0, col::RED, "x", true);
    }
    g.hdFlush(true, &ctx.juice);
  }
};

class OthelloGame : public IApp {
public:
  uint8_t b[8][8] = {}; int cx = 2, cy = 3, turn = 1; // 1=P1 Cyan, 2=P2/AI Red
  bool canPlace(int r, int c, uint8_t p) const {
    if (b[r][c] != 0) return false;
    uint8_t opp = (p == 1) ? 2 : 1;
    for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) if (dr || dc) {
      int nr = r + dr, nc = c + dc, n = 0;
      while (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && b[nr][nc] == opp) { nr += dr; nc += dc; n++; }
      if (n > 0 && nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && b[nr][nc] == p) return true;
    }
    return false;
  }
  void place(int r, int c, uint8_t p) {
    b[r][c] = p; uint8_t opp = (p == 1) ? 2 : 1;
    for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) if (dr || dc) {
      int nr = r + dr, nc = c + dc, n = 0;
      while (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && b[nr][nc] == opp) { nr += dr; nc += dc; n++; }
      if (n > 0 && nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && b[nr][nc] == p) {
        for (int k = 1; k <= n; k++) b[r + dr * k][c + dc * k] = p;
      }
    }
  }
  bool anyValid(uint8_t p) const {
    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) if (canPlace(r, c, p)) return true;
    return false;
  }
  void init(AppContext& /*ctx*/) override {
    memset(b, 0, sizeof(b));
    b[3][3] = 2; b[3][4] = 1; b[4][3] = 1; b[4][4] = 2;
    cx = 2; cy = 3; turn = 1;
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (!anyValid(1) && !anyValid(2)) {
      int c1 = 0, c2 = 0;
      for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) { if (b[r][c] == 1) c1++; else if (b[r][c] == 2) c2++; }
      ctx.finishScore(c1 * 20, c1 >= c2 ? 30 : 8);
      return AppResult::GAME_OVER;
    }
    if (!anyValid((uint8_t)turn)) { turn = (turn == 1) ? 2 : 1; return AppResult::RUNNING; }

    if (turn == 2 && !ctx.in.p2.active) {
      for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) if (canPlace(r, c, 2)) {
        place(r, c, 2); turn = 1; return AppResult::RUNNING;
      }
    }
    static uint32_t p2Cd = 0;
    int dx = (turn == 2 && ctx.in.p2.active) ? ctx.in.p2.dx : ctx.in.dirPressedX();
    int dy = (turn == 2 && ctx.in.p2.active) ? ctx.in.p2.dy : ctx.in.dirPressedY();
    bool go = (turn == 2 && ctx.in.p2.active) ? ctx.in.p2.edgeA : ctx.in.pressedA();
    if (turn == 2 && ctx.in.p2.active) {
      if ((dx || dy) && millis() - p2Cd > 160) { cx = constrain(cx + dx, 0, 7); cy = constrain(cy + dy, 0, 7); p2Cd = millis(); }
    } else {
      cx = constrain(cx + dx, 0, 7); cy = constrain(cy + dy, 0, 7);
    }
    if (go && canPlace(cy, cx, (uint8_t)turn)) {
      place(cy, cx, (uint8_t)turn); ctx.cue(CueType::SELECT);
      turn = (turn == 1) ? 2 : 1;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.hdClear(col::BG_DARK, col::BG_VOID);
    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
      int rx = 74 + c * 22, ry = 36 + r * 22;
      g.hdRect(rx, ry, 20, 20, col::SURFACE);
      if (r == cy && c == cx) g.hdFrame(rx, ry, 20, 20, 2, turn == 1 ? col::CYAN : col::RED);
      if (b[r][c]) g.hdDisc(rx + 10, ry + 10, 7, b[r][c] == 1 ? col::CYAN : col::RED);
      else if (canPlace(r, c, (uint8_t)turn)) g.hdDisc(rx + 10, ry + 10, 2, col::GOLD);
    }
    g.hdFlush(true, &ctx.juice);
  }
};

IApp* createTetrisGame()      { return new TetrisGame(); }
IApp* createSimonGame()       { return new SimonGame(); }
IApp* create2048Game()        { return new Game2048(); }
IApp* createMinesweeperGame() { return new MinesweeperGame(); }
IApp* createPuzzle15Game()    { return new Puzzle15Game(); }
IApp* createSudoku6Game()     { return new Sudoku6Game(); }
IApp* createSokobanGame()     { return new SokobanGame(); }
IApp* createConnect4Game()    { return new Connect4Game(); }
IApp* createMemoryMatchGame() { return new MemoryMatchGame(); }
IApp* createTowerDefGame()    { return new TowerDefGame(); }
IApp* createRoguelikeGame()   { return new RoguelikeGame(); }
IApp* createMathBlitzGame()   { return new MathBlitzGame(); }
IApp* createBlackjackGame()   { return new BlackjackGame(); }
IApp* createNonogramGame()    { return new NonogramGame(); }
IApp* createOthelloGame()     { return new OthelloGame(); }
