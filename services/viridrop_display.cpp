#include "viridrop_display.h"
#if defined(ARDUINO) || defined(VD_SIM)
#if defined(ARDUINO)
#include <OLEDDisplay.h>
#else
#include "OLEDDisplay.h"
#endif

// Layout (pixels), 128 x 64:
//   0-11  date (left) and Wi-Fi signal (right)
//  14-43  big clock when idle, otherwise title (+ countdown) and a detail line
//  46-52  one cell per zone: filled = watering, outline = waiting, small bar = off;
//         the master valve has its own marks (notched when open, a bar with posts when closed)
//  53-63  footer: address or current (left), water level (right)
static const uint8_t TOP_Y = 0, MAIN_Y = 13, STRIP_Y = 45, STRIP_H = 7, FOOT_Y = 52;

#include <string.h>

/** Draw text cut to fit max_w pixels (ending in ".." when cut), in the current font and alignment. */
static void draw_fit(OLEDDisplay &d, int16_t x, int16_t y, int16_t max_w, const char *text) {
	char buf[48];
	strncpy(buf, text, sizeof(buf) - 1);
	buf[sizeof(buf) - 1] = 0;
	size_t len = strlen(buf);
	if (d.getStringWidth(buf, len) > max_w) {
		while (len > 0) {
			buf[--len] = 0;
			char tmp[52];
			memcpy(tmp, buf, len);
			while (len && tmp[len - 1] == ' ') len--;  // no space before the dots
			memcpy(tmp + len, "..", 3);
			if (d.getStringWidth(tmp, len + 2) <= max_w) { strcpy(buf, tmp); break; }
		}
	}
	d.drawString(x, y, buf);
}

static void draw_signal(OLEDDisplay &d, int8_t bars) {
	const int16_t x0 = 113, base = 10;
	if (bars < 0) {  // setup network: a small "AP" tag
		d.setFont(ArialMT_Plain_10);
		d.setTextAlignment(TEXT_ALIGN_RIGHT);
		d.drawString(127, TOP_Y, "Setup");
		return;
	}
	if (bars == 0) {
		d.setFont(ArialMT_Plain_10);
		d.setTextAlignment(TEXT_ALIGN_RIGHT);
		d.drawString(127, TOP_Y, "No Wi-Fi");
		return;
	}
	for (uint8_t i = 0; i < 4; i++) {
		const int16_t h = 3 + i * 2, x = x0 + i * 4;
		if (i < bars) d.fillRect(x, base - h + 1, 3, h);
		else d.drawHorizontalLine(x, base, 3);  // empty bar: just its foot
	}
}

static void draw_strip(OLEDDisplay &d, const VdScreen &s) {
	const uint8_t n = s.nzones > VD_MAX_ZONES ? VD_MAX_ZONES : s.nzones;
	if (!n) return;
	const int16_t pitch = 7, w = 6;
	const int16_t x0 = (128 - (n * pitch - 1)) / 2;
	for (uint8_t i = 0; i < n; i++) {
		const int16_t x = x0 + i * pitch;
		switch (s.zone[i]) {
		case VD_ZONE_ON:      d.fillRect(x, STRIP_Y, w, STRIP_H); break;
		case VD_ZONE_WAITING: d.drawRect(x, STRIP_Y, w, STRIP_H); break;
		case VD_ZONE_HIDDEN:  d.setPixel(x + w / 2, STRIP_Y + STRIP_H - 1); break;
		case VD_ZONE_MASTER_ON:   // filled, with a notch in the top: the master valve is open
			d.fillRect(x, STRIP_Y, w, STRIP_H);
			d.setColor(BLACK);
			d.fillRect(x + 2, STRIP_Y, 2, 3);
			d.setColor(WHITE);
			break;
		case VD_ZONE_MASTER_OFF:  // bar with two posts: the master valve, closed
			d.drawHorizontalLine(x, STRIP_Y + STRIP_H - 2, w);
			d.drawHorizontalLine(x, STRIP_Y + STRIP_H - 1, w);
			d.drawVerticalLine(x, STRIP_Y + 2, STRIP_H - 4);
			d.drawVerticalLine(x + w - 1, STRIP_Y + 2, STRIP_H - 4);
			break;
		default:              d.drawHorizontalLine(x, STRIP_Y + STRIP_H - 2, w); d.drawHorizontalLine(x, STRIP_Y + STRIP_H - 1, w); break;
		}
	}
}

