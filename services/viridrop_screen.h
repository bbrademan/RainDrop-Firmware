#pragma once
// ViriDrop board: what the optional OLED shows (see viridrop_display.h for the drawing).
// All of these do nothing when no display is fitted.
#include "../types.h"

/** Redraw the status screen; call once a second from the main loop. */
void viridrop_screen_update(time_os_t now);
/** Show a message (small line over a big one) until viridrop_screen_clear() or ms elapse (0 = until cleared). */
void viridrop_screen_message(const char *line1, const char *line2, uint32_t ms = 0);
/** Show the info page (version, address, Wi-Fi, remote access, controller ID) for ms. */
void viridrop_screen_info(uint32_t ms);
/** Back to the status screen at once. */
void viridrop_screen_clear();
