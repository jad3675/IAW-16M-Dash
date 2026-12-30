// 16M Dash: a round display that joins a 16M Box's wifi and shows what the ECU reports.
//
// Board: Waveshare ESP32-S3-Touch-AMOLED-1.75. Everything that can be tested on a computer is in
// lib/dash; this file is the part that needs the board: the panel, the wifi, the button, stored
// settings, and setup mode. It sends nothing to the box but one GET for /events.
//
// 0.1 ran on the real board: panel, setup page, wifi and the box's status. docs/firmware.md says what
// has not been tried yet.

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>

#include "dash_button.h"
#include "dash_canvas.h"
#include "dash_feed.h"
#include "dash_model.h"
#include "dash_pages.h"

#define DASH_VERSION "0.2"

// ---- the board, from the maker's pin_config.h and hardware reference -------------------------
constexpr int LCD_CS = 12, LCD_SCLK = 38, LCD_D0 = 4, LCD_D1 = 5, LCD_D2 = 6, LCD_D3 = 7, LCD_RESET = 39;
constexpr int BUTTON = 16;        // expansion header pin 8, to ground through the button. Free on every version.
constexpr int BOOT_BUTTON = 0;    // the board's own BOOT button does the same job, for the bench

constexpr uint8_t LEVELS[3] = {30, 110, 255};
constexpr uint32_t SETUP_HOLD_MS = 2000;
constexpr uint32_t QUIET_MS = 5000;           // a stream with nothing on it for this long is dead: the box speaks every second
constexpr uint32_t RETRY_MS = 2000;
constexpr uint32_t SAVE_AFTER_MS = 3000;      // settings are stored this long after the last change, to spare the flash
constexpr uint32_t IDLE_DIM_MS = 60000;

Arduino_DataBus* bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_D0, LCD_D1, LCD_D2, LCD_D3);
Arduino_CO5300* panel = new Arduino_CO5300(bus, LCD_RESET, 0 /* rotation */, dash::SIZE, dash::SIZE, 6, 0, 0, 0);

// ---- what is stored ---------------------------------------------------------------------------
struct Stored {
    uint16_t version = 1;
    char network[33] = "";        // the box's wifi name
    char code[8] = "";            // the box's six-digit code; its wifi password is "16m-" and this
    dash::Settings settings;
};

Preferences prefs;
Stored stored;
dash::Colour* frame = nullptr;
dash::Model model(stored.settings);
dash::Feed feed(model);
WiFiClient stream;
WebServer server(80);

bool setupMode = false;
char setupPassword[12];
bool headersDone = false;
String head;
uint32_t lastByteAt = 0, lastTryAt = 0, dirtyAt = 0, lastFrameAt = 0, stoppedSince = 0;
bool dirty = false;
uint8_t shownLevel = 255;

void load() {
    Stored s;
    if (prefs.getBytesLength("stored") == sizeof s && prefs.getBytes("stored", &s, sizeof s) == sizeof s && s.version == 1) stored = s;
    stored.network[sizeof stored.network - 1] = 0;
    stored.code[sizeof stored.code - 1] = 0;
    stored.settings.repair();
}

void save() { prefs.putBytes("stored", &stored, sizeof stored); }

bool chosen() { return stored.network[0] && strlen(stored.code) == 6; }

// ---- the button -------------------------------------------------------------------------------
bool buttonDown() { return digitalRead(BUTTON) == LOW || digitalRead(BOOT_BUTTON) == LOW; }

dash::Button theButton;

void button(uint32_t now) {
    bool onLink = !setupMode && model.showing() == dash::Warn::COUNT && model.page() == dash::Page::Link;
    dash::ButtonEvent e = theButton.update(now, buttonDown(), onLink);
    if (setupMode) return;
    if (e == dash::ButtonEvent::Press) model.press();
    else if (e == dash::ButtonEvent::Hold) model.hold();
    else if (e == dash::ButtonEvent::Setup) {
        // restart into setup, so that it always begins from the same clean state
        if (dirty) save();
        prefs.putBool("setup", true);
        delay(100);
        ESP.restart();
    }
}