void vd_render(OLEDDisplay &d, const VdScreen &s) {
	d.clear();
	d.setColor(WHITE);

	// Top line.
	d.setFont(ArialMT_Plain_10);
	d.setTextAlignment(TEXT_ALIGN_LEFT);
	d.drawString(0, TOP_Y, s.date);
	draw_signal(d, s.bars);

	// Main area.
	if (!s.title[0]) {
		// Idle: big clock, centred together with AM/PM.
		d.setFont(ArialMT_Plain_24);
		const uint16_t wc = d.getStringWidth(s.clock);
		d.setFont(ArialMT_Plain_10);
		const uint16_t wa = d.getStringWidth(s.ampm);
		const int16_t x = (128 - (wc + 3 + wa)) / 2;
		d.setFont(ArialMT_Plain_24);
		d.setTextAlignment(TEXT_ALIGN_LEFT);
		d.drawString(x, MAIN_Y + 1, s.clock);
		d.setFont(ArialMT_Plain_10);
		d.drawString(x + wc + 3, MAIN_Y + 13, s.ampm);
	} else {
		d.setFont(ArialMT_Plain_16);
		d.setTextAlignment(TEXT_ALIGN_LEFT);
		uint16_t wr = 0;
		if (s.title_right[0]) {
			wr = d.getStringWidth(s.title_right);
		}
		if (s.alert) {
			d.fillRect(0, MAIN_Y + 1, 128, 17);
			d.setColor(BLACK);
		}
		draw_fit(d, s.alert ? 3 : 0, MAIN_Y, 128 - wr - (s.alert ? 10 : 6), s.title);
		if (wr) {
			d.setTextAlignment(TEXT_ALIGN_RIGHT);
			d.drawString(s.alert ? 125 : 128, MAIN_Y, s.title_right);
		}
		d.setColor(WHITE);
		d.setFont(ArialMT_Plain_10);
		d.setTextAlignment(TEXT_ALIGN_LEFT);
		int16_t wdr = 0;
		if (s.detail_right[0]) {
			d.setTextAlignment(TEXT_ALIGN_RIGHT);
			d.drawString(128, MAIN_Y + 18, s.detail_right);
			wdr = d.getStringWidth(s.detail_right) + 6;
			d.setTextAlignment(TEXT_ALIGN_LEFT);
		}
		draw_fit(d, 0, MAIN_Y + 18, 128 - wdr, s.detail);
	}

	draw_strip(d, s);

	// Footer.
	d.setFont(ArialMT_Plain_10);
	d.setTextAlignment(TEXT_ALIGN_LEFT);
	d.setTextAlignment(TEXT_ALIGN_RIGHT);
	d.drawString(128, FOOT_Y, s.foot_right);
	const int16_t wfr = s.foot_right[0] ? d.getStringWidth(s.foot_right) + 6 : 0;
	d.setTextAlignment(TEXT_ALIGN_LEFT);
	draw_fit(d, 0, FOOT_Y, 128 - wfr, s.foot_left);
	d.setTextAlignment(TEXT_ALIGN_LEFT);
}

void vd_render_lines(OLEDDisplay &d, const char *const *lines, uint8_t n) {
	d.clear();
	d.setColor(WHITE);
	d.setFont(ArialMT_Plain_10);
	d.setTextAlignment(TEXT_ALIGN_LEFT);
	for (uint8_t i = 0; i < n && i < 5; i++) draw_fit(d, 0, i * 13 - (i ? 1 : 0), 128, lines[i]);
}

void vd_render_message(OLEDDisplay &d, const char *line1, const char *line2) {
	d.clear();
	d.setColor(WHITE);
	d.setTextAlignment(TEXT_ALIGN_CENTER);
	d.setFont(ArialMT_Plain_10);
	draw_fit(d, 64, 14, 128, line1);
	d.setFont(ArialMT_Plain_16);
	draw_fit(d, 64, 30, 128, line2);
	d.setTextAlignment(TEXT_ALIGN_LEFT);
}

#endif  // ARDUINO || VD_SIM
