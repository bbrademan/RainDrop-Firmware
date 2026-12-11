#pragma once

/* ViriDrop: limited access for other people (for example an irrigation company), without
 * sharing the owner's password. Each guest gets a random code that works in place of the
 * password (pw=<code>), with one of three levels and an optional end time. The controller
 * checks the code and the level on every command (api/http.cpp process_password), so
 * removing a guest takes effect at once, at home and through remote access.
 *
 * Stored in GUESTS_FILENAME (removed on factory reset); at most MAX_GUESTS.
 */

#include <stdint.h>
#include "OpenThingsFramework.h"

#define MAX_GUESTS           8
#define GUEST_CODE_LEN       32   // hex characters
#define GUEST_NAME_LEN       24

enum GuestLevel : uint8_t {
	GUEST_NONE = 0,     // the owner (or no guest code was used)
	GUEST_VIEW = 1,     // see status, programs, zones and history
	GUEST_OPERATE = 2,  // plus run, stop and test zones and programs, rain delay
	GUEST_FULL = 3,     // plus change programs, zones and everyday settings
};

struct GuestRecord {
	uint8_t used;
	uint8_t level;
	char code[GUEST_CODE_LEN + 1];
	char name[GUEST_NAME_LEN + 1];
	uint32_t expires;    // controller-local time (os.now_tz()); 0 = until removed
	uint32_t last_used;  // controller-local time of the last command; 0 = never
};

/** Level of the guest whose code the current request used (GUEST_NONE for the owner).
 *  Set by process_password() for each request. */
extern uint8_t g_guest_level;

/** Finds an active (not expired) guest by code; returns its slot or -1. */
int guests_find(const char* code, uint32_t now);

/** Records that a guest used the controller (written at most every few minutes). */
void guests_touch(int slot, uint32_t now);

/** May a guest of this level run this request? (path, plus parameters for /cv and /co) */
bool guests_request_allowed(uint8_t level, const OTF::Request& req);

/** Adds a guest; returns its slot, or -1 when the list is full or storage failed. */
int guests_add(const char* name, uint8_t level, uint32_t expires, char* code_out);

/** Removes the guest with this slot index; returns false if there was none. */
bool guests_remove(int slot);

/** Reads one guest record (false if the slot is empty or out of range). */
bool guests_get(int slot, GuestRecord& out);
