/* SKY BRIDGE RUNNER - бесконечный раннер для Game Boy Advance.
 * Управление: ВЛЕВО/ВПРАВО - полоса, A или ВВЕРХ - прыжок,
 * B или ВНИЗ - подкат, START - старт / пауза / заново,
 * SELECT - звук вкл/выкл.
 * В меню: A - достижения, B - назад. B после проигрыша - меню. Синий бонус - щит от одного удара. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#define REG_DISPCNT  (*(volatile u16*)0x04000000)
#define REG_VCOUNT   (*(volatile u16*)0x04000006)
#define REG_KEYS     (*(volatile u16*)0x04000130)
#define REG_DMA3SRC  (*(volatile u32*)0x040000D4)
#define REG_DMA3DST  (*(volatile u32*)0x040000D8)
#define REG_DMA3CNT  (*(volatile u32*)0x040000DC)
#define REG16(a)     (*(volatile u16*)(a))
#define PALETTE      ((volatile u16*)0x05000000)
#define SRAM         ((volatile u8*)0x0E000000)

enum { KA=1, KB=2, KSELECT=4, KSTART=8, KRIGHT=16, KLEFT=32, KUP=64, KDOWN=128 };
enum { SKY, STAR, MOON, DECK, DECK2, EDGE, WHITE, BLACK, FOX, FOXD,
       CRATE, CRATED, BEAM, GOLD, SCARF, CITY };

#define RGB(r,g,b) ((r) | ((g)<<5) | ((b)<<10))
static const u16 colors[16] = {
    RGB(2,2,8), RGB(20,20,26), RGB(30,30,24), RGB(12,9,7),
    RGB(10,7,6), RGB(22,17,10), RGB(31,31,31), RGB(0,0,0),
    RGB(31,15,3), RGB(20,8,2), RGB(19,11,4), RGB(11,6,2),
    RGB(26,4,6), RGB(31,27,4), RGB(4,24,25), RGB(5,4,12)
};
/* подсказка эмуляторам и флеш-картриджам: нужна SRAM */
__attribute__((used)) static const char save_id[] = "SRAM_V113";

/* ---------- деление (без libgcc) ---------- */
unsigned long long __aeabi_uidivmod(u32 n, u32 d) {
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1);
        if (d && r >= d) { r -= d; q |= 1u << i; }
    }
    return ((unsigned long long)r << 32) | q;
}
u32 __aeabi_uidiv(u32 n, u32 d) { return (u32)__aeabi_uidivmod(n, d); }
int __aeabi_idiv(int n, int d) {
    u32 q = __aeabi_uidiv(n < 0 ? -n : n, d < 0 ? -d : d);
    return (n < 0) != (d < 0) ? -(int)q : (int)q;
}

/* ---------- графика: режим 4, двойная буферизация ---------- */
static u16 *page = (u16*)0x0600A000;

/* горизонтальная линия [x0, x1) */
static void span(int x0, int x1, int y, int c) {
    if (y < 0 || y >= 160) return;
    if (x0 < 0) x0 = 0;
    if (x1 > 240) x1 = 240;
    if (x0 >= x1) return;
    u16 *row = page + y * 120;
    if (x0 & 1) { row[x0>>1] = (row[x0>>1] & 0x00FF) | (c << 8); x0++; }
    if (x1 & 1) { x1--; row[x1>>1] = (row[x1>>1] & 0xFF00) | c; }
    for (int i = x0 >> 1; i < (x1 >> 1); i++) row[i] = c * 0x0101;
}
static void rect(int x, int y, int w, int h, int c) {
    for (int i = 0; i < h; i++) span(x, x + w, y + i, c);
}
static void flip(void) {
    while (REG_VCOUNT >= 160);
    while (REG_VCOUNT < 160);
    REG_DISPCNT ^= 0x10;
    page = (u16*)((u32)page ^ 0xA000);
}

/* ---------- шрифт 3x5 ---------- */
static const u16 digits[10] = {
    0x7B6F,0x2C97,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF };
static const u16 letters[26] = {
    0x2BED,0x6BAE,0x3923,0x6B6E,0x79A7,0x79A4,0x396B,0x5BED,0x7497,0x126A,
    0x5BAD,0x4927,0x5FED,0x6B6D,0x2B6A,0x6BA4,0x2B73,0x6BAD,0x388E,0x7492,
    0x5B6F,0x5B6A,0x5BFD,0x5AAD,0x5A92,0x72A7 };

