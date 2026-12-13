/*
 * oled_vert.h
 *
 * Upright text on an OLED panel that is mounted rotated by 90 degrees
 * (eg. a Gotek front panel installed vertically in a tower case).
 *
 * Included by lcd_stm32f105.c and lcd_at32f435.c, after the declarations
 * of text[], lcd_rows, lcd_columns and oled_height.
 *
 * The logical (upright) image is oled_height pixels wide and 128 tall. It is
 * rotated 90 degrees clockwise onto the physical 128 x oled_height panel:
 *     physical(col, row) = logical(x = row, y = 127 - col)
 * Combine with display-type "-rotate" for anticlockwise.
 *
 * Text is rendered with a 3x5 font, each font row drawn two pixels high
 * (3x10 glyphs, 4x12 cells), so a 128x32 panel gives 8 characters per line.
 * Each non-empty UI text row is one line, except the status row (image
 * number / track info) and the info row (eg. "MFM DS/DD 80T") which are each
 * split into two lines. Any line longer than the panel is wide scrolls
 * horizontally (pause, scroll to end, pause, restart).
 */

#define VERT_CELL_W      4u  /* glyph advance, pixels */
#define VERT_GLYPH_H    10u  /* glyph height: 5 font rows, doubled */
#define VERT_LINE_H     12u  /* line pitch, pixels */
#define VERT_ROW_GAP     6u  /* extra gap between UI text rows */
#define VERT_LENGTH    128u  /* long axis of the panel */
#define VERT_MAX_LINES   6u  /* 4 text rows; rows 1 and 2 use two lines */
#define VERT_STATUS_ROW  1u  /* image number / track info: split by column */
#define VERT_SPLIT_COL   8u  /* see wp_column in main.c (lcd_columns > 16) */
#define VERT_INFO_ROW    2u  /* image/volume info: split at a word break */
#define VERT_PAUSE_MS  1500u /* pause at each end of a scroll */
#define VERT_MS_PER_PX   40u /* scroll speed */

#define oled_vertical() (ff_cfg.display_type & DISPLAY_vertical)

/* 3x5 glyphs for 0x20-0x5f. Five rows, three bits each (MSB = left pixel).
 * Lower-case letters are drawn as upper case. */
#define GL(a,b,c,d,e) \
    (((a)<<12)|((b)<<9)|((c)<<6)|((d)<<3)|(e))
static const uint16_t vert_font[64] = {
    /* 20 */ GL(0,0,0,0,0), GL(2,2,2,0,2), GL(5,5,0,0,0), GL(5,7,5,7,5),
    /* 24 */ GL(3,6,2,3,6), GL(5,1,2,4,5), GL(2,5,2,5,3), GL(2,2,0,0,0),
    /* 28 */ GL(1,2,2,2,1), GL(4,2,2,2,4), GL(0,5,2,5,0), GL(0,2,7,2,0),
    /* 2C */ GL(0,0,0,2,4), GL(0,0,7,0,0), GL(0,0,0,0,2), GL(1,1,2,4,4),
    /* 30 */ GL(7,5,5,5,7), GL(2,6,2,2,7), GL(6,1,2,4,7), GL(6,1,2,1,6),
    /* 34 */ GL(5,5,7,1,1), GL(7,4,6,1,6), GL(3,4,7,5,7), GL(7,1,2,2,2),
    /* 38 */ GL(7,5,7,5,7), GL(7,5,7,1,6), GL(0,2,0,2,0), GL(0,2,0,2,4),
    /* 3C */ GL(1,2,4,2,1), GL(0,7,0,7,0), GL(4,2,1,2,4), GL(6,1,2,0,2),
    /* 40 */ GL(2,5,7,4,3), GL(2,5,7,5,5), GL(6,5,6,5,6), GL(3,4,4,4,3),
    /* 44 */ GL(6,5,5,5,6), GL(7,4,6,4,7), GL(7,4,6,4,4), GL(3,4,5,5,3),
    /* 48 */ GL(5,5,7,5,5), GL(7,2,2,2,7), GL(1,1,1,5,2), GL(5,5,6,5,5),
    /* 4C */ GL(4,4,4,4,7), GL(5,7,7,5,5), GL(6,5,5,5,5), GL(2,5,5,5,2),
    /* 50 */ GL(6,5,6,4,4), GL(2,5,5,6,3), GL(6,5,6,5,5), GL(3,4,2,1,6),
    /* 54 */ GL(7,2,2,2,2), GL(5,5,5,5,7), GL(5,5,5,5,2), GL(5,5,7,7,5),
    /* 58 */ GL(5,5,2,5,5), GL(5,5,2,2,2), GL(7,1,2,4,7), GL(3,2,2,2,3),
    /* 5C */ GL(4,4,2,1,1), GL(6,2,2,2,6), GL(2,5,0,0,0), GL(0,0,0,0,7),
};
#undef GL

