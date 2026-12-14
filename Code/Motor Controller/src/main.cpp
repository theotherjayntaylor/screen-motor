#include <Arduino.h>
#include <BluetoothSerial.h>

#include "enums.h"
#include "pins.h"
#include "main.h"

Action currentAction = ACTION_IDLE;
ActionRequest currentRequest = REQ_NONE;
bool lastPinStatus = false;
// Create a BluetoothSerial object to handle Bluetooth communication
BluetoothSerial SerialBT;
String myBTName = "ScreenMotor";
String connectToBtName = "ScreenControlPanel";

void setup()
{
  // Initialize serial communication at 115200 baud rate for debugging
  Serial.begin(115200);

  connectBT();
  // Set the built-in LED pin as output
  pinMode(BUILTIN_LED, OUTPUT);

  pinMode(positionPin, INPUT);
  pinMode(motor1Pin1, OUTPUT);
  pinMode(motor1Pin2, OUTPUT);
  pinMode(motor2Pin1, OUTPUT);
  pinMode(motor2Pin2, OUTPUT);
}

void loop()
{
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
   
    respondToController(jsonDoc);
  }

  // handle position sensor going high
  int positionSensor = digitalRead(positionPin);
  if (digitalRead(positionPin) == HIGH) {
    handlePositionSensor(positionSensor);
  }
  

  if (!SerialBT.connected()) {
    reconnectBT();
  }

  delay(50);  // Small delay to avoid overwhelming the loop
}

void reconnectBT() {
  digitalWrite(BUILTIN_LED, LOW);
  // stop the motors, just in case
  currentRequest = REQ_STOP;
  bool lastPinStatus = false;
  doAction(0);
  Serial.println("Bluetooth Lost, reconnecting");
  delay(10000);
  connectBT();
}

void connectBT() {

  // Start Bluetooth communication in Master mode with device name "ScreenControlPanel"
  // Passing 'true' as the second argument enables master mode
  SerialBT.begin(myBTName);
  Serial.println(myBTName + " Bluetooth Serial Started. Waiting for Master to connect...");

  while (!SerialBT.connected())
  {
    delay(1000);  // Wait for 1 second before checking again
    Serial.println("Waiting for " + connectToBtName + " to be connected...");
  }

  // Once connected, print a confirmation message
  Serial.println("Connected to " + connectToBtName);
  // Turn on the built-in LED to indicate a successful connection
  digitalWrite(BUILTIN_LED, HIGH);
}


void respondToController(JsonDocument jsonDoc) {
  String requestString = jsonDoc["request"];
  String pinStatus = jsonDoc["pin_status"];
  int position = digitalRead(positionPin);;
  SerialBT.print("Command executed successfully: req - " + requestString + ", pin - " + pinStatus + ", position - ");
  SerialBT.println(position);
}

void handlePositionSensor(int positionSensor) {
  if (positionSensor == HIGH && lastPinStatus == false && currentAction != ACTION_IDLE) {
    currentRequest = REQ_STOP;
    doAction(0);
  }
}
void convertRequestToAction(JsonDocument jsonDoc) {
  // current action is what the motors are doing
  // current request is what I've asked the thing to do next
  // pin status is pressed or unpressed
  // position sensor is high if it detects black, so things should stop as soon as button is not pressed
  bool pinStatus = jsonDoc["pin_status"];
  lastPinStatus = pinStatus;
  currentRequest = jsonDoc["request"];
  int positionSensor = digitalRead(positionPin);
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
      if (positionSensor == HIGH) {
        currentRequest = REQ_STOP;
    } else {
      return;
    }
    }
  } else if (!pinStatus) {
    if (positionSensor == HIGH) {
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