static void glyph(int x, int y, u16 bits, int s, int c) {
    for (int r = 0; r < 5; r++)
        for (int k = 0; k < 3; k++)
            if (bits & (1 << (14 - r*3 - k))) rect(x + k*s, y + r*s, s, s, c);
}
static void text(int x, int y, const char *t, int s, int c) {
    for (; *t; t++, x += 4*s)
        if (*t >= 'A' && *t <= 'Z') glyph(x, y, letters[*t - 'A'], s, c);
}
/* кириллица А..Я, по 7 строк на букву */
static const u8 cyr[32][7] = {
    {14,17,17,31,17,17,17},
    {31,16,16,30,17,17,30},
    {30,17,17,30,17,17,30},
    {31,16,16,16,16,16,16},
    {6,10,10,10,10,31,17},
    {31,16,16,30,16,16,31},
    {21,21,14,4,14,21,21},
    {14,17,1,6,1,17,14},
    {17,17,19,21,25,17,17},
    {10,4,17,19,21,25,17},
    {17,18,20,24,20,18,17},
    {7,9,9,9,9,9,17},
    {17,27,21,21,17,17,17},
    {17,17,17,31,17,17,17},
    {14,17,17,17,17,17,14},
    {31,17,17,17,17,17,17},
    {30,17,17,30,16,16,16},
    {14,17,16,16,16,17,14},
    {31,4,4,4,4,4,4},
    {17,17,17,15,1,17,14},
    {4,14,21,21,21,14,4},
    {17,17,10,4,10,17,17},
    {18,18,18,18,18,31,1},
    {17,17,17,15,1,1,1},
    {21,21,21,21,21,21,31},
    {21,21,21,21,21,31,1},
    {24,8,8,14,9,9,14},
    {17,17,17,29,19,19,29},
    {16,16,16,30,17,17,30},
    {14,17,1,7,1,17,14},
    {18,21,21,29,21,21,18},
    {15,17,17,15,5,9,17} };
static void rus(int x, int y, const char *t, int s, int c) {
    while (*t) {
        const u8 *u = (const u8*)t;
        if (u[0] == 0xD0 && u[1] >= 0x90 && u[1] <= 0xAF) {
            for (int r = 0; r < 7; r++)
                for (int k = 0; k < 5; k++)
                    if (cyr[u[1] - 0x90][r] & (16 >> k)) rect(x + k*s, y + r*s, s, s, c);
            t += 2;
        } else {
            if (*t == '-') rect(x + s, y + 3*s, 3*s, s, c);
            else if (*t >= 'A' && *t <= 'Z') glyph(x, y + s, letters[*t - 'A'], s, c);
            t++;
        }
        x += 6*s;
    }
}
static void number(int right, int y, u32 v, int c) {
    do { glyph(right - 6, y, digits[v % 10], 2, c); right -= 8; v /= 10; } while (v);
}

/* ---------- мир ---------- */
#define HORIZON 48
#define NEAR    64      /* глубина, на которой стоит лис */
#define FAR     640
#define COUNT   6
#define GAP     120

enum { NONE, LOW, HIGH, WALL };   /* перепрыгнуть / подкатиться / обойти */
typedef struct { int z, lane, type, coin, gift; } Obj;

static Obj obj[COUNT];
static u32 seed = 1, frame, score, coins, best;
static int lane, px, jump, vy, slide, speed, dist;
static int shield, safe, muted, popup, popup_id;

/* ---------- звук: 4 канала PSG ---------- */
/* канал 1 - эффекты, канал 2 - мелодия, канал 4 - шум */
static const u16 NOTE[] = {   /* 2048 - 131072 / Гц; 0 = пауза */
    0,
    1452, 1517, 1546, 1602, 1650, 1673, 1714, 1750, 1783, 1798, 1825, 1849 };
/*  A3=1  C4=2  D4=3  E4=4  F#4=5 G4=6  A4=7  B4=8  C5=9  D5=10 E5=11 F#5=12 */
static const u8 tune[64] = {
    4,0,7,0, 8,7,4,0,  6,0,8,0, 10,8,6,0,  3,0,6,0, 7,6,3,0,  5,7,10,0, 8,7,5,0,
    4,7,11,0, 10,8,7,0, 6,8,10,0, 11,10,8,0, 7,0,6,4, 3,0,4,6, 7,0,4,0, 1,0,0,0 };
static int step_i;
static u16 last_t;
static u32 ticks;

