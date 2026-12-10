// ViriDrop: factory remote-access identity. See cloud_identity.h.
#include "cloud_identity.h"

#if defined(ESP32)

#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <esp_mac.h>
#include <esp_random.h>
#include "../OpenSprinkler.h"
#include "cloud_ca.h"
#include "../api/http.h"  // HTML_* result codes

extern OpenSprinkler os;
extern uint32_t reboot_timer;

namespace {

const char* NVS_NAMESPACE = "viridrop";
const char* CLOUD_HOST = "cloud.viridrop.com";

bool valid_key(const String& key) {
	if (key.length() != 32 || !key.startsWith("OT")) return false;
	for (size_t i = 2; i < key.length(); i++) if (!isxdigit((unsigned char)key[i]) || isupper((unsigned char)key[i])) return false;
	return true;
}

bool valid_secret(const String& secret) {
	if (secret.length() != 64) return false;
	for (size_t i = 0; i < secret.length(); i++) if (!isxdigit((unsigned char)secret[i]) || isupper((unsigned char)secret[i])) return false;
	return true;
}

bool load_identity(String& key, String& secret) {
	Preferences prefs;
	if (!prefs.begin(NVS_NAMESPACE, true)) return false;
	key = prefs.getString("ck", "");
	secret = prefs.getString("cs", "");
	prefs.end();
	return valid_key(key) && valid_secret(secret);
}

bool store_identity(const String& key, const String* secret) {
	Preferences prefs;
	if (!prefs.begin(NVS_NAMESPACE, false)) return false;
	bool ok = prefs.putString("ck", key) == key.length();
	if (secret) ok = ok && prefs.putString("cs", *secret) == secret->length();
	prefs.end();
	return ok;
}

/** Writes the remote-access settings (the "otc" option) for this key and reloads them. */
bool apply_key_to_settings(const String& key) {
	String config = String("\"en\":1,\"token\":\"") + key + "\",\"server\":\"" + CLOUD_HOST + "\",\"port\":443";
	if (!os.sopt_save(SOPT_OTC_OPTS, config.c_str())) return false;
	os.reload_otc_config();
	return true;
}

String random_key() {
	char buf[33] = "OT";
	for (int i = 0; i < 15; i++) {
		uint8_t b = (uint8_t)esp_random();
		snprintf(buf + 2 + i * 2, 3, "%02x", b);
	}
	return String(buf);
}

void schedule_restart() {
	os.nvdata.reboot_cause = REBOOT_CAUSE_WEB;
	os.status.safe_reboot = 1;
	reboot_timer = os.now_tz() + 3;
}

} // namespace

String cloud_device_id() {
	uint8_t mac[6] = {0};
	esp_read_mac(mac, ESP_MAC_WIFI_STA);
	char buf[13];
	snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	return String(buf);
}

bool cloud_identity_provisioned() {
	String key, secret;
	return load_identity(key, secret);
}

void cloud_identity_apply_defaults() {
	if (os.otc.token.length() >= DEFAULT_OTC_TOKEN_LENGTH) return;  // the owner's settings win
	String key, secret;
	if (!load_identity(key, secret)) return;
	apply_key_to_settings(key);
}

void cloud_identity_serial_loop() {
	static char line[160];
	static size_t length = 0;
	static bool overflow = false;
	static bool started = false;
	if (!started) {
		// The firmware closes Serial after boot (DEBUG_BEGIN), and a closed USB-CDC port answers
		// available() with -1, which a plain while (Serial.available()) treats as "data" forever:
		// that starved the main loop and Wi-Fi in the first 2.2.1(107) build. Open it for input.
		Serial.begin(115200);
		Serial.setTxTimeoutMs(0);  // never wait on writes when no computer is listening
		started = true;
	}
	for (int budget = 64; budget > 0 && Serial.available() > 0; budget--) {
		char c = (char)Serial.read();
		if (c == '\r') continue;
		if (c != '\n') {
			if (length < sizeof(line) - 1) line[length++] = c; else overflow = true;
			continue;
		}
		line[length] = 0;
		String command(line);
		bool too_long = overflow;
		length = 0;
		overflow = false;
		if (too_long) continue;
		command.trim();
		if (command == "viridrop-id") {
			Serial.printf("VIRIDROP-ID %s %d.%d.%d(%d) %s\n", cloud_device_id().c_str(),
				OS_FW_VERSION / 100, (OS_FW_VERSION / 10) % 10, OS_FW_VERSION % 10, OS_FW_MINOR,
				cloud_identity_provisioned() ? "provisioned" : "new");
		} else if (command.startsWith("viridrop-provision ")) {
			String rest = command.substring(19);
			rest.trim();
			int space = rest.indexOf(' ');
			String key = space > 0 ? rest.substring(0, space) : "";
			String secret = space > 0 ? rest.substring(space + 1) : "";
			secret.trim();
			if (!valid_key(key) || !valid_secret(secret)) {
				Serial.println(F("VIRIDROP-ERROR bad key or secret"));
			} else if (!store_identity(key, &secret) || !apply_key_to_settings(key)) {
				Serial.println(F("VIRIDROP-ERROR could not save"));
			} else {
				Serial.printf("VIRIDROP-PROVISIONED %s\n", cloud_device_id().c_str());
				schedule_restart();
			}
		}
	}
}

uint8_t cloud_identity_rotate(String& new_key) {
	String key, secret;
	if (!load_identity(key, secret)) return HTML_NOT_PERMITTED;
	new_key = random_key();
	String body = String("{\"device\":\"") + cloud_device_id() + "\",\"secret\":\"" + secret +
		"\",\"oldKey\":\"" + key + "\",\"newKey\":\"" + new_key + "\"}";

	WiFiClientSecure client;
	client.setCACert(VIRIDROP_CLOUD_CA);  // only the real cloud.viridrop.com gets the secret
	client.setTimeout(10000);  // Stream timeout, milliseconds
	if (!client.connect(CLOUD_HOST, 443)) return HTML_INTERNAL_ERROR;
	client.printf("POST /keys/rotate HTTP/1.0\r\nHost: %s\r\nContent-Type: application/json\r\n"
		"Content-Length: %u\r\nConnection: close\r\n\r\n", CLOUD_HOST, (unsigned)body.length());
	client.print(body);
	String status = client.readStringUntil('\n');
	String response;
	uint32_t start = millis();
	while ((client.connected() || client.available()) && millis() - start < 10000) {
		if (client.available()) response += (char)client.read(); else delay(5);
		if (response.length() > 1024) break;
	}
	client.stop();
	if (status.indexOf(" 200") < 0 || response.indexOf("\"ok\":true") < 0) return HTML_NOT_PERMITTED;
	if (!store_identity(new_key, nullptr) || !apply_key_to_settings(new_key)) return HTML_INTERNAL_ERROR;
	schedule_restart();  // reconnect to the relay with the new key
	return 0;
}

#endif
