#include <Arduino.h>
#include <BluetoothSerial.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

#include "enums.h"
#include "pins.h"
#include "wifi_credentials.h"
#include "main.h"

Action currentAction = ACTION_IDLE;
ActionRequest currentRequest = REQ_NONE;
bool lastPinStatus = false;
// Create a BluetoothSerial object to handle Bluetooth communication
BluetoothSerial SerialBT;
String myBTName = "ScreenMotor";
String connectToBtName = "ScreenControlPanel";

WebServer server(80);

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
        document.getElementById('status').textContent = 'status: ' + data.state;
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

    convertRequestToAction(jsonDoc, borderDetected);

    respondToController(jsonDoc, borderDetected);
  }

  // handle the position sensor confirming a border, regardless of source
  handlePositionSensor(borderDetected);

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

  JsonDocument doc;
  doc["state"] = state;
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
  if (borderDetected && lastPinStatus == false && currentAction != ACTION_IDLE) {
    currentRequest = REQ_STOP;
    doAction(0);
  }
}
void convertRequestToAction(JsonDocument jsonDoc, bool borderDetected) {
  // current action is what the motors are doing
  // current request is what I've asked the thing to do next
  // pin status is pressed or unpressed
  // borderDetected is true once the position sensor's reading is confirmed, so things should stop as soon as button is not pressed
  bool pinStatus = jsonDoc["pin_status"];
  lastPinStatus = pinStatus;
  currentRequest = jsonDoc["request"];
  /*
    if the current action is idle
      if down is requested and pin is start
        do not modify request move down
      if up is requested and pin is start
        do not modify request move up
      if down is requested and pin is stop and position is high
        modify request stop
      if up is requested and pin is stop and position is high
        modify request stop

    if the current action is not idle
      if pin is start
        modify request stop
      if pin is stop
        return

  */

  if (currentAction != ACTION_IDLE) {
    if(pinStatus) {
      currentRequest = REQ_STOP;
    } else {
      if (borderDetected) {
        currentRequest = REQ_STOP;
    } else {
      return;
    }
    }
  } else if (!pinStatus) {
    if (borderDetected) {
      currentRequest = REQ_STOP;
    } else {
      return;
    }
  }
  int delayTime = 0;
  doAction(delayTime);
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
  Serial.println("Moving Forward");
  digitalWrite(motor1Pin1, LOW);
  digitalWrite(motor1Pin2, HIGH);
  digitalWrite(motor2Pin1, LOW);
  digitalWrite(motor2Pin2, HIGH);
}

void spinBackward() {
  currentAction = ACTION_DOWN;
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