static void sound_init(void) {
    REG16(0x04000084) = 0x80;      /* питание звука - первым */
    REG16(0x04000080) = 0xFF77;    /* все каналы в оба динамика */
    REG16(0x04000082) = 2;
    REG16(0x0400010A) = 0x83;      /* таймер 2: 16384 Гц, для темпа */
}
static void sfx(int rate, int sweep, int vol, int decay) {
    if (muted) return;
    REG16(0x04000060) = sweep;
    REG16(0x04000062) = (vol << 12) | (decay << 8) | 0x80;
    REG16(0x04000064) = 0x8000 | rate;
}
static void noise(int vol, int decay, int pitch) {
    if (muted) return;
    REG16(0x04000078) = (vol << 12) | (decay << 8);
    REG16(0x0400007C) = 0x8000 | pitch;
}
static void music(int playing) {
    u16 now = REG16(0x04000108);
    ticks += (u16)(now - last_t);
    last_t = now;
    u32 len = 2600 - speed * 120;  /* чем быстрее бег, тем быстрее музыка */
    if (ticks < len) return;
    ticks = 0;
    if (!playing || muted) return;
    int n = tune[step_i];
    if (n) {
        REG16(0x04000068) = (8 << 12) | (2 << 8) | 0x40;
        REG16(0x0400006C) = 0x8000 | NOTE[n];
    }
    if ((step_i & 3) == 2) noise(4, 1, 0x21);   /* тихий ритм */
    step_i = (step_i + 1) & 63;
}

static u32 rnd(u32 n) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) % n;
}
static void spawn(Obj *o, int z) {
    o->z = z;
    o->lane = (int)rnd(3) - 1;
    o->type = 1 + rnd(3);
    o->coin = (int)rnd(3) - 1;           /* полоса монеты */
    if (o->coin == o->lane) o->coin = 2; /* 2 = монеты нет */
    o->gift = rnd(14) == 0;              /* вместо монеты - щит */
}
static void reset(void) {
    for (int i = 0; i < COUNT; i++) spawn(&obj[i], 360 + i * GAP);
    lane = px = jump = vy = slide = dist = 0;
    score = coins = 0;
    shield = safe = step_i = popup = 0;
    speed = 4;
}

/* экранная y для уровня пола на глубине z; NEAR -> 144 */
static int floor_y(int z)        { return HORIZON + (96 * NEAR) / z; }
static int scale(int v, int z)   { return v * NEAR / z; }
static int screen_x(int x, int z){ return 120 + scale(x, z); }

