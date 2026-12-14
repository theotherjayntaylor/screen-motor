#include <Arduino.h>
#include <BluetoothSerial.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>

#include "enums.h"
#include "pins.h"
#include "wifi_credentials.h"
#include "main.h"

Action currentAction = ACTION_IDLE;
ActionRequest currentRequest = REQ_NONE;
// Create a BluetoothSerial object to handle Bluetooth communication
BluetoothSerial SerialBT;
String myBTName = "ScreenMotor";
String connectToBtName = "ScreenControlPanel";

WebServer server(80);
Preferences preferences;

// The last limit the screen definitively confirmed reaching, persisted in
// flash (NVS) so it survives a power cycle. Used only to avoid pointlessly
// driving the motor further into a limit it's already resting at - never
// relied on for safety by itself, since it can go stale (screen moved by
// hand while powered off, or nothing persisted yet on a fresh board). See
// MAX_MOVE_DURATION_MS below for the actual safety backstop.
ScreenPosition knownPosition = POSITION_UNKNOWN;

const unsigned long MAX_MOVE_DURATION_MS = 1000;
unsigned long currentMoveStartedAt = 0;

// The position sensor's comparator occasionally trips for a few
// milliseconds due to electrical noise (most likely motor brush noise),
// even though the screen is still over the reflective material. These
// tunables filter that out: a burst of quick samples rejects
// millisecond-scale glitches, and requiring that result to persist across
// multiple main-loop passes rejects anything longer but still transient.
const int BORDER_SAMPLE_COUNT = 5;
const int BORDER_REQUIRED_SAMPLES = 4;
const int BORDER_SAMPLE_INTERVAL_MS = 1;
const unsigned long BORDER_CONFIRM_MS = 25;

bool borderCandidate = false;
unsigned long borderFirstSeenAt = 0;

// A movement can legitimately start while the sensor is already confirming
// a border - the screen rests a little past the threshold at each end, so
// every move away from a limit starts inside the border zone. This tracks
// whether the current movement has seen the sensor go clear at least once,
// so the stop-on-border check only arms once the screen has actually left
// the zone it started in (and is then ready to catch the opposite border,
// or the same one again on the way back).
bool borderClearedThisMove = true;

unsigned long lastBtReconnectAttempt = 0;
const unsigned long BT_RECONNECT_INTERVAL_MS = 10000;

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Screen Motor</title>
  <style>
    body { font-family: sans-serif; text-align: center; margin-top: 3em; }
    button { font-size: 1.5em; margin: 0.5em; padding: 0.5em 1.5em; }
    #status { margin-top: 1em; font-size: 1.2em; color: #555; }
  </style>
</head>
<body>
  <h1>Screen Motor</h1>
  <div>
    <button onclick="send('up')">Up</button>
    <button onclick="send('stop')">Stop</button>
    <button onclick="send('down')">Down</button>
  </div>
  <div id="status">status: ...</div>
  <script>
    function send(action) {
      fetch('/' + action, { method: 'POST' }).then(poll);
    }
    function poll() {
      fetch('/status').then(r => r.json()).then(data => {
        document.getElementById('status').textContent = 'status: ' + data.state + ' (' + data.position + ')';
      }).catch(() => {});
    }
    setInterval(poll, 1000);
    poll();
  </script>
</body>
</html>
)rawliteral";

void setup()
{
  // Initialize serial communication at 115200 baud rate for debugging
  Serial.begin(115200);

  // Set the built-in LED pin as output
  pinMode(BUILTIN_LED, OUTPUT);

  pinMode(positionPin, INPUT);
  pinMode(motor1Pin1, OUTPUT);
  pinMode(motor1Pin2, OUTPUT);
  pinMode(motor2Pin1, OUTPUT);
  pinMode(motor2Pin2, OUTPUT);

  preferences.begin("screenmotor", false);
  knownPosition = (ScreenPosition) preferences.getUChar("position", POSITION_UNKNOWN);

  // The Switchbox is optional: none of these block waiting for it.
  setupBT();
  setupWifi();
  setupWebServer();
}