// ---- the panel --------------------------------------------------------------------------------
void show(uint32_t now) {
    // the burn-in shift: a slow walk round a few pixels
    static const int8_t walk[8][2] = {{0, 0}, {2, 0}, {2, 2}, {0, 2}, {-2, 2}, {-2, 0}, {-2, -2}, {0, -2}};
    const int8_t* at = walk[(now / 60000) % 8];
    dash::Canvas canvas(frame);
    canvas.shift(at[0], at[1]);
    if (setupMode) dash::drawSetup(canvas, "16M Dash", setupPassword, WiFi.softAPIP().toString().c_str());
    else dash::draw(canvas, model, DASH_VERSION, theButton.holding());
    panel->draw16bitRGBBitmap(0, 0, frame, dash::SIZE, dash::SIZE);

    // brightness: the rider's level, and the lowest once the engine has been stopped for a minute
    bool running = model.alive() && model.reading().rpm >= 500;
    if (running || setupMode) stoppedSince = now;
    uint8_t level = LEVELS[stored.settings.brightness];
    if (now - stoppedSince >= IDLE_DIM_MS) level = LEVELS[0];
    if (level != shownLevel) { panel->setBrightness(level); shownLevel = level; }
}

// ---- the box ----------------------------------------------------------------------------------
void listen(uint32_t now) {
    bool joined = WiFi.status() == WL_CONNECTED;
    if (!joined) {
        if (stream.connected()) stream.stop();
        headersDone = false;
    } else if (!stream.connected()) {
        headersDone = false;
        if (now - lastTryAt >= RETRY_MS) {
            lastTryAt = now;
            IPAddress box = WiFi.gatewayIP();                 // the box is the access point
            if (stream.connect(box, 80, 1500)) {
                stream.print("GET /events HTTP/1.1\r\nHost: ");
                stream.print(box.toString());
                stream.print("\r\nAccept: text/event-stream\r\nConnection: keep-alive\r\n\r\n");
                head = "";
                feed.reset();
                lastByteAt = now;
                Serial.println("Asked the box for /events");
            }
        }
    } else {
        char buf[512];
        int n;
        while (stream.available() > 0 && (n = stream.read(reinterpret_cast<uint8_t*>(buf), sizeof buf)) > 0) {
            lastByteAt = now;
            int from = 0;
            if (!headersDone) {
                // the reply's headers end at an empty line; what follows is the stream
                for (; from < n && !headersDone; from++) {
                    head += buf[from];
                    if (head.endsWith("\r\n\r\n")) headersDone = true;
                    else if (head.length() > 1024) { stream.stop(); return; }
                }
                if (headersDone && !head.startsWith("HTTP/1.1 200")) {
                    Serial.printf("The box answered: %s\n", head.substring(0, head.indexOf('\r')).c_str());
                    stream.stop();
                    headersDone = false;
                    return;
                }
            }
            if (headersDone && from < n) feed.push(buf + from, size_t(n - from));
        }
        if (now - lastByteAt >= QUIET_MS) {
            Serial.println("The stream went quiet: starting again");
            stream.stop();
            headersDone = false;
        }
    }
    model.link(chosen(), joined, stream.connected() && headersDone, joined ? WiFi.RSSI() : 0);
}

// ---- setup mode -------------------------------------------------------------------------------
const char PAGE_HEAD[] PROGMEM =
    "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>16M Dash</title>"
    "<style>body{font:16px system-ui,sans-serif;background:#111;color:#eee;max-width:34em;margin:1.5em auto;padding:0 1em}"
    "h1{font-size:1.5em}label{display:block;margin:.9em 0 .2em;color:#aaa}input,select{font:inherit;width:100%;box-sizing:border-box;padding:.5em;"
    "background:#222;color:#eee;border:1px solid #555}button{font:inherit;margin-top:1.3em;padding:.6em 1.2em;background:#e5261f;color:#fff;border:0}"
    "small{color:#888}a{color:#8ab4f8}fieldset{border:1px solid #333;margin:1.2em 0;padding:0 1em 1em}legend{color:#aaa}</style>";

String esc(const String& s) {
    String o;
    for (char c : s) o += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : c == '\'' ? "&#39;" : String(c);
    return o;
}

