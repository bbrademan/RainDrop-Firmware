#pragma once

#include "OpenThingsFramework.h"

// ViriDrop: the web apps embedded in the firmware (generated html/viridrop_ui.h):
// the new app at /app/, the classic app at /ui/.

/** Serves an embedded app file for a GET under /app/ or /ui/. Returns false if the path is not one. */
bool serve_ui_asset(const OTF::Request& req, OTF::Response& res);

/** True when this firmware carries an embedded app. */
bool ui_assets_available();

/** True when this firmware carries the new ViriDrop app (/app/). */
bool new_app_available();

/** Version of the embedded classic app ("" when none). */
const char* ui_assets_version();