/* каждые 300 очков: ночь -> закат -> рассвет */
static void theme(void) {
    static const u16 sky[3]  = { RGB(2,2,8),  RGB(16,5,9),  RGB(9,17,25) };
    static const u16 city[3] = { RGB(5,4,12), RGB(8,2,8),   RGB(6,10,18) };
    int t = (score / 300) % 3;
    PALETTE[SKY] = sky[t];
    PALETTE[CITY] = city[t];
}
static void background(void) {
    static const u8 heights[16] = {9,16,6,21,12,7,18,10,14,5,20,8,15,11,19,7};
    u32 sky = SKY * 0x01010101u;
    volatile u32 fill = sky;
    REG_DMA3SRC = (u32)&fill;
    REG_DMA3DST = (u32)page;
    REG_DMA3CNT = (240*160/4) | (1u<<31) | (1u<<26) | (2u<<23);
    for (int i = 0; i < 30; i++) rect((i*53) % 240, (i*29) % 34, 1, 1, STAR);
    for (int y = -9; y <= 9; y++)
        for (int x = -9; x <= 9; x++)
            if (x*x + y*y <= 81) span(24 + x, 25 + x, 30 + y, MOON);
    for (int i = 0; i < 16; i++)
        rect(i*15, HORIZON + 8 - heights[i], 13, heights[i], CITY);
}
/* таблицы по строкам экрана: деление делается один раз при старте */
static u16 row_z[160];
static u8 row_half[160], row_rail[160], row_line[160];
static void init_rows(void) {
    for (int y = HORIZON + 10; y < 160; y++) {
        int z = (96 * NEAR) / (y - HORIZON);
        row_z[y] = z;
        row_half[y] = scale(78, z);
        row_rail[y] = scale(5, z) + 1;
        row_line[y] = scale(26, z);
    }
}
static void bridge(void) {
    for (int y = HORIZON + 10; y < 160; y++) {
        int z = row_z[y], half = row_half[y];
        int stripe = ((z + dist) >> 5) & 1;
        span(120 - half, 120 + half, y, stripe ? DECK : DECK2);
        int rail = row_rail[y];
        span(120 - half - rail, 120 - half, y, EDGE);
        span(120 + half, 120 + half + rail, y, EDGE);
        if (stripe) {                     /* разметка полос */
            int l = row_line[y];
            span(120 - l, 121 - l, y, EDGE);
            span(120 + l, 121 + l, y, EDGE);
        }
    }
}
static void object(const Obj *o) {
    int z = o->z;
    if (z < 40 || z > FAR) return;
    int y = floor_y(z);
    if (o->coin != 2) {
        int cx = screen_x(o->coin * 52, z), r = scale(8, z) + 1;
        int cy = y - scale(16, z);
        if (o->gift) {
            rect(cx - r, cy - r, 2*r, 2*r, SCARF);
            rect(cx - r/2, cy - r/2, r, r, WHITE);
        } else {
            rect(cx - r/2, cy - r, r, 2*r, GOLD);
            rect(cx - r/4, cy - r/2, r/2, r, WHITE);
        }
    }
    int x = screen_x(o->lane * 52, z), w = scale(44, z), l = x - w/2;
    if (o->type == LOW) {                 /* ящик: прыжок */
        int h = scale(18, z);
        rect(l, y - h, w, h, CRATE);
        rect(l, y - h/2, w, scale(3, z), CRATED);
    } else if (o->type == HIGH) {         /* балка: подкат */
        int h = scale(56, z), b = scale(30, z), post = scale(4, z) + 1;
        rect(l, y - h, post, h, EDGE);
        rect(l + w - post, y - h, post, h, EDGE);
        rect(l, y - h, w, h - b, BEAM);
        rect(l, y - b - scale(4, z), w, scale(4, z), WHITE);
    } else {                              /* труба: сменить полосу */
        int h = scale(60, z);
        rect(l, y - h, w, h, CRATED);
        rect(l, y - h, w, scale(8, z), BEAM);
        rect(l + w/4, y - h, w/8 + 1, h, CRATE);
    }
}
static void fox(void) {
    int x = 120 + px, y = 144 - jump;
    int step = (frame >> 2) & 1;
    if (safe & 2) return;                  /* мигание после удара */
    if (shield) {                          /* рамка щита */
        int top = slide ? y - 21 : y - 42, h = y + 1 - top;
        rect(x - 16, top, 32, 1, SCARF);
        rect(x - 16, top, 1, h, SCARF);
        rect(x + 15, top, 1, h, SCARF);
    }
    span(x - 11 + jump/6, x + 11 - jump/6, 145, BLACK);    /* тень */
    if (slide) {
        rect(x - 12, y - 11, 24, 10, FOX);
        rect(x - 8, y - 17, 16, 7, FOXD);
        rect(x - 12, y - 14, 24, 3, SCARF);
        return;
    }
    rect(x - 7, y - 7 - (step ? 3 : 0), 5, 7, FOXD);       /* лапы */
    rect(x + 2, y - 7 - (step ? 0 : 3), 5, 7, FOXD);
    rect(x - 9, y - 22, 18, 16, FOX);                      /* тело */
    rect(x - 8, y - 33, 16, 11, FOX);                      /* голова */
    rect(x - 8, y - 38, 5, 5, FOXD);                       /* уши */
    rect(x + 3, y - 38, 5, 5, FOXD);
    rect(x - 10, y - 23, 20, 4, SCARF);
    rect(x + (step ? 4 : 7), y - 20, 5, 10, SCARF);
    rect(x - 3, y - 13, 6, 10, FOXD);                      /* хвост */
    rect(x - 2, y - 5, 4, 4, WHITE);
}

/* ---------- достижения за дистанцию ---------- */
#define ACH 5
static const u16 goal[ACH] = { 1000, 2500, 5000, 7500, 10000 };
static const char *const title[ACH] = {
    "ПЕРВЫЕ ШАГИ", "БЫСТРЫЕ ЛАПЫ", "НОЧНОЙ БЕГУН", "ХОЗЯИН МОСТА", "ЛЕГЕНДА НЕБА" };
static u32 got;                 /* битовая маска открытых */