void pageSetup() {
    const dash::Settings& s = stored.settings;
    String h = FPSTR(PAGE_HEAD);
    h += "<h1>16M Dash setup</h1><form method=post action=/save><fieldset><legend>The box</legend><label>Its wifi network</label><select name=network>";
    int found = WiFi.scanNetworks();
    bool listed = false;
    for (int i = 0; i < found; i++) {
        String name = WiFi.SSID(i);
        if (!name.length()) continue;
        bool is = name == stored.network;
        listed |= is;
        h += "<option" + String(is ? " selected>" : ">") + esc(name) + "</option>";
    }
    if (stored.network[0] && !listed) h += "<option selected>" + esc(stored.network) + "</option>";
    WiFi.scanDelete();
    h += "</select><label>Its six-digit code</label><input name=code inputmode=numeric pattern='[0-9]{6}' maxlength=6 required value='" + esc(stored.code) +
         "'><small>The code you chose when the box was set up. Its wifi password is 16m- and this.</small></fieldset>";
    h += "<fieldset><legend>The bike</legend><label>Battery</label><select name=lithium><option value=0" + String(s.lithium ? "" : " selected") +
         ">AGM or lead-acid</option><option value=1" + String(s.lithium ? " selected" : "") + ">Lithium</option></select>";
    h += "<label>Temperatures in</label><select name=f><option value=0" + String(s.fahrenheit ? "" : " selected") + ">°C</option><option value=1" +
         String(s.fahrenheit ? " selected" : "") + ">°F</option></select>";
    auto number = [&](const char* label, const char* name, String value, const char* step) {
        h += "<label>" + String(label) + "</label><input name=" + name + " type=number step=" + step + " value='" + value + "'>";
    };
    number("Top of the rev scale, rpm", "top", String(s.rpmTop), "500");
    number("Shift point, rpm", "shift", String(s.rpmShift), "100");
    number("Water: amber from, °C", "wa", String(s.waterAmberC), "1");
    number("Water: red from, °C", "wr", String(s.waterRedC), "1");
    number("Lean: amber above lambda", "la", String(s.leanAmber, 2), "0.01");
    number("Lean: red above lambda", "lr", String(s.leanRed, 2), "0.01");
    number("Lean counts with the throttle open at least, degrees", "ld", String(s.leanAboveDeg, 0), "1");
    number("Mixture target, from lambda", "tl", String(s.targetLow, 2), "0.01");
    number("Mixture target, to lambda", "th", String(s.targetHigh, 2), "0.01");
    h += "</fieldset><button>Save and restart</button></form><p><a href=/update>Load new firmware</a><p><small>Firmware " DASH_VERSION "</small>";
    server.send(200, "text/html; charset=utf-8", h);
}

void pageSave() {
    String network = server.arg("network"), code = server.arg("code");
    bool digits = code.length() == 6;
    for (char c : code) digits &= c >= '0' && c <= '9';
    if (!network.length() || network.length() > 32 || !digits) {
        server.send(400, "text/html; charset=utf-8", String(FPSTR(PAGE_HEAD)) + "<h1>Not saved</h1>Choose the box's network and give its six-digit code. <a href=/>Back</a>");
        return;
    }
    strlcpy(stored.network, network.c_str(), sizeof stored.network);
    strlcpy(stored.code, code.c_str(), sizeof stored.code);
    dash::Settings& s = stored.settings;
    s.lithium = server.arg("lithium") == "1";
    s.fahrenheit = server.arg("f") == "1";
    s.rpmTop = uint16_t(constrain(server.arg("top").toInt(), 0L, 65000L));
    s.rpmShift = uint16_t(constrain(server.arg("shift").toInt(), 0L, 65000L));
    s.waterAmberC = int16_t(constrain(server.arg("wa").toInt(), -100L, 1000L));
    s.waterRedC = int16_t(constrain(server.arg("wr").toInt(), -100L, 1000L));
    s.leanAmber = server.arg("la").toFloat();
    s.leanRed = server.arg("lr").toFloat();
    s.leanAboveDeg = server.arg("ld").toFloat();
    s.targetLow = server.arg("tl").toFloat();
    s.targetHigh = server.arg("th").toFloat();
    bool repaired = s.repair();
    save();
    server.send(200, "text/html; charset=utf-8", String(FPSTR(PAGE_HEAD)) + "<h1>Saved</h1>The display is restarting and will look for <b>" + esc(network) + "</b>." +
                (repaired ? "<p>Some values were out of range and were put back to their defaults." : ""));
    delay(800);
    ESP.restart();
}

