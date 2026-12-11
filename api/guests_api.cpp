/* ViriDrop: the owner's commands for guest access (see services/guests.h).
 *
 *   /jg?pw=x                              -> {"now":T,"guests":[{"gid":N,"name":"…","lv":L,"exp":T,"last":T,"code":"…"},…]}
 *   /ga?pw=x&name=ABC%20Irrigation&lv=2&dur=10080
 *                                         -> {"result":1,"gid":N,"code":"<32 hex>"}
 *        lv: 1 view, 2 run & test, 3 full; dur: minutes until it ends (0 = until removed)
 *   /dg?pw=x&gid=N                        -> {"result":1}
 *
 * Owner only: a guest code never reaches these (guests_request_allowed() refuses them).
 */
#include "handler_context.h"
#include "handlers.h"
#include "../services/guests.h"

#include <cstdlib>
#include <cstring>

void server_json_guests(OTF_PARAMS_DEF) {
	if (!process_password(OTF_PARAMS)) return;
	begin_response(res);
	print_header(OTF_PARAMS);
	bfill.emit_p(PSTR("{\"now\":$L,\"guests\":["), (uint32_t)os.now_tz());
	bool comma = false;
	GuestRecord g;
	for (int i = 0; i < MAX_GUESTS; i++) {
		if (!guests_get(i, g)) continue;
		strncpy(tmp_buffer, g.name, GUEST_NAME_LEN + 1);
		strReplaceQuoteBackslash(tmp_buffer);
		if (comma) bfill.emit_p(PSTR(","));
		comma = true;
		bfill.emit_p(PSTR("{\"gid\":$D,\"name\":\"$S\",\"lv\":$D,\"exp\":$L,\"last\":$L,\"code\":\"$S\"}"),
			i, tmp_buffer, g.level, g.expires, g.last_used, g.code);
	}
	bfill.emit_p(PSTR("]}"));
	handle_return(HTML_OK);
}

void server_add_guest(OTF_PARAMS_DEF) {
	if (!process_password(OTF_PARAMS)) return;
	char name[GUEST_NAME_LEN + 1] = {0};
	if (findKeyVal(FKV_SOURCE, tmp_buffer, TMP_BUFFER_SIZE, PSTR("name"), true)) {
		strReplaceQuoteBackslash(tmp_buffer);
		strncpy(name, tmp_buffer, GUEST_NAME_LEN);
	}
	if (!name[0]) handle_return(HTML_DATA_MISSING);
	if (!findKeyVal(FKV_SOURCE, tmp_buffer, TMP_BUFFER_SIZE, PSTR("lv"), true)) handle_return(HTML_DATA_MISSING);
	long level = strtol(tmp_buffer, nullptr, 10);
	if (level < GUEST_VIEW || level > GUEST_FULL) handle_return(HTML_DATA_OUTOFBOUND);
	long minutes = 0;
	if (findKeyVal(FKV_SOURCE, tmp_buffer, TMP_BUFFER_SIZE, PSTR("dur"), true)) minutes = strtol(tmp_buffer, nullptr, 10);
	if (minutes < 0 || minutes > 525600L) handle_return(HTML_DATA_OUTOFBOUND);  // at most a year
	const uint32_t expires = minutes ? (uint32_t)os.now_tz() + (uint32_t)minutes * 60 : 0;
	char code[GUEST_CODE_LEN + 1];
	const int slot = guests_add(name, (uint8_t)level, expires, code);
	if (slot < 0) handle_return(HTML_DATA_OUTOFBOUND);  // list full (or storage failed)
	begin_response(res);
	print_header(OTF_PARAMS);
	bfill.emit_p(PSTR("{\"result\":1,\"gid\":$D,\"code\":\"$S\"}"), slot, code);
	handle_return(HTML_OK);
}

void server_delete_guest(OTF_PARAMS_DEF) {
	if (!process_password(OTF_PARAMS)) return;
	if (!findKeyVal(FKV_SOURCE, tmp_buffer, TMP_BUFFER_SIZE, PSTR("gid"), true)) handle_return(HTML_DATA_MISSING);
	char* end = nullptr;
	const long gid = strtol(tmp_buffer, &end, 10);
	if (!tmp_buffer[0] || *end || gid < 0 || gid >= MAX_GUESTS) handle_return(HTML_DATA_OUTOFBOUND);
	handle_return(guests_remove((int)gid) ? HTML_SUCCESS : HTML_DATA_OUTOFBOUND);
}