static void save_ach(void) { SRAM[6] = 'A'; SRAM[7] = got; }
static void load_ach(void) { got = SRAM[6] == 'A' ? SRAM[7] & 31 : 0; }
static void check_ach(void) {
    for (int i = 0; i < ACH; i++)
        if (!(got & (1 << i)) && dist / 16 >= goal[i]) {
            got |= 1 << i;
            popup = 150;
            popup_id = i;
            save_ach();
        }
    if (popup) {                /* короткая фанфара и плашка */
        if (popup == 150) sfx(1798, 0x08, 13, 3);
        if (popup == 141) sfx(1849, 0x08, 13, 3);
        if (popup == 132) sfx(1886, 0x08, 14, 5);
        popup--;
    }
}
static void popup_draw(void) {
    if (!popup) return;
    rect(40, 22, 160, 28, GOLD);
    rect(42, 24, 156, 24, BLACK);
    rus(69, 27, "ДОСТИЖЕНИЕ", 1, WHITE);
    number(175, 25, goal[popup_id], GOLD);
    rus(54, 38, title[popup_id], 1, GOLD);
}
static void ach_screen(void) {
    rect(12, 8, 216, 144, BLACK);
    rus(61, 14, "ДОСТИЖЕНИЯ", 2, GOLD);
    for (int i = 0; i < ACH; i++) {
        int y = 40 + i * 19, open = (got >> i) & 1;
        rect(20, y, 7, 7, open ? GOLD : CRATED);
        rus(34, y, title[i], 1, open ? WHITE : DECK);
        number(218, y - 1, goal[i], open ? GOLD : DECK);
    }
    rus(87, 140, "B - НАЗАД", 1, WHITE);
}

/* ---------- главное меню: большой лис лицом к игроку ---------- */
static void menu_screen(void) {
    int b = (frame >> 4) & 1;              /* лис "дышит" */
    int y = 52 + b;
    rect(138, y + 46, 30, 14, FOX);        /* хвост */
    rect(160, y + 34, 16, 20, FOX);
    rect(162, y + 28, 12, 8, WHITE);
    rect(101, y + 40, 38, 30 - b, FOX);    /* тело */
    rect(110, y + 44, 20, 22, WHITE);
    rect(102, 119, 13, 8, FOXD);           /* лапы */
    rect(125, 119, 13, 8, FOXD);
    for (int i = 0; i < 14; i++) {         /* уши */
        span(94 - i/6, 98 + i, y - 10 + i, i < 6 ? FOXD : FOX);
        span(142 - i, 147 + i/6, y - 10 + i, i < 6 ? FOXD : FOX);
    }
    rect(94, y + 3, 52, 26, FOX);          /* голова */
    rect(100, y + 29, 40, 6, FOX);
    rect(96, y + 22, 14, 11, WHITE);       /* щёки и нос */
    rect(130, y + 22, 14, 11, WHITE);
    rect(108, y + 25, 24, 12, WHITE);
    rect(116, y + 24, 8, 5, BLACK);
    rect(105, y + 13, 7, 8, BLACK);        /* глаза */
    rect(128, y + 13, 7, 8, BLACK);
    rect(106, y + 14, 2, 3, WHITE);
    rect(129, y + 14, 2, 3, WHITE);
    rect(98, y + 36, 44, 8, SCARF);        /* шарф */
    rect(86, y + 38 + b*2, 14, 7, SCARF);
    rect(74, y + 41 - b*2, 14, 7, SCARF);

    text(42, 6, "SKY BRIDGE", 4, WHITE);
    text(96, 30, "RUNNER", 2, GOLD);
    rus(78, 130, "A - ДОСТИЖЕНИЯ", 1, GOLD);
    if ((frame >> 4) % 3) rus(13, 142, "НАЖМИ КНОПКУ СТАРТ", 2, WHITE);
}