struct vert_line {
    const char *s;
    uint8_t n;    /* characters */
    uint8_t y;    /* top pixel row in the logical image */
    uint8_t off;  /* horizontal scroll offset, pixels */
};
static struct vert_line vert_lines[VERT_MAX_LINES];
static uint8_t vert_nr_lines;
static char vert_str[VERT_MAX_LINES][41]; /* squeezed copy of each line */
static time_t vert_base[VERT_MAX_LINES];  /* scroll start time of each line */

/* Length of the panel that is visible through the front-panel cutout when
 * hidetop is not in use: -narrow[er] hides the bottom of the view. */
static unsigned int vert_visible_len(void)
{
    return (ff_cfg.display_type & DISPLAY_narrower) ? 96
        : (ff_cfg.display_type & DISPLAY_narrow) ? 108
        : VERT_LENGTH;
}

/* Visible area of the (upright) view as pixel rows [*base, *limit).
 * "-hidetopN" hides the top N rows (a bare "-hidetop" hides as many rows as
 * -narrow[er] would hide, but at the top instead of the bottom). */
static void vert_area(unsigned int *base, unsigned int *limit)
{
    unsigned int h = (ff_cfg.display_type & DISPLAY_hidetop_mask)
        >> _DISPLAY_hidetop;

    if (h == 0) {
        *base = 0;
        *limit = vert_visible_len();
        return;
    }
    if (h == DISPLAY_hidetop_narrow)
        h = VERT_LENGTH - vert_visible_len();
    *base = h;
    *limit = VERT_LENGTH;
}

static uint8_t vert_touched; /* bitmap of line slots used this refresh */

/* Copy s[from..to) into dst, squeezing runs of spaces and trimming both
 * ends. Returns the resulting length. */
static unsigned int vert_squeeze(
    char *dst, const char *s, unsigned int from, unsigned int to)
{
    unsigned int i, len = 0;

    for (i = from; (i < to) && (s[i] != '\0'); i++) {
        if ((s[i] == ' ') && ((len == 0) || (dst[len-1] == ' ')))
            continue;
        dst[len++] = s[i];
    }
    while ((len != 0) && (dst[len-1] == ' '))
        len--;
    dst[len] = '\0';
    return len;
}

/* Choose where to break a (squeezed) line of len chars into two lines of at
 * most one panel-width each: after a space, '/' or ':'. Prefers the longest
 * first line for which the remainder also fits. On return the first line is
 * s[0..*n1) and the second is s[*start2..len). Returns FALSE if the text
 * fits on a single line. */
static bool_t vert_break(
    const char *s, unsigned int len, unsigned int *n1, unsigned int *start2)
{
    unsigned int cpl = oled_height / VERT_CELL_W;
    unsigned int pass, i, a, b;
    bool_t found = FALSE;

    if (len <= cpl)
        return FALSE;

    *n1 = *start2 = cpl; /* fallback: hard break */
    for (pass = 0; (pass < 2) && !found; pass++) {
        for (i = 1; i < len; i++) {
            if (s[i] == ' ') {
                a = i;
                b = i + 1;
            } else if ((s[i-1] == '/') || (s[i-1] == ':')) {
                a = b = i;
            } else {
                continue;
            }
            if (a > cpl)
                break;
            if ((pass == 0) && ((len - b) > cpl))
                continue;
            *n1 = a;
            *start2 = b;
            found = TRUE;
        }
    }
    return TRUE;
}

/* Place one line of text, with its own scroll state, at *py. Each line has
 * a fixed slot so that its scroll state survives other lines coming and
 * going. Returns FALSE if the line does not fit in the visible area. */
static bool_t vert_emit(
    unsigned int slot, const char *src, unsigned int len, time_t now,
    unsigned int *py, unsigned int limit, unsigned int gap)
{
    unsigned int tw, excess, scroll_ms, period, el, off = 0;
    int32_t d;

    /* Restart the scroll whenever the text changes. */
    if ((memcmp(src, vert_str[slot], len) != 0)
        || (vert_str[slot][len] != '\0')) {
        memcpy(vert_str[slot], src, len);
        vert_str[slot][len] = '\0';
        vert_base[slot] = now;
    }
    vert_touched |= 1u << slot;
    if ((*py + VERT_LINE_H) > limit)
        return FALSE;

    tw = len * VERT_CELL_W;
    if (tw > oled_height) {
        excess = tw - oled_height;
        scroll_ms = excess * VERT_MS_PER_PX;
        period = 2*VERT_PAUSE_MS + scroll_ms;
        d = time_since(vert_base[slot]);
        el = (d > 0) ? (unsigned int)d / time_ms(1) : 0;
        if (el >= period) {
            el %= period;
            vert_base[slot] = time_sub(now, time_ms(el));
        }
        off = (el < VERT_PAUSE_MS) ? 0
            : (el < (VERT_PAUSE_MS + scroll_ms))
            ? (el - VERT_PAUSE_MS) / VERT_MS_PER_PX
            : excess;
    }

    vert_lines[vert_nr_lines].s = vert_str[slot];
    vert_lines[vert_nr_lines].n = len;
    vert_lines[vert_nr_lines].y = *py;
    vert_lines[vert_nr_lines].off = off;
    vert_nr_lines++;
    *py += VERT_LINE_H + gap;
    return TRUE;
}

