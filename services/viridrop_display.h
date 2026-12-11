#pragma once
// ViriDrop status screen for the optional 128x64 OLED (SSD1306 / SSD1309).
// The firmware fills a VdScreen from its state once a second; vd_render() only draws,
// so it can also be previewed off-device.
#include <stdint.h>

class OLEDDisplay;

#define VD_MAX_ZONES 17

enum VdZone : uint8_t { VD_ZONE_OFF = 0, VD_ZONE_ON, VD_ZONE_WAITING, VD_ZONE_HIDDEN, VD_ZONE_MASTER_OFF, VD_ZONE_MASTER_ON };

struct VdScreen {
	char date[16];        // "Fri, Dec 11"
	char clock[6];        // "12:06"
	char ampm[3];         // "PM"
	int8_t bars;          // Wi-Fi signal 1-4; 0 = not connected; -1 = setup network on
	char title[24];       // main line; empty = idle (big clock)
	char title_right[10]; // countdown on the main line, e.g. "4:12"
	char detail[40];      // small line under the title (cut to fit)
	char detail_right[12];// right end of the small line, e.g. "+2 more"
	bool alert;           // fault: title drawn inverted
	uint8_t nzones;       // outputs shown in the strip (up to VD_MAX_ZONES)
	uint8_t zone[VD_MAX_ZONES];
	char foot_left[28];   // e.g. "192.168.1.37" or "240 mA"
	char foot_right[14];  // e.g. "Water 100%"
};

/** Normal status screen. */
void vd_render(OLEDDisplay &d, const VdScreen &s);
/** Up to 5 short lines in small type (the B3 info page). */
void vd_render_lines(OLEDDisplay &d, const char *const *lines, uint8_t n);
/** A small line over a big one, centred (button feedback, e.g. "Release now for" / "Factory reset"). */
void vd_render_message(OLEDDisplay &d, const char *line1, const char *line2);
