#include "portal.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"

namespace {

struct Zone {
  const char* label;
  const char* rule;  // POSIX TZ notation
};

const Zone kZones[] = {
    {"UTC", "UTC0"},
    {"London / Lisbon", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Central Europe (Paris, Berlin, Rome)", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"New York", "EST5EDT,M3.2.0,M11.1.0"},
    {"Chicago", "CST6CDT,M3.2.0,M11.1.0"},
    {"Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
    {"India", "IST-5:30"},
    {"Tokyo", "JST-9"},
    {"Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
};

const char* const kOrientations[] = {
    "Landscape",
    "Portrait",
    "Landscape, upside down",
    "Portrait, upside down",
};

// In the order of the Scenery values.
const char* const kSceneries[kSceneryChoices] = {
    "Follow the seasons (northern hemisphere)",
    "Follow the seasons (southern hemisphere)",
    "Snow all year",
    "None, just the number",
};

constexpr size_t kMaxSsidLength = 32;
constexpr size_t kMinPassLength = 8;  // WPA2 passphrase limits
constexpr size_t kMaxPassLength = 63;
constexpr size_t kMaxZoneLength = 64;
constexpr uint16_t kDnsPort = 53;
constexpr uint32_t kFlushMs = 1000;  // time for the confirmation page to reach the browser

const char kPageHead[] = R"html(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Christmas countdown setup</title>
<style>
body{font-family:system-ui,sans-serif;max-width:30em;margin:1.5em auto;padding:0 1em;line-height:1.4}
label{display:block;margin-top:1.1em;font-weight:600}
input,select,button{font:inherit;width:100%;box-sizing:border-box;padding:.55em;margin-top:.3em}
button{margin-top:1.6em;background:#b3001b;color:#fff;border:0;border-radius:.3em}
small{color:#555}
</style></head><body><h1>Christmas countdown</h1>)html";

const char kPageFoot[] = R"html(<p><small>Settings stay on the device. It goes online once a day,
only to read the time.</small></p></body></html>)html";

WebServer server(80);
DNSServer dns;
Settings* current = nullptr;
bool saved = false;
uint32_t lastActivityMs = 0;

String htmlEscape(String text) {
  text.replace("&", "&amp;");
  text.replace("\"", "&quot;");
  text.replace("<", "&lt;");
  text.replace(">", "&gt;");
  return text;
}

String option(const String& value, const char* label, bool selected) {
  return "<option value=\"" + htmlEscape(value) + "\"" + (selected ? " selected" : "") + ">" +
         htmlEscape(label) + "</option>";
}

bool isPrintableAscii(const String& text) {
  for (size_t i = 0; i < text.length(); ++i) {
    if (text[i] < 0x21 || text[i] > 0x7E) {
      return false;
    }
  }
  return true;
}

void sendForm() {
  lastActivityMs = millis();
  String page;
  page.reserve(4096);
  page += kPageHead;
  page += "<form method=\"post\" action=\"/save\">"
          "<label for=\"ssid\">Wi-Fi name</label>"
          "<input id=\"ssid\" name=\"ssid\" maxlength=\"32\" required autocapitalize=\"none\" "
          "autocorrect=\"off\" value=\"" + htmlEscape(current->ssid) + "\">"
          "<label for=\"pass\">Wi-Fi password</label>"
          "<input id=\"pass\" name=\"pass\" type=\"password\" maxlength=\"63\">"
          "<small>";
  page += current->configured() ? "Leave blank to keep the saved password."
                                : "Leave blank for a network without a password.";
  page += "</small><label for=\"zone\">Time zone</label><select id=\"zone\" name=\"zone\">";

  bool listed = false;
  for (const Zone& zone : kZones) {
    const bool selected = current->tz == zone.rule;
    listed = listed || selected;
    page += option(zone.rule, zone.label, selected);
  }
  // A custom rule is shown in its own field so that saving again keeps it.
  page += "</select><label for=\"custom\">Custom time zone rule (optional)</label>"
          "<input id=\"custom\" name=\"custom\" maxlength=\"64\" autocapitalize=\"none\" "
          "autocorrect=\"off\" value=\"" + (listed ? String() : htmlEscape(current->tz)) + "\">"
          "<small>POSIX TZ notation, for example MST7 for Arizona. Overrides the list.</small>"
          "<label for=\"rotation\">Orientation</label><select id=\"rotation\" name=\"rotation\">";
  for (uint8_t i = 0; i < 4; ++i) {
    page += option(String(i), kOrientations[i], current->rotation == i);
  }
  page += "</select><label for=\"scenery\">Scenery</label><select id=\"scenery\" name=\"scenery\">";
  for (uint8_t i = 0; i < kSceneryChoices; ++i) {
    page += option(String(i), kSceneries[i], static_cast<uint8_t>(current->scenery) == i);
  }
  page += "</select><small>The picture around the number: snow in November and December, the "
          "season's weather in the other months. It moves one step a day.</small>"
          "<button type=\"submit\">Save and restart</button></form>";
  page += kPageFoot;
  server.send(200, "text/html", page);
}

void reject(const char* reason) {
  server.send(400, "text/plain", reason);
}

void handleSave() {
  lastActivityMs = millis();
  const String ssid = server.arg("ssid");
  const String pass = server.arg("pass");
  String zone = server.arg("custom");
  zone.trim();
  if (zone.isEmpty()) {
    zone = server.arg("zone");
  }

  if (ssid.isEmpty() || ssid.length() > kMaxSsidLength) {
    return reject("The Wi-Fi name must be 1 to 32 characters long.");
  }
  if (!pass.isEmpty() && (pass.length() < kMinPassLength || pass.length() > kMaxPassLength)) {
    return reject("The Wi-Fi password must be 8 to 63 characters long.");
  }
  if (zone.isEmpty() || zone.length() > kMaxZoneLength || !isPrintableAscii(zone)) {
    return reject("The time zone rule must be 1 to 64 characters without spaces.");
  }

  Settings updated = *current;
  // A blank password keeps the stored one, unless the network changed: then
  // blank means the new network is open.
  if (!pass.isEmpty() || ssid != current->ssid) {
    updated.pass = pass;
  }
  updated.ssid = ssid;
  updated.tz = zone;
  updated.rotation = static_cast<uint8_t>(constrain(server.arg("rotation").toInt(), 0L, 3L));
  // A form without the field (a page cached from older firmware) changes nothing.
  const long scenery = server.hasArg("scenery") ? server.arg("scenery").toInt() : -1;
  if (scenery >= 0 && scenery < kSceneryChoices) {
    updated.scenery = static_cast<Scenery>(scenery);
  }

  if (!saveSettings(updated)) {
    server.send(500, "text/plain", "Could not store the settings. Please try again.");
    return;
  }
  *current = updated;
  saved = true;
  String page = kPageHead;
  page += "<p>Saved. The display now restarts and joins your Wi-Fi; this hotspot closes.</p>"
          "</body></html>";
  server.send(200, "text/html", page);
}

// Phones probe arbitrary URLs to detect a captive portal: send them to the form.
void redirectToForm() {
  lastActivityMs = millis();
  server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

}  // namespace

bool portalBegin(Settings& settings, const String& password) {
  current = &settings;
  saved = false;
  if (!WiFi.softAP(SETUP_HOTSPOT_NAME, password.c_str())) {
    return false;
  }
  // Answer every DNS name with our own address so the form opens by itself.
  if (!dns.start(kDnsPort, "*", WiFi.softAPIP())) {
    Serial.println("[setup] DNS responder failed; the form is still reachable by IP address");
  }
  server.on("/", HTTP_GET, sendForm);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(redirectToForm);
  server.begin();
  lastActivityMs = millis();
  return true;
}

bool portalServe() {
  while (!saved && millis() - lastActivityMs < SETUP_TIMEOUT_MS) {
    dns.processNextRequest();
    server.handleClient();
    delay(5);
  }
  const uint32_t flushStart = millis();
  while (saved && millis() - flushStart < kFlushMs) {
    server.handleClient();
    delay(5);
  }
  server.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  return saved;
}