/* Build vert_lines[] from the UI's text rows, confined to the visible part
 * of the panel, and compute each line's scroll offset. Called once at the
 * start of each display refresh. */
static void vert_layout(void)
{
    /* First line slot of each UI text row. Rows 1 and 2 have a second slot. */
    static const uint8_t row_slot[4] = { 0, 1, 3, 5 };
    unsigned int base, limit, y;
    unsigned int r, slot, len, len2, n1, start2;
    time_t now = time_now();
    const char *s;
    char tmp[41], tmp2[41];

    vert_area(&base, &limit);
    y = base;
    vert_nr_lines = 0;
    vert_touched = 0;
    for (r = 0; (r < lcd_rows) && (r < 4); r++) {
        s = text[r];
        slot = row_slot[r];

        if ((r == VERT_STATUS_ROW) && (lcd_columns > VERT_SPLIT_COL)
            && (s[VERT_SPLIT_COL-1] == ' ')) {
            /* Image number on one line, track info below. */
            len = vert_squeeze(tmp, s, 0, VERT_SPLIT_COL);
            len2 = vert_squeeze(tmp2, s, VERT_SPLIT_COL, lcd_columns);
            if (len != 0) {
                if (!vert_emit(slot, tmp, len, now, &y, limit, 0))
                    break;
            }
            if (len2 != 0) {
                if (!vert_emit(slot+1, tmp2, len2, now, &y, limit,
                               VERT_ROW_GAP))
                    break;
            } else {
                y += VERT_ROW_GAP;
            }
            continue;
        }

        len = vert_squeeze(tmp, s, 0, lcd_columns);
        if (len == 0)
            continue;

        if ((r == VERT_INFO_ROW) && vert_break(tmp, len, &n1, &start2)) {
            /* Info row: two lines. */
            if (!vert_emit(slot, tmp, n1, now, &y, limit, 0))
                break;
            if (!vert_emit(slot+1, tmp + start2, len - start2, now, &y,
                           limit, VERT_ROW_GAP))
                break;
            continue;
        }

        if (!vert_emit(slot, tmp, len, now, &y, limit, VERT_ROW_GAP))
            break;
    }

    /* Forget lines that are not displayed, so their scrolls restart. */
    for (slot = 0; slot < VERT_MAX_LINES; slot++)
        if (!(vert_touched & (1u << slot)))
            vert_str[slot][0] = '\0';
}

/* Generate one 128-byte SSD1306 page (8 pixel rows) into dst[]. */
static void oled_vert_page(uint8_t *dst, unsigned int page)
{
    unsigned int c, b, j, ly, gy, x, ci, gx, ch;
    const struct vert_line *l;
    uint8_t v;

    for (c = 0; c < 128; c++) {
        ly = VERT_LENGTH - 1 - c;
        l = NULL;
        for (j = 0; j < vert_nr_lines; j++) {
            if ((ly >= vert_lines[j].y)
                && (ly < (vert_lines[j].y + VERT_LINE_H))) {
                l = &vert_lines[j];
                break;
            }
        }
        v = 0;
        if (l && ((gy = ly - l->y) < VERT_GLYPH_H)) {
            gy /= 2; /* each font row is two pixels high */
            for (b = 0; b < 8; b++) {
                x = page*8 + b + l->off;
                ci = x / VERT_CELL_W;
                gx = x % VERT_CELL_W;
                if ((ci >= l->n) || (gx >= 3))
                    continue;
                ch = (uint8_t)l->s[ci];
                if ((ch >= 'a') && (ch <= 'z'))
                    ch -= 0x20;
                if ((ch < 0x20) || (ch > 0x5f))
                    ch = '?';
                if (vert_font[ch - 0x20] & (1u << (14 - (gy*3 + gx))))
                    v |= 1u << b;
            }
        }
        dst[c] = v;
    }
}