void loop()
{
  bool borderDetected = isBorderConfirmed();

  // Check if data is received from the master device via Bluetooth
  if (SerialBT.available())
  {
    JsonDocument jsonDoc = processBT();

    if (jsonDoc["error"] != "") {
      String errorString = jsonDoc["error"];
      Serial.print("JSON Deserialization failed: ");
      Serial.println(errorString);  // Print the error message
      return; // go no further
    }

    convertRequestToAction(jsonDoc);

    respondToController(jsonDoc, borderDetected);
  }

  // handle the position sensor confirming a border, regardless of source
  handlePositionSensor(borderDetected);

  // Safety backstop, independent of the sensor: never run the motor
  // unattended for longer than a real border-to-border or escape move
  // should ever take.
  enforceMaxMoveDuration();

  server.handleClient();

  maintainBtConnection();

  delay(20);  // Small delay to avoid overwhelming the loop - kept short since it adds directly to stop latency
}

// Takes a quick burst of samples and requires nearly all of them to agree
// before trusting the reading - rejects millisecond-scale electrical glitches.
bool sampleBorderOnce() {
  int highCount = 0;
  for (int i = 0; i < BORDER_SAMPLE_COUNT; i++) {
    if (digitalRead(positionPin) == HIGH) {
      highCount++;
    }
    delay(BORDER_SAMPLE_INTERVAL_MS);
  }
  return highCount >= BORDER_REQUIRED_SAMPLES;
}

// Requires a confirmed border reading to persist across multiple main-loop
// passes before it's treated as real, to reject longer (but still
// transient) noise bursts that a single burst-sample might not catch.
bool isBorderConfirmed() {
  bool sample = sampleBorderOnce();

  if (!sample) {
    borderCandidate = false;
    return false;
  }

  if (!borderCandidate) {
    borderCandidate = true;
    borderFirstSeenAt = millis();
  }

  return (millis() - borderFirstSeenAt) >= BORDER_CONFIRM_MS;
}

// The single source of truth for "should a confirmed border stop the
// motor right now", used both by the continuous per-loop check and by the
// Bluetooth path. See borderClearedThisMove above for why this isn't just
// "borderDetected".
bool shouldStopForBorder(bool borderDetected) {
  if (!borderDetected) {
    borderClearedThisMove = true;
    return false;
  }
  return borderClearedThisMove;
}

void setKnownPosition(ScreenPosition position) {
  knownPosition = position;
  preferences.putUChar("position", (uint8_t) position);
}

// Refuses a direction request only when we're currently, genuinely resting
// at the limit it claims to be (live sensor check, not just the persisted
// memory of it) - a stale or wrong knownPosition can therefore only ever
// fail to refuse, never wrongly block an escape.
bool wouldDriveIntoKnownLimit(ActionRequest req) {
  if (!isBorderConfirmed()) {
    return false;
  }
  if (req == REQ_UP && knownPosition == POSITION_TOP) {
    return true;
  }
  if (req == REQ_DOWN && knownPosition == POSITION_BOTTOM) {
    return true;
  }
  return false;
}

// Safety backstop: force a stop if a movement has run longer than any real
// border-to-border or escape move should ever take, regardless of what the
// sensor says. Covers a sensor failure, and a knownPosition that's wrong
// (stale, or never learned) letting the motor start driving into a limit
// it's already resting at.
void enforceMaxMoveDuration() {
  if (currentAction != ACTION_IDLE && millis() - currentMoveStartedAt >= MAX_MOVE_DURATION_MS) {
    Serial.println("Move exceeded max duration without a confirmed border - stopping as a safety measure");
    currentRequest = REQ_STOP;
    doAction(0);
  }
}

void setupBT() {
  SerialBT.begin(myBTName);
  Serial.println(myBTName + " Bluetooth Serial Started. Waiting for " + connectToBtName + " to connect (optional)...");
}

// Non-blocking: the Switchbox is an optional control input, so its absence
// must never hold up WiFi/HTTP or anything else in loop(). Movement is not
// stopped just because this link is down - a movement in progress may well
// have been started over WiFi instead.
void maintainBtConnection() {
  bool connected = SerialBT.connected();
  digitalWrite(BUILTIN_LED, connected ? HIGH : LOW);

  if (connected) {
    return;
  }

  unsigned long now = millis();
  if (now - lastBtReconnectAttempt >= BT_RECONNECT_INTERVAL_MS) {
    lastBtReconnectAttempt = now;
    Serial.println("Bluetooth not connected; still listening as " + myBTName);
    SerialBT.begin(myBTName);
  }
}

