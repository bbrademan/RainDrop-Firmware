#pragma once

// ViriDrop: each controller's remote-access identity (cloud key + device secret), given at the
// factory by tools/provision_unit.py over USB. Kept in the ESP32's NVS partition, which a
// factory reset (LittleFS format) does not erase, so the QR label in the lid keeps working.

#if defined(ESP32)

#include <Arduino.h>

/** 12 upper-case hex digits of the Wi-Fi MAC, e.g. "F0F5BD0C1FCC". */
String cloud_device_id();

/** True when the factory gave this controller a key and secret. */
bool cloud_identity_provisioned();

/** If the remote-access settings have no key (new or factory-reset), fill them from the factory
 *  identity: enabled, cloud.viridrop.com, port 443. Call after the options are loaded. */
void cloud_identity_apply_defaults();

/** Reads USB serial for the provisioning commands; call from the main loop.
 *    viridrop-id                       -> VIRIDROP-ID <device> <fw version>
 *    viridrop-provision <key> <secret> -> VIRIDROP-PROVISIONED <device>  (then restarts) */
void cloud_identity_serial_loop();

/** Asks the key service for a new key (proof: the device secret). On success stores it
 *  (identity + settings) and returns 0; otherwise an HTML_* error code. Blocks ~1-3 s. */
uint8_t cloud_identity_rotate(String& new_key);

#endif
