#define VGA_ADDR          ((unsigned short*)0xB8000)
#define VGA_COLS          80
#define VGA_ROWS          25
#define VGA_SIZE          (VGA_COLS * VGA_ROWS)

#define ATTR_BW           0x0F
#define ATTR_BB           0x1F
#define ATTR_BG           0x2F
#define ATTR_BR           0x4F
#define ATTR_BY           0x6F
#define ATTR_GB           0x30
#define ATTR_GW           0x3F
#define ATTR_CY           0x3E
#define ATTR_RW           0x4F
#define ATTR_YW           0x6F
#define ATTR_BW_          0x70
#define ATTR_WHITE         0x0F
#define ATTR_GREEN         0x0A
#define ATTR_RED           0x0C
#define ATTR_YELLOW        0x0E
#define ATTR_CYAN          0x0B
#define ATTR_MAGENTA       0x0D
#define ATTR_GRAY          0x07
#define ATTR_DIM           0x08

#define MODE_WORLD_CLOCK   0
#define MODE_COUNTDOWN     1
#define MODE_STOPWATCH     2
#define MODE_ALARM         3
#define MODE_DUAL_CLOCK    4
#define MODE_COUNT         5

#define KEY_ESC            0x01
#define KEY_1              0x02
#define KEY_2              0x03
#define KEY_3              0x04
#define KEY_4              0x05
#define KEY_5              0x06
#define KEY_6              0x07
#define KEY_7              0x08
#define KEY_8              0x09
#define KEY_9              0x0A
#define KEY_0              0x0B
#define KEY_A              0x1E
#define KEY_S              0x1F
#define KEY_D              0x20
#define KEY_R              0x13
#define KEY_L              0x26
#define KEY_SPACE          0x39
#define KEY_ENTER          0x1C
#define KEY_BACKSPACE      0x0E
#define KEY_UP_PREFIX      0xE0
#define KEY_UP             0x48
#define KEY_DOWN           0x50
#define KEY_PLUS           0x0D
#define KEY_MINUS          0x0C

typedef struct {
    const char* name;
    const char* city;
    const char* country;
    int offset_h;
    int offset_m;
} Timezone;

static const Timezone timezones[] = {
    {"UTC",   "London",          "United Kingdom",      0,  0},
    {"GMT",   "Reykjavik",       "Iceland",             0,  0},
    {"CET",   "Paris",           "France",              1,  0},
    {"CEST",  "Berlin",          "Germany (Summer)",    2,  0},
    {"EET",   "Athens",          "Greece",              2,  0},
    {"MSK",   "Moscow",          "Russia",              3,  0},
    {"GST",   "Dubai",           "UAE",                 4,  0},
    {"IST",   "Mumbai",          "India",               5, 30},
    {"PKT",   "Karachi",         "Pakistan",            5,  0},
    {"BST",   "Dhaka",           "Bangladesh",          6,  0},
    {"ICT",   "Bangkok",         "Thailand",            7,  0},
    {"CST",   "Beijing",         "China",               8,  0},
    {"HKT",   "Hong Kong",       "China",               8,  0},
    {"SGT",   "Singapore",       "Singapore",           8,  0},
    {"JST",   "Tokyo",           "Japan",               9,  0},
    {"KST",   "Seoul",           "South Korea",         9,  0},
    {"ACST",  "Adelaide",        "Australia",          10, 30},
    {"AEST",  "Sydney",          "Australia",          10,  0},
    {"AEDT",  "Melbourne",       "Australia (Summer)", 11,  0},
    {"NZST",  "Auckland",        "New Zealand",        12,  0},
    {"SST",   "Honolulu",        "Hawaii",            -10,  0},
    {"AKST",  "Anchorage",       "Alaska",             -9,  0},
    {"PST",   "Los Angeles",     "USA",                -8,  0},
    {"PDT",   "San Francisco",   "USA (Summer)",       -7,  0},
    {"MST",   "Denver",          "USA",                -7,  0},
    {"CST",   "Chicago",         "USA",                -6,  0},
    {"EST",   "New York",        "USA",                -5,  0},
    {"EDT",   "Boston",          "USA (Summer)",       -4,  0},
    {"BRT",   "Sao Paulo",       "Brazil",             -3,  0},
    {"ART",   "Buenos Aires",    "Argentina",          -3,  0},
};
#define NUM_TIMEZONES (sizeof(timezones) / sizeof(timezones[0]))