/* ---------- логика: возвращает 1 при столкновении ---------- */
static int update(u16 hit) {
    if ((hit & KLEFT)  && lane > -1) { lane--; noise(5, 1, 0x32); }
    if ((hit & KRIGHT) && lane <  1) { lane++; noise(5, 1, 0x32); }
    if ((hit & (KA|KUP)) && !jump && !vy) { vy = 7; slide = 0; sfx(1550, 0x26, 11, 3); }
    if (hit & (KB|KDOWN)) { slide = 32; if (jump) vy = -8; noise(10, 2, 0x54); }
    if (safe) safe--;
    int target = lane * 52;
    if (px < target) { px += 6; if (px > target) px = target; }
    if (px > target) { px -= 6; if (px < target) px = target; }
    if (jump || vy) {
        jump += vy;
        if (frame & 1) vy--;
        if (jump <= 0) { jump = 0; vy = 0; }
    }
    if (slide) slide--;

    dist += speed;
    score = dist / 16 + coins * 10;
    speed = 4 + dist / 4000;
    if (speed > 9) speed = 9;

    for (int i = 0; i < COUNT; i++) {
        Obj *o = &obj[i];
        int old = o->z;
        o->z -= speed;
        if (old > NEAR && o->z <= NEAR) {     /* пересекли лиса */
            int ol = px - o->lane * 52, cl = px - o->coin * 52;
            if (o->coin != 2 && cl > -26 && cl < 26) {
                if (o->gift) { shield = 1; sfx(1750, 0x17, 13, 4); }
                else { coins++; sfx(1923, 0x08, 12, 2); }
                o->coin = 2;
            }
            if (!safe && ol > -26 && ol < 26 &&
                (o->type == WALL || (o->type == LOW && jump < 18) ||
                 (o->type == HIGH && (!slide || jump)))) {
                noise(15, 4, 0x63);
                if (!shield) { sfx(1400, 0x3B, 15, 5); return 1; }
                shield = 0;
                safe = 60;
            }
        }
        if (o->z < 40) spawn(o, o->z + COUNT * GAP);
    }
    return 0;
}

/* ---------- рекорд ---------- */
static void load_best(void) {
    best = 0;
    if (SRAM[0] != 'S' || SRAM[1] != 'B') return;
    for (int i = 0; i < 4; i++) best |= (u32)SRAM[2 + i] << (8*i);
}
static void save_best(void) {
    SRAM[0] = 'S'; SRAM[1] = 'B';
    for (int i = 0; i < 4; i++) SRAM[2 + i] = best >> (8*i);
}

int main(void) {
    enum { TITLE, PLAY, PAUSE, OVER, LIST } state = TITLE;
    u16 prev = 0;
    for (int i = 0; i < 16; i++) PALETTE[i] = colors[i];
    REG_DISPCNT = 4 | (1 << 10);
    init_rows();
    sound_init();
    load_best();
    load_ach();
    reset();

    for (;;) {
        u16 keys = ~REG_KEYS & 0x3FF;
        u16 hit = keys & ~prev;
        prev = keys;
        frame++;
        if (hit & KSELECT) {
            muted = !muted;
            REG16(0x04000080) = muted ? 0 : 0xFF77;
        }

        if (state == PLAY) {
            if (hit & KSTART) state = PAUSE;
            else {
                int crash = update(hit);
                check_ach();
                if (crash) {
                    state = OVER;
                    popup = 0;
                    if (score > best) { best = score; save_best(); }
                }
            }
        } else if (state == LIST) {
            if (hit & (KB|KSTART)) state = TITLE;
        } else if (hit & KSTART) {
            if (state == PAUSE) state = PLAY;
            else { seed ^= frame * 2654435761u; reset(); state = PLAY; }
        } else if (state == TITLE && (hit & KA)) {
            state = LIST;
        } else if (state == OVER && (hit & KB)) {
            reset();
            state = TITLE;
        }

        music(state == PLAY);
        theme();
        background();
        bridge();
        if (state == TITLE) {
            menu_screen();
        } else if (state == LIST) {
            ach_screen();
        } else {
            /* сначала дальние объекты, затем лис, затем то, что ближе него */
            int order[COUNT];
            for (int i = 0; i < COUNT; i++) {
                int j = i;
                while (j > 0 && obj[order[j-1]].z < obj[i].z) { order[j] = order[j-1]; j--; }
                order[j] = i;
            }
            int drawn = 0;
            for (int i = 0; i < COUNT; i++) {
                if (!drawn && obj[order[i]].z <= NEAR) { fox(); drawn = 1; }
                object(&obj[order[i]]);
            }
            if (!drawn) fox();

            number(236, 4, score, WHITE);
            number(222, 17, dist / 16, GOLD);
            rus(228, 18, "М", 1, GOLD);
            text(4, 4, "BEST", 2, GOLD);
            number(84, 4, best, GOLD);
            popup_draw();
            if (state == PAUSE) {
                rus(91, 60, "ПАУЗА", 2, WHITE);
            } else if (state == OVER) {
                text(50, 56, "GAME OVER", 4, WHITE);
                rus(13, 130, "СТАРТ - ЕЩЕ РАЗ", 1, WHITE);
                rus(161, 130, "B - МЕНЮ", 1, WHITE);
            }
        }
        flip();
    }
}