void pageUpdate() {
    server.send(200, "text/html; charset=utf-8", String(FPSTR(PAGE_HEAD)) +
                "<h1>Load new firmware</h1><form method=post action=/update enctype=multipart/form-data><label>The firmware file, ending in .bin</label>"
                "<input type=file name=firmware accept=.bin required><button>Load it</button></form><p><small>This is " DASH_VERSION ". Do not turn the key off while it loads.</small>");
}

void startSetup() {
    setupMode = true;
    uint32_t r = esp_random();
    snprintf(setupPassword, sizeof setupPassword, "%04u-%04u", unsigned(r % 10000), unsigned((r >> 16) % 10000));
    WiFi.mode(WIFI_AP_STA);                                    // the station half is only for listing networks
    WiFi.softAP("16M Dash", setupPassword);
    server.on("/", HTTP_GET, pageSetup);
    server.on("/save", HTTP_POST, pageSave);
    server.on("/update", HTTP_GET, pageUpdate);
    server.on("/update", HTTP_POST,
              [] {
                  bool ok = !Update.hasError();
                  server.send(ok ? 200 : 500, "text/html; charset=utf-8",
                              String(FPSTR(PAGE_HEAD)) + (ok ? "<h1>Loaded</h1>The display is restarting." : "<h1>That did not load</h1>The old firmware is still there. <a href=/update>Try again</a>"));
                  if (ok) { delay(800); ESP.restart(); }
              },
              [] {
                  HTTPUpload& up = server.upload();
                  if (up.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
                  else if (up.status == UPLOAD_FILE_WRITE) Update.write(up.buf, up.currentSize);
                  else if (up.status == UPLOAD_FILE_END) Update.end(true);
                  else if (up.status == UPLOAD_FILE_ABORTED) Update.abort();
              });
    server.onNotFound([] { server.sendHeader("Location", "/"); server.send(302); });
    server.begin();
    Serial.printf("SETUP MODE. Join \"16M Dash\" with password %s and open http://%s/\n", setupPassword, WiFi.softAPIP().toString().c_str());
}

// ---- start and loop ---------------------------------------------------------------------------
void setup() {
    Serial.begin(115200);
    pinMode(BUTTON, INPUT_PULLUP);
    pinMode(BOOT_BUTTON, INPUT_PULLUP);
    prefs.begin("dash");
    load();

    frame = static_cast<dash::Colour*>(ps_malloc(sizeof(dash::Colour) * dash::SIZE * dash::SIZE));
    if (!frame) frame = static_cast<dash::Colour*>(malloc(sizeof(dash::Colour) * dash::SIZE * dash::SIZE));
    if (!panel->begin() || !frame) {
        Serial.println("The panel or its memory did not start. Nothing can be shown.");
        while (true) delay(1000);
    }
    panel->fillScreen(0);
    panel->setBrightness(LEVELS[0]);
    shownLevel = LEVELS[0];

    // asked for from the Link page, held from power-up for two seconds, or no box chosen: setup.
    // The BOOT button cannot be the one held from power-up: that puts the chip in its loading mode.
    bool asked = prefs.getBool("setup", false);
    if (asked) prefs.remove("setup");                          // once: turning the key off leaves setup
    bool held = buttonDown();
    for (uint32_t t = millis(); held && millis() - t < SETUP_HOLD_MS;) { held = buttonDown(); delay(10); }
    Serial.printf("16M Dash %s\n", DASH_VERSION);
    if (asked || held || !chosen()) startSetup();
    else {
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        WiFi.begin(stored.network, (String("16m-") + stored.code).c_str());
        Serial.printf("Looking for \"%s\"\n", stored.network);
    }
    stoppedSince = millis();
}

void loop() {
    uint32_t now = millis();
    model.tick(now);
    button(now);
    if (setupMode) server.handleClient();
    else listen(now);

    if (model.takeDirty()) { dirty = true; dirtyAt = now; }
    if (dirty && now - dirtyAt >= SAVE_AFTER_MS) { save(); dirty = false; }

    // fifteen frames a second with readings arriving, four without
    uint32_t every = (!setupMode && model.alive()) ? 66 : 250;
    if (now - lastFrameAt >= every) { lastFrameAt = now; show(now); }
    delay(2);
}
