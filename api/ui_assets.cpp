// ViriDrop: serve the web apps that tools/embed_ui.mjs compressed into html/viridrop_ui.h:
// the new app under /app/ and the classic app under /ui/.
#include "ui_assets.h"

#if defined(ESP32)
#include <string.h>
#include "../html/viridrop_ui.h"

bool ui_assets_available() { return VIRIDROP_UI_ASSET_COUNT > 0; }
bool new_app_available() { return VIRIDROP_NEW_APP != 0; }
const char* ui_assets_version() { return VIRIDROP_UI_VERSION; }

bool serve_ui_asset(const OTF::Request& req, OTF::Response& res) {
#if VIRIDROP_UI_ASSET_COUNT > 0
	const char* path = req.getPath();
	if (!path) return false;
	size_t len = strcspn(path, "?#");
	// /app and /app/ open the new app's page.
	if ((len == 4 && strncmp(path, "/app", 4) == 0) || (len == 5 && strncmp(path, "/app/", 5) == 0)) {
		path = "/app/index.html";
		len = strlen(path);
	}
	if (strncmp(path, "/ui/", 4) != 0 && strncmp(path, "/app/", 5) != 0) return false;
	for (size_t i = 0; i < VIRIDROP_UI_ASSET_COUNT; i++) {
		const ViriDropUiAsset& asset = VIRIDROP_UI_ASSETS[i];
		if (strlen(asset.path) != len || strncmp(asset.path, path, len) != 0) continue;
		res.writeStatus(200, F("OK"));
		res.writeHeader(F("Content-Type"), (const __FlashStringHelper*)asset.type);  // ESP32: flash strings are plain pointers
		res.writeHeader(F("Content-Encoding"), F("gzip"));
		res.writeHeader(F("Content-Length"), (int)asset.len);
		res.writeHeader(F("Access-Control-Allow-Origin"), F("*"));
		// Files under /ui/assets/<hash>/ never change for a given hash; the loader may.
		if (strncmp(path, "/ui/assets/", 11) == 0 || strncmp(path, "/app/assets/", 12) == 0) {
			res.writeHeader(F("Cache-Control"), F("public, max-age=31536000, immutable"));
		} else {
			res.writeHeader(F("Cache-Control"), F("no-cache"));
		}
		res.writeHeader(F("Connection"), F("close"));
		res.writeBodyData((const __FlashStringHelper*)asset.data, asset.len);
		return true;
	}
#else
	(void)req; (void)res;
#endif
	return false;
}

#else  // not ESP32: no embedded app

bool ui_assets_available() { return false; }
bool new_app_available() { return false; }
const char* ui_assets_version() { return ""; }
bool serve_ui_asset(const OTF::Request&, OTF::Response&) { return false; }

#endif