static int current_mode = MODE_WORLD_CLOCK;
static int tz_scroll = 0;
static int prev_second = -1;
static int screen_dirty = 1;
static int rtc_sec, rtc_min, rtc_hour, rtc_day, rtc_month, rtc_year;

static int cd_hours, cd_minutes, cd_seconds;
static int cd_remaining = 0;
static int cd_running = 0;
static int cd_finished = 0;
static int cd_input_stage = 0;
static int cd_input_buf[6];

static int sw_running = 0;
static int sw_seconds = 0;
static int sw_lap_count = 0;
static int sw_laps[10];
static int sw_last_second = 0;

static int alarm_hour = 0, alarm_minute = 0;
static int alarm_enabled = 0;
static int alarm_triggered = 0;
static int alarm_input_stage = 0;
static int alarm_input_buf[4];

static int dual_offset1 = 0, dual_min1 = 0;
static int dual_offset2 = 8, dual_min2 = 0;
static const char* dual_name1 = "UTC";
static const char* dual_name2 = "Beijing";

static int ext_prefix = 0;

static inline void outb(unsigned short port, unsigned char val) {
    __asm__ volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    __asm__ volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static void serial_init(void) {
    outb(0x3F8 + 1, 0x00);
    outb(0x3F8 + 3, 0x80);
    outb(0x3F8 + 0, 0x01);
    outb(0x3F8 + 1, 0x00);
    outb(0x3F8 + 3, 0x03);
    outb(0x3F8 + 2, 0xC7);
}

static void serial_putchar(char c) {
    int timeout = 100000;
    while (!(inb(0x3F8 + 5) & 0x20) && timeout-- > 0);
    outb(0x3F8, c);
}

static void serial_puts(const char* s) {
    while (*s) {
        if (*s == '\n') serial_putchar('\r');
        serial_putchar(*s++);
    }
}

static void putchar_at(char c, int x, int y, unsigned short attr) {
    if (x < 0 || x >= VGA_COLS || y < 0 || y >= VGA_ROWS) return;
    VGA_ADDR[y * VGA_COLS + x] = (attr << 8) | (unsigned char)c;
}

static void print_at(const char* str, int x, int y, unsigned short attr) {
    int i;
    for (i = 0; str[i] != 0; i++) {
        if (x + i >= VGA_COLS) break;
        if (y >= 0 && y < VGA_ROWS) {
            VGA_ADDR[y * VGA_COLS + x + i] = (attr << 8) | (unsigned char)str[i];
        }
    }
}

static void fill_line(int y, unsigned short attr) {
    int i;
    for (i = 0; i < VGA_COLS; i++) {
        VGA_ADDR[y * VGA_COLS + i] = (attr << 8) | ' ';
    }
}

static void fill_rect(int y1, int y2, unsigned short attr) {
    int y;
    for (y = y1; y <= y2; y++) fill_line(y, attr);
}

static void print_int(int val, int x, int y, unsigned short attr, int width) {
    char buf[12];
    int pos = 11;
    int neg = 0;
    buf[11] = 0;
    if (val < 0) { neg = 1; val = -val; }
    if (val == 0) { buf[--pos] = '0'; }
    while (val > 0 && pos > 0) {
        buf[--pos] = '0' + (val % 10);
        val /= 10;
    }
    if (neg) buf[--pos] = '-';
    while (11 - pos < width && pos > 0) {
        buf[--pos] = '0';
    }
    print_at(buf + pos, x, y, attr);
}

static void print_time_2dig(int val, int x, int y, unsigned short attr) {
    if (val > 99) val = 99;
    if (val < 0) val = 0;
    putchar_at('0' + val / 10, x, y, attr);
    putchar_at('0' + val % 10, x + 1, y, attr);
}

static int read_cmos(int reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static int cmos_update_in_progress(void) {
    return read_cmos(0x0A) & 0x80;
}

static int from_bcd(int val) {
    return ((val >> 4) & 0x0F) * 10 + (val & 0x0F);
}

static void read_rtc_full(void) {
    int sec, min, hour, day, month, year;
    int status_b;
    while (cmos_update_in_progress());
    sec = read_cmos(0x00);
    min = read_cmos(0x02);
    hour = read_cmos(0x04);
    day = read_cmos(0x07);
    month = read_cmos(0x08);
    year = read_cmos(0x09);
    while (cmos_update_in_progress());
    status_b = read_cmos(0x0B);
    if (!(status_b & 0x04)) {
        sec = from_bcd(sec);
        min = from_bcd(min);
        hour = from_bcd(hour & 0x7F);
        day = from_bcd(day);
        month = from_bcd(month);
        year = from_bcd(year);
    }
    if (!(status_b & 0x02) && (hour & 0x80)) {
        hour = ((hour & 0x7F) + 12) % 24;
    }
    rtc_sec = sec;
    rtc_min = min;
    rtc_hour = hour;
    rtc_day = day;
    rtc_month = month;
    rtc_year = year + 2000;
}

static void apply_offset(int base_h, int base_m, int* out_h, int* out_m, int off_h, int off_m) {
    int total = base_h * 60 + base_m + off_h * 60 + off_m;
    if (total < 0) total += 1440;
    if (total >= 1440) total -= 1440;
    *out_h = total / 60;
    *out_m = total % 60;
}

static int kb_hit(void) {
    return inb(0x64) & 0x01;
}

static unsigned char read_scancode(void) {
    if (inb(0x64) & 0x01) {
        return inb(0x60);
    }
    return 0;
}

static int get_keypress(void) {
    while (kb_hit()) {
        unsigned char sc = read_scancode();
        if (sc == 0xE0) {
            ext_prefix = 1;
            continue;
        }
        if (sc & 0x80) {
            ext_prefix = 0;
            continue;
        }
        if (ext_prefix) {
            ext_prefix = 0;
            if (sc == KEY_UP) return -KEY_UP;
            if (sc == KEY_DOWN) return -KEY_DOWN;
            return 0;
        }
        if (sc == KEY_SPACE) return ' ';
        if (sc == KEY_ENTER) return '\n';
        if (sc == KEY_BACKSPACE) return '\b';
        if (sc == KEY_ESC) return 27;
        if (sc >= KEY_1 && sc <= KEY_9) return '1' + (sc - KEY_1);
        if (sc == KEY_0) return '0';
        if (sc == KEY_A) return 'a';
        if (sc == KEY_S) return 's';
        if (sc == KEY_D) return 'd';
        if (sc == KEY_R) return 'r';
        if (sc == KEY_L) return 'l';
        if (sc == KEY_PLUS) return '+';
        if (sc == KEY_MINUS) return '-';
    }
    return 0;
}

static void draw_header(void) {
    fill_line(0, ATTR_BB);
    print_at("  TIMER OS v2.0  ::  Global Time System  ::  Command-Line Time Terminal", 1, 0, ATTR_BW);
    print_at("[1]WORLD  [2]COUNTDOWN  [3]STOPWATCH  [4]ALARM  [5]DUAL  [ESC]EXIT", 4, 24, ATTR_BY);
}

static void show_world_clock(void) {
    int y, h, m;
    fill_rect(1, 22, ATTR_BW);
    y = 1;
    print_at("  GLOBAL TIME SYSTEM  --  All time zones from system RTC (UTC reference)", 0, y, ATTR_BG); y++;
    y++;
    print_at(" UTC Reference: ", 0, y, ATTR_WHITE);
    print_time_2dig(rtc_hour, 16, y, ATTR_CYAN);
    putchar_at(':', 18, y, ATTR_CYAN);
    print_time_2dig(rtc_min, 19, y, ATTR_CYAN);
    putchar_at(':', 21, y, ATTR_CYAN);
    print_time_2dig(rtc_sec, 22, y, ATTR_CYAN);
    print_at("  |  ", 25, y, ATTR_WHITE);
    print_int(rtc_year, 31, y, ATTR_WHITE, 4);
    putchar_at('-', 35, y, ATTR_WHITE);
    print_time_2dig(rtc_month, 36, y, ATTR_WHITE);
    putchar_at('-', 38, y, ATTR_WHITE);
    print_time_2dig(rtc_day, 39, y, ATTR_WHITE);
    y += 2;
    print_at("  TZ CODE  TIME ZONE           LOCAL TIME    CITY / REGION", 0, y, ATTR_GB); y++;
    int i;
    for (i = 0; i < 15; i++) {
        int idx = i + tz_scroll;
        if (idx >= (int)NUM_TIMEZONES) break;
        if (y > 21) break;
        fill_line(y, ATTR_BW);
        putchar_at(' ', 0, y, ATTR_WHITE);
        print_at(timezones[idx].name, 2, y, ATTR_YELLOW);
        putchar_at(' ', 7, y, ATTR_WHITE);
        print_at("  ", 2, y, ATTR_YELLOW);
        apply_offset(rtc_hour, rtc_min, &h, &m, timezones[idx].offset_h, timezones[idx].offset_m);
        print_time_2dig(h, 25, y, ATTR_CYAN);
        putchar_at(':', 27, y, ATTR_CYAN);
        print_time_2dig(m, 28, y, ATTR_CYAN);
        putchar_at(':', 30, y, ATTR_GREEN);
        print_time_2dig(rtc_sec, 31, y, ATTR_GREEN);
        print_at("  ", 34, y, ATTR_WHITE);
        print_at(timezones[idx].city, 36, y, ATTR_WHITE);
        int dc = 1;
        if (timezones[idx].country[0] != 0) {
            print_at(", ", 36, y, ATTR_WHITE);
            while (y >= 1) { dc++; break; }
        }
        print_at("  ", 36, y, ATTR_WHITE);
        print_at(timezones[idx].country, 36, y, ATTR_GRAY);
        y++;
    }
    if (tz_scroll > 0) {
        print_at(" ^ UP  -  Scroll up", 1, 21, ATTR_DIM);
    }
    if (tz_scroll + 15 < (int)NUM_TIMEZONES) {
        print_at(" v DOWN - Scroll down", 1, 22, ATTR_DIM);
    }
}

static void show_countdown(void) {
    int y;
    fill_rect(1, 22, ATTR_BW);
    y = 2;
    print_at("  COUNTDOWN TIMER", 0, y, ATTR_BG); y++;
    y++;
    if (cd_finished) {
        int blink = rtc_sec & 1;
        print_at("  ***  TIME IS UP!  ***", 20, y, blink ? ATTR_RW : ATTR_RED); y++;
        print_at("  Press [R] to reset  |  Any key to dismiss", 18, y, ATTR_WHITE); y++;
    } else if (cd_running) {
        int remain = cd_remaining;
        if (remain < 0) remain = 0;
        int rh = remain / 3600;
        int rm = (remain % 3600) / 60;
        int rs = remain % 60;
        print_at("  COUNTING DOWN", 28, y, ATTR_GREEN); y++;
        y++;
        print_time_2dig(rh, 34, y, ATTR_RED);
        putchar_at(':', 36, y, ATTR_RED);
        print_time_2dig(rm, 37, y, ATTR_RED);
        putchar_at(':', 39, y, ATTR_RED);
        print_time_2dig(rs, 40, y, ATTR_RED);
        y += 2;
        int total = cd_hours * 3600 + cd_minutes * 60 + cd_seconds;
        int pct = (total > 0) ? (100 - remain * 100 / total) : 0;
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        int bar = pct * 50 / 100;
        int j;
        for (j = 0; j < 50; j++) {
            putchar_at(j < bar ? 0xDB : 0xB1, 15 + j, y, (j < bar) ? ATTR_GREEN : ATTR_GRAY);
        }
        print_int(pct, 33, y + 1, ATTR_WHITE, 2);
        putchar_at('%', 35, y + 1, ATTR_WHITE);
        y += 3;
        print_at("  [SPACE] Pause  [R] Reset", 24, y, ATTR_WHITE);
        if (cd_remaining <= 0) {
            cd_finished = 1;
            cd_running = 0;
        }
    } else if (cd_input_stage > 0) {
        print_at("  SET COUNTDOWN: Enter 6 digits (HH:MM:SS)", 18, y, ATTR_WHITE); y++;
        y++;
        int j;
        for (j = 0; j < 6; j++) {
            int dx = 33 + (j > 2 ? j + 1 : j);
            if (j == 2 || j == 4) dx++;
            putchar_at(j < cd_input_stage ? '0' + cd_input_buf[j] : '_', dx, y, ATTR_CYAN);
        }
        putchar_at(':', 35, y, ATTR_CYAN);
        putchar_at(':', 38, y, ATTR_CYAN);
        y += 2;
        print_at("  Press [ENTER] when done  [BACKSPACE] to correct", 16, y, ATTR_WHITE);
    } else {
        print_at("  Press [S] to set a countdown timer", 20, y, ATTR_WHITE); y++;
        print_at("  Example: 01:30:00 = 1 hour 30 minutes", 19, y, ATTR_GRAY); y++;
    }
}

static void show_stopwatch(void) {
    int y;
    fill_rect(1, 22, ATTR_BW);
    y = 2;
    print_at("  STOPWATCH", 0, y, ATTR_BG); y++;
    y++;
    int m = sw_seconds / 60;
    int s = sw_seconds % 60;
    print_time_2dig(m, 34, y, ATTR_CYAN);
    putchar_at(':', 36, y, ATTR_CYAN);
    print_time_2dig(s, 37, y, ATTR_CYAN);
    putchar_at('.', 39, y, ATTR_CYAN);
    print_time_2dig((rtc_sec * 10) % 100, 40, y, ATTR_GREEN);
    y += 2;
    if (sw_running) {
        print_at("  STATUS: RUNNING", 28, y, ATTR_GREEN);
    } else {
        print_at("  STATUS: STOPPED", 28, y, ATTR_RED);
    }
    y += 2;
    print_at("  [SPACE] Start/Stop  [R] Reset  [L] Lap", 17, y, ATTR_WHITE);
    y += 2;
    if (sw_lap_count > 0) {
        print_at("  LAP TIMES:", 2, y, ATTR_YELLOW); y++;
        int i;
        for (i = 0; i < sw_lap_count && i < 8; i++) {
            int lm = sw_laps[i] / 60;
            int ls = sw_laps[i] % 60;
            print_at("  #", 3, y, ATTR_GRAY);
            print_int(i + 1, 6, y, ATTR_WHITE, 1);
            print_time_2dig(lm, 10, y, ATTR_CYAN);
            putchar_at(':', 12, y, ATTR_CYAN);
            print_time_2dig(ls, 13, y, ATTR_CYAN);
            y++;
        }
    }
}

static void show_alarm(void) {
    int y;
    fill_rect(1, 22, ATTR_BW);
    y = 2;
    print_at("  ALARM CLOCK", 0, y, ATTR_BG); y++;
    y++;
    print_at("  Current Time:", 6, y, ATTR_WHITE);
    print_time_2dig(rtc_hour, 22, y, ATTR_CYAN);
    putchar_at(':', 24, y, ATTR_CYAN);
    print_time_2dig(rtc_min, 25, y, ATTR_CYAN);
    putchar_at(':', 27, y, ATTR_CYAN);
    print_time_2dig(rtc_sec, 28, y, ATTR_CYAN);
    y += 2;
    print_at("  Alarm Set:", 6, y, ATTR_WHITE);
    print_time_2dig(alarm_hour, 18, y, ATTR_YELLOW);
    putchar_at(':', 20, y, ATTR_YELLOW);
    print_time_2dig(alarm_minute, 21, y, ATTR_YELLOW);
    if (alarm_triggered) {
        int blink = rtc_sec & 1;
        print_at("  <<< ALARM TRIGGERED! >>>", 30, y, blink ? ATTR_RW : ATTR_RED);
    }
    y += 2;
    print_at("  Status:", 6, y, ATTR_WHITE);
    if (alarm_enabled) {
        print_at("  ARMED", 15, y, ATTR_GREEN);
    } else {
        print_at("  DISARMED", 15, y, ATTR_RED);
    }
    y += 2;
    print_at("  [S] Set alarm time  [A] Arm/Disarm  [R] Reset alarm", 6, y, ATTR_WHITE); y++;
    if (alarm_input_stage > 0) {
        y++;
        int j;
        for (j = 0; j < 4; j++) {
            putchar_at(j < alarm_input_stage ? '0' + alarm_input_buf[j] : '_', 22 + j, y, ATTR_CYAN);
            if (j == 1) putchar_at(':', 24, y, ATTR_CYAN);
        }
        y++;
        print_at("  Enter 4 digits (HHMM) + ENTER", 16, y, ATTR_GRAY);
    }
}

static void show_dual_clock(void) {
    int y, h, m;
    fill_rect(1, 22, ATTR_BW);
    y = 2;
    print_at("  DUAL CLOCK COMPARISON", 0, y, ATTR_BG); y++;
    y++;
    print_at("  Clock A:", 8, y, ATTR_WHITE);
    apply_offset(rtc_hour, rtc_min, &h, &m, dual_offset1, dual_min1);
    print_at(dual_name1, 18, y, ATTR_YELLOW);
    print_time_2dig(h, 32, y, ATTR_CYAN);
    putchar_at(':', 34, y, ATTR_CYAN);
    print_time_2dig(m, 35, y, ATTR_CYAN);
    y++;
    print_at("  Clock B:", 8, y, ATTR_WHITE);
    apply_offset(rtc_hour, rtc_min, &h, &m, dual_offset2, dual_min2);
    print_at(dual_name2, 18, y, ATTR_YELLOW);
    print_time_2dig(h, 32, y, ATTR_CYAN);
    putchar_at(':', 34, y, ATTR_CYAN);
    print_time_2dig(m, 35, y, ATTR_CYAN);
    y += 2;
    print_at("  [+]/[-] adjust Clock A  |  [D]/[A] adjust Clock B", 4, y, ATTR_WHITE); y++;
    y++;
    print_at("  Quick reference:", 2, y, ATTR_GRAY); y++;
    int i;
    for (i = 0; i < (int)NUM_TIMEZONES && i < 14; i++) {
        int col = (i < 7) ? 0 : 40;
        int row = (i < 7) ? y + i : y + i - 7;
        if (row > 21) break;
        apply_offset(rtc_hour, rtc_min, &h, &m, timezones[i].offset_h, timezones[i].offset_m);
        print_at(timezones[i].name, 2 + col, row, ATTR_YELLOW);
        print_time_2dig(h, 8 + col, row, ATTR_CYAN);
        putchar_at(':', 10 + col, row, ATTR_CYAN);
        print_time_2dig(m, 11 + col, row, ATTR_CYAN);
        print_at(timezones[i].city, 14 + col, row, ATTR_WHITE);
    }
}

static void calibrate_rtc(void) {
    int tries = 0;
    while (cmos_update_in_progress() && tries < 10000) tries++;
    int s1 = read_cmos(0x00);
    do {
        while (cmos_update_in_progress());
        tries = 0;
        while (cmos_update_in_progress() && tries < 10000) tries++;
    } while (read_cmos(0x00) == s1);
    volatile int loops = 0;
    while (loops < 2000000) loops++;
}

static void update_timers(void) {
    read_rtc_full();
    if (rtc_sec != prev_second) {
        int delta = (rtc_sec - prev_second + 60) % 60;
        if (delta > 30) delta = 1;
        prev_second = rtc_sec;
        if (sw_running) {
            sw_seconds += delta;
        }
        if (cd_running && !cd_finished) {
            cd_remaining -= delta;
            if (cd_remaining <= 0) {
                cd_remaining = 0;
                cd_running = 0;
                cd_finished = 1;
            }
        }
        screen_dirty = 1;
        if (alarm_enabled && !alarm_triggered) {
            if (rtc_hour == alarm_hour && rtc_min == alarm_minute && rtc_sec < 2) {
                alarm_triggered = 1;
            }
        }
        {
            char buf[48];
            int pos = 0;
            int i;
            for (i = 0; i < 3; i++) buf[pos++] = ' ';
            if (rtc_hour < 10) buf[pos++] = '0'; else buf[pos++] = '0' + rtc_hour / 10;
            if (rtc_hour < 10) buf[pos++] = '0' + rtc_hour; else buf[pos++] = '0' + rtc_hour % 10;
            buf[pos++] = ':';
            if (rtc_min < 10) buf[pos++] = '0'; else buf[pos++] = '0' + rtc_min / 10;
            if (rtc_min < 10) buf[pos++] = '0' + rtc_min; else buf[pos++] = '0' + rtc_min % 10;
            buf[pos++] = ':';
            if (rtc_sec < 10) buf[pos++] = '0'; else buf[pos++] = '0' + rtc_sec / 10;
            if (rtc_sec < 10) buf[pos++] = '0' + rtc_sec; else buf[pos++] = '0' + rtc_sec % 10;
            buf[pos++] = ' ';
            buf[pos++] = 'U'; buf[pos++] = 'T'; buf[pos++] = 'C';
            buf[pos++] = ' ';
            if (current_mode == MODE_WORLD_CLOCK) {
                buf[pos++] = 'W'; buf[pos++] = 'L'; buf[pos++] = 'D';
            } else if (current_mode == MODE_STOPWATCH && sw_running) {
                int m = sw_seconds / 60; int s = sw_seconds % 60;
                buf[pos++] = 'S'; buf[pos++] = 'W'; buf[pos++] = ':';
                if (m < 10) buf[pos++] = '0'; else buf[pos++] = '0' + m / 10;
                if (m < 10) buf[pos++] = '0' + m; else buf[pos++] = '0' + m % 10;
                buf[pos++] = ':';
                if (s < 10) buf[pos++] = '0'; else buf[pos++] = '0' + s / 10;
                if (s < 10) buf[pos++] = '0' + s; else buf[pos++] = '0' + s % 10;
            } else if (current_mode == MODE_COUNTDOWN && cd_running) {
                int rh = cd_remaining / 3600;
                int rm = (cd_remaining % 3600) / 60;
                int rs = cd_remaining % 60;
                buf[pos++] = 'C'; buf[pos++] = 'D'; buf[pos++] = ':';
                if (rh < 10) buf[pos++] = '0'; else buf[pos++] = '0' + rh / 10;
                if (rh < 10) buf[pos++] = '0' + rh; else buf[pos++] = '0' + rh % 10;
                buf[pos++] = ':';
                if (rm < 10) buf[pos++] = '0'; else buf[pos++] = '0' + rm / 10;
                if (rm < 10) buf[pos++] = '0' + rm; else buf[pos++] = '0' + rm % 10;
                buf[pos++] = ':';
                if (rs < 10) buf[pos++] = '0'; else buf[pos++] = '0' + rs / 10;
                if (rs < 10) buf[pos++] = '0' + rs; else buf[pos++] = '0' + rs % 10;
            }
            buf[pos++] = '\n';
            buf[pos] = 0;
            serial_puts(buf);
        }
    }
}

static void handle_countdown_input(int key) {
    if (key == 's' || key == 'S') {
        if (!cd_running && !cd_finished) {
            cd_input_stage = 0;
            cd_input_stage = 1;
            cd_input_buf[0] = cd_input_buf[1] = cd_input_buf[2] = 0;
            cd_input_buf[3] = cd_input_buf[4] = cd_input_buf[5] = 0;
        }
        return;
    }
    if (cd_finished) {
        if (key == 'r' || key == 'R') {
            cd_finished = 0;
            cd_remaining = 0;
        }
        return;
    }
    if (cd_input_stage > 0) {
        if (key == '\n' && cd_input_stage == 6) {
            cd_hours = cd_input_buf[0] * 10 + cd_input_buf[1];
            cd_minutes = cd_input_buf[2] * 10 + cd_input_buf[3];
            cd_seconds = cd_input_buf[4] * 10 + cd_input_buf[5];
            if (cd_minutes > 59) cd_minutes = 59;
            if (cd_seconds > 59) cd_seconds = 59;
            cd_remaining = cd_hours * 3600 + cd_minutes * 60 + cd_seconds;
            cd_running = 1;
            cd_finished = 0;
            cd_input_stage = 0;
            return;
        }
        if (key >= '0' && key <= '9' && cd_input_stage < 6) {
            cd_input_buf[cd_input_stage++] = key - '0';
            return;
        }
        if (key == '\b' && cd_input_stage > 0) {
            cd_input_stage--;
            cd_input_buf[cd_input_stage] = 0;
            return;
        }
        return;
    }
    if (cd_running) {
        if (key == ' ') {
            cd_running = 0;
            return;
        }
        if (key == 'r' || key == 'R') {
            cd_running = 0;
            cd_remaining = cd_hours * 3600 + cd_minutes * 60 + cd_seconds;
            cd_finished = 0;
            return;
        }
        return;
    }
    if (!cd_running && !cd_finished) {
        if (key == ' ') {
            if (cd_remaining > 0) {
                cd_running = 1;
            }
            return;
        }
    }
}

static void handle_stopwatch_input(int key) {
    if (key == ' ') {
        sw_running = !sw_running;
        if (sw_running) sw_last_second = rtc_sec;
        return;
    }
    if (key == 'r' || key == 'R') {
        sw_running = 0;
        sw_seconds = 0;
        sw_lap_count = 0;
        return;
    }
    if (key == 'l' || key == 'L') {
        if (sw_running && sw_lap_count < 10) {
            sw_laps[sw_lap_count++] = sw_seconds;
        }
        return;
    }
}

static void handle_alarm_input(int key) {
    if (key == 's' || key == 'S') {
        alarm_input_stage = 0;
        alarm_input_stage = 1;
        alarm_input_buf[0] = alarm_input_buf[1] = 0;
        alarm_input_buf[2] = alarm_input_buf[3] = 0;
        return;
    }
    if (key == 'a' || key == 'A') {
        if (!alarm_input_stage) {
            alarm_enabled = !alarm_enabled;
            alarm_triggered = 0;
        }
        return;
    }
    if (key == 'r' || key == 'R') {
        alarm_triggered = 0;
        return;
    }
    if (alarm_input_stage > 0) {
        if (key == '\n' && alarm_input_stage == 4) {
            alarm_hour = alarm_input_buf[0] * 10 + alarm_input_buf[1];
            alarm_minute = alarm_input_buf[2] * 10 + alarm_input_buf[3];
            if (alarm_hour > 23) alarm_hour = 23;
            if (alarm_minute > 59) alarm_minute = 59;
            alarm_input_stage = 0;
            return;
        }
        if (key >= '0' && key <= '9' && alarm_input_stage < 4) {
            alarm_input_buf[alarm_input_stage++] = key - '0';
            return;
        }
        if (key == '\b' && alarm_input_stage > 0) {
            alarm_input_stage--;
            alarm_input_buf[alarm_input_stage] = 0;
            return;
        }
    }
}

static void handle_dual_clock_input(int key) {
    if (key == '+') {
        dual_offset1++;
        if (dual_offset1 > 14) dual_offset1 = 14;
        return;
    }
    if (key == '-') {
        dual_offset1--;
        if (dual_offset1 < -12) dual_offset1 = -12;
        return;
    }
    if (key == 'd' || key == 'D') {
        dual_offset2++;
        if (dual_offset2 > 14) dual_offset2 = 14;
        return;
    }
    if (key == 'a' || key == 'A') {
        dual_offset2--;
        if (dual_offset2 < -12) dual_offset2 = -12;
        return;
    }
}

void kernel_main(void) {
    int i;
    for (i = 0; i < VGA_SIZE; i++) VGA_ADDR[i] = 0x0720;
    serial_init();
    serial_puts("\n=== TimerOS v2.0 - Global Time System ===\n");
    serial_puts("Booting real-time clock subsystem...\n");
    calibrate_rtc();
    read_rtc_full();
    prev_second = rtc_sec;
    draw_header();
    serial_puts("System ready. Awaiting input.\n");
    while (1) {
        int key = 0;
        while (kb_hit()) {
            key = get_keypress();
            if (key != 0) break;
        }
        if (key == 27) {
            for (i = 0; i < VGA_SIZE; i++) VGA_ADDR[i] = 0x0720;
            print_at(" TimerOS v2.0 halted.  System safe to power off.", 8, 12, ATTR_WHITE);
            serial_puts("\nTimerOS shutdown complete.\n");
            break;
        }
        if (key >= '1' && key <= '5') {
            current_mode = key - '1';
            if (current_mode >= MODE_COUNT) current_mode = MODE_WORLD_CLOCK;
            tz_scroll = 0;
            screen_dirty = 1;
            draw_header();
        }
        if (key == -KEY_UP && current_mode == MODE_WORLD_CLOCK) {
            if (tz_scroll > 0) { tz_scroll--; screen_dirty = 1; }
        }
        if (key == -KEY_DOWN && current_mode == MODE_WORLD_CLOCK) {
            if (tz_scroll + 15 < (int)NUM_TIMEZONES) { tz_scroll++; screen_dirty = 1; }
        }
        if (current_mode == MODE_COUNTDOWN) { int old = cd_input_stage; handle_countdown_input(key); if (cd_input_stage != old || key != 0) screen_dirty = 1; }
        if (current_mode == MODE_STOPWATCH) { handle_stopwatch_input(key); if (key != 0) screen_dirty = 1; }
        if (current_mode == MODE_ALARM) { int old = alarm_input_stage; handle_alarm_input(key); if (alarm_input_stage != old || key != 0) screen_dirty = 1; }
        if (current_mode == MODE_DUAL_CLOCK) { handle_dual_clock_input(key); if (key != 0) screen_dirty = 1; }
        update_timers();
        if (screen_dirty) {
            switch (current_mode) {
                case MODE_WORLD_CLOCK: show_world_clock(); break;
                case MODE_COUNTDOWN: show_countdown(); break;
                case MODE_STOPWATCH: show_stopwatch(); break;
                case MODE_ALARM: show_alarm(); break;
                case MODE_DUAL_CLOCK: show_dual_clock(); break;
            }
            screen_dirty = 0;
        }
        {
            volatile int d = 0;
            while (d < 50000) d++;
        }
    }
}
