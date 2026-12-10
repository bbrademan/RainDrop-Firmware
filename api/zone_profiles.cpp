/* ViriDrop: what each zone waters, as the owner described it in the app's zone setup
 * ("describe the yard"). The firmware only stores these answers for the app; scheduling
 * does not use them.
 *
 *   /jz?pw=x                  -> {"zp":[[plant,sun,soil,head,slope],...]}, one entry per station
 *   /cz?pw=x&sid=N&v=a,b,c,d,e -> save zone N's answers
 *
 * Each answer is a small number chosen by the app (0 = not answered, at most 15).
 * Stored as ZONE_PROFILE_SIZE bytes per station in ZONE_PROFILE_FILENAME (removed on factory reset).
 */
#include "handler_context.h"
#include "handlers.h"
#include "../storage/files.h"

#include <cstdlib>
#include <cstring>

namespace {

bool zone_profiles_create() {
	os_file_type file = file_open(ZONE_PROFILE_FILENAME, FileOpenMode::WriteTruncate);
	if (!file) return false;
	unsigned char zeros[32] = {0};
	uint32_t left = (uint32_t)MAX_NUM_STATIONS * ZONE_PROFILE_SIZE;
	bool ok = true;
	while (left && ok) {
		uint32_t n = left < sizeof(zeros) ? left : sizeof(zeros);
		ok = file_write(file, zeros, n) == (int)n;
		left -= n;
	}
	file_close(file);
	return ok;
}

} // namespace

void server_json_zone_profiles(OTF_PARAMS_DEF) {
	if (!process_password(OTF_PARAMS)) return;
	begin_response(res);
	print_header(OTF_PARAMS);
	bfill.emit_p(PSTR("{\"zp\":["));
	{
		FileReader file(ZONE_PROFILE_FILENAME);
		for (unsigned char sid = 0; sid < os.nstations; sid++) {
			unsigned char record[ZONE_PROFILE_SIZE] = {0};
			if (!file || !file.read_block(record, (uint32_t)sid * ZONE_PROFILE_SIZE, ZONE_PROFILE_SIZE)) {
				memset(record, 0, sizeof(record));
			}
			bfill.emit_p(PSTR("[$D,$D,$D,$D,$D]"), record[0], record[1], record[2], record[3], record[4]);
			if (sid + 1 < os.nstations) bfill.emit_p(PSTR(","));
		}
	}
	bfill.emit_p(PSTR("]}"));
	handle_return(HTML_OK);
}

void server_change_zone_profile(OTF_PARAMS_DEF) {
	if (!process_password(OTF_PARAMS)) return;
	if (!findKeyVal(FKV_SOURCE, tmp_buffer, TMP_BUFFER_SIZE, PSTR("sid"), true)) handle_return(HTML_DATA_MISSING);
	char* end = nullptr;
	long sid = strtol(tmp_buffer, &end, 10);
	if (!tmp_buffer[0] || *end || sid < 0 || sid >= os.nstations) handle_return(HTML_DATA_OUTOFBOUND);

	if (!findKeyVal(FKV_SOURCE, tmp_buffer, TMP_BUFFER_SIZE, PSTR("v"), true)) handle_return(HTML_DATA_MISSING);
	unsigned char record[ZONE_PROFILE_SIZE] = {0};
	char* p = tmp_buffer;
	for (unsigned char i = 0; i < ZONE_PROFILE_SIZE; i++) {
		long value = strtol(p, &end, 10);
		if (end == p || value < 0 || value > 15) handle_return(HTML_DATA_FORMATERROR);
		record[i] = (unsigned char)value;
		if (*end == ',') p = end + 1;
		else if (*end == 0) break;
		else handle_return(HTML_DATA_FORMATERROR);
	}
	if (*end) handle_return(HTML_DATA_FORMATERROR);  // more values than a record holds

	if (!file_exists(ZONE_PROFILE_FILENAME) && !zone_profiles_create()) handle_return(HTML_INTERNAL_ERROR);
	if (!file_write_block(ZONE_PROFILE_FILENAME, record, (uint32_t)sid * ZONE_PROFILE_SIZE, ZONE_PROFILE_SIZE)) {
		handle_return(HTML_INTERNAL_ERROR);
	}
	handle_return(HTML_SUCCESS);
}
