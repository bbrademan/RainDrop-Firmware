#pragma once

#include "OpenThingsFramework.h"

// ViriDrop: the web app embedded in the firmware (generated html/viridrop_ui.h), served at /ui/.

/** Serves an embedded app file for a GET under /ui/. Returns false if the path is not one. */
bool serve_ui_asset(const OTF::Request& req, OTF::Response& res);

/** True when this firmware carries an embedded app. */
bool ui_assets_available();

/** Version of the embedded app ("" when none). */
const char* ui_assets_version();