void setupWifi() {
  WiFi.mode(WIFI_STA);

#ifdef USE_STATIC_IP
  IPAddress localIP(STATIC_IP);
  IPAddress gateway(STATIC_GATEWAY);
  IPAddress subnet(STATIC_SUBNET);
  IPAddress dns(STATIC_DNS);
  if (!WiFi.config(localIP, gateway, subnet, dns)) {
    Serial.println("Static IP configuration failed, falling back to DHCP");
  }
#endif

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi network ");
  Serial.println(WIFI_SSID);

  // WiFi is additive - don't block screen operation forever if the network
  // isn't available. Bluetooth/button control still works without it.
  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.print("WiFi connected, IP address: ");
    Serial.println(WiFi.localIP());

    if (MDNS.begin("screenmotor")) {
      Serial.println("mDNS responder started: http://screenmotor.local");
    }
  } else {
    Serial.println();
    Serial.println("WiFi connection failed; continuing without the HTTP API");
  }
}

void setupWebServer() {
  server.on("/", HTTP_GET, handleApiRoot);
  server.on("/status", HTTP_GET, handleApiStatus);
  server.on("/up", HTTP_POST, handleApiUp);
  server.on("/down", HTTP_POST, handleApiDown);
  server.on("/stop", HTTP_POST, handleApiStop);
  server.on("/up", HTTP_OPTIONS, handleApiOptions);
  server.on("/down", HTTP_OPTIONS, handleApiOptions);
  server.on("/stop", HTTP_OPTIONS, handleApiOptions);
  server.begin();
  Serial.println("HTTP server started");
}

void addCorsHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void handleApiOptions() {
  addCorsHeaders();
  server.send(204);
}

void handleApiRoot() {
  addCorsHeaders();
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleApiStatus() {
  addCorsHeaders();

  String state = "idle";
  if (currentAction == ACTION_UP) {
    state = "up";
  } else if (currentAction == ACTION_DOWN) {
    state = "down";
  }

  String position = "unknown";
  if (knownPosition == POSITION_TOP) {
    position = "top";
  } else if (knownPosition == POSITION_BOTTOM) {
    position = "bottom";
  }

  JsonDocument doc;
  doc["state"] = state;
  doc["position"] = position;
  doc["wifi_connected"] = WiFi.status() == WL_CONNECTED;
  doc["bluetooth_connected"] = SerialBT.connected();

  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

// Shared entry point for every HTTP command. Mirrors the same primitives
// (currentRequest / doAction) the Bluetooth path uses, but with its own
// semantics: /stop always works, a direction request is a no-op if already
// moving that way, and is refused (not reversed) if moving the other way.
void requestApiAction(ActionRequest req) {
  addCorsHeaders();

  if (req == REQ_STOP) {
    currentRequest = REQ_STOP;
    doAction(0);
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }

  Action requestedAction = (req == REQ_UP) ? ACTION_UP : ACTION_DOWN;

  if (currentAction == ACTION_IDLE) {
    if (wouldDriveIntoKnownLimit(req)) {
      server.send(200, "application/json", "{\"ok\":true,\"note\":\"already at that limit\"}");
      return;
    }
    currentRequest = req;
    doAction(0);
    server.send(200, "application/json", "{\"ok\":true}");
  } else if (currentAction == requestedAction) {
    server.send(200, "application/json", "{\"ok\":true,\"note\":\"already in progress\"}");
  } else {
    server.send(409, "application/json", "{\"ok\":false,\"error\":\"stop the current movement first\"}");
  }
}

void handleApiUp() {
  requestApiAction(REQ_UP);
}

void handleApiDown() {
  requestApiAction(REQ_DOWN);
}

void handleApiStop() {
  requestApiAction(REQ_STOP);
}

void respondToController(JsonDocument jsonDoc, bool borderDetected) {
  String requestString = jsonDoc["request"];
  String pinStatus = jsonDoc["pin_status"];
  SerialBT.print("Command executed successfully: req - " + requestString + ", pin - " + pinStatus + ", position - ");
  SerialBT.println(borderDetected ? 1 : 0);
}

void handlePositionSensor(bool borderDetected) {
  if (currentAction != ACTION_IDLE && shouldStopForBorder(borderDetected)) {
    // Capture which direction got us here before doAction/stopAll resets
    // currentAction to idle.
    ScreenPosition reachedPosition = (currentAction == ACTION_UP) ? POSITION_TOP : POSITION_BOTTOM;
    currentRequest = REQ_STOP;
    doAction(0);
    setKnownPosition(reachedPosition);
  }
}

void convertRequestToAction(JsonDocument jsonDoc) {
  // current action is what the motors are doing
  // current request is what I've asked the thing to do next
  // pin status is pressed or unpressed
  bool pinStatus = jsonDoc["pin_status"];
  currentRequest = jsonDoc["request"];

  if (currentAction != ACTION_IDLE) {
    if (pinStatus) {
      // pressing any button again while already moving stops it
      currentRequest = REQ_STOP;
    } else {
      // releasing a button doesn't stop the motor by itself - it keeps
      // running until handlePositionSensor's continuous check confirms a
      // border, or a button is pressed again
      return;
    }
  } else if (!pinStatus) {
    // a release event with nothing already moving - nothing to do
    return;
  } else if (wouldDriveIntoKnownLimit(currentRequest)) {
    // fresh press, but we're already resting at the limit this would drive
    // further into - refuse rather than engage the motor for nothing
    return;
  }

  doAction(0);
}

void doAction(int delayTime) {
  //do an action based on the request, and set the action
  if (currentRequest == REQ_UP) {
    Serial.println("up requested");
    spinForward();
  } else if (currentRequest == REQ_DOWN) {
    Serial.println("down requested");
    spinBackward();
  } else if (currentRequest == REQ_STOP){
    Serial.println("stop requested");
    stopAll(delayTime);
  }
}

JsonDocument processBT() {
  // Read the incoming data as a string
  //String incomingData = SerialBT.readString();
  String incomingData = SerialBT.readStringUntil('\n');
  Serial.print("Received JSON: ");
  Serial.println(incomingData);

  // Create a JSON document to hold the parsed data
  JsonDocument jsonDoc; // Adjust the size as needed

  // Attempt to deserialize the JSON data from the incoming string
  DeserializationError error = deserializeJson(jsonDoc, incomingData);

  // Check if deserialization was successful
  jsonDoc["error"] = "";

  if (error)
  {
    jsonDoc["error"] = error.c_str();
    return jsonDoc;  // Exit the loop if there's an error
  }

  return jsonDoc;
}

void spinForward() {
  currentAction = ACTION_UP;
  currentMoveStartedAt = millis();
  // Starting from within a border zone? Require it to clear before the
  // stop-on-border check arms again, so this move can actually escape.
  borderClearedThisMove = !isBorderConfirmed();
  Serial.println("Moving Forward");
  digitalWrite(motor1Pin1, LOW);
  digitalWrite(motor1Pin2, HIGH);
  digitalWrite(motor2Pin1, LOW);
  digitalWrite(motor2Pin2, HIGH);
}

void spinBackward() {
  currentAction = ACTION_DOWN;
  currentMoveStartedAt = millis();
  // See the matching comment in spinForward().
  borderClearedThisMove = !isBorderConfirmed();
  Serial.println("Moving Backwards");
  digitalWrite(motor1Pin1, HIGH);
  digitalWrite(motor1Pin2, LOW);
  digitalWrite(motor2Pin1, HIGH);
  digitalWrite(motor2Pin2, LOW);
}

void stopAll(int delayTime) {
  currentAction = ACTION_IDLE;
  Serial.println("Motor stopped");
  digitalWrite(motor1Pin1, LOW);
  digitalWrite(motor1Pin2, LOW);
  digitalWrite(motor2Pin1, LOW);
  digitalWrite(motor2Pin2, LOW);
  delay(delayTime);
}
