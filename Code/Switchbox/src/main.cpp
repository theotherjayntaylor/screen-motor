#include <Arduino.h>
#include <BluetoothSerial.h>
#include <ArduinoJson.h>

#include "enums.h"
#include "pins.h"
#include "main.h"
// Create a BluetoothSerial object to handle Bluetooth communication
BluetoothSerial SerialBT;
String myBTName = "ScreenControlPanel";
String connectToBtName = "ScreenMotor";


// Define a struct to encapsulate button-related variables
struct Button
{
  ActionRequest buttonRequestType;
  const int pin; // Pin where the button is connected
  int currentState;     // Current button state
  int lastState; // Last button state
  bool isOn;     // ON/OFF state to represent if the button is toggled
};

// Initialize an array of Button structs with initial values for multiple buttons
Button buttons[] = {
    {REQ_UP, upButtonPin, 0, 0, false},
    {REQ_DOWN, downButtonPin, 0, 0, false}
};

// Calculate the number of buttons in the array
const int numButtons = sizeof(buttons) / sizeof(buttons[0]);

void setup()
{
  // Initialize serial communication for debugging
  Serial.begin(115200);
  // connect to bluetooth device
  connectBT();
  //initialize the buttons
  setupButtons();
}

void loop()
{
  // check whether anything came back from the device.
  readBTResponse();
  // Call the function to handle button state changes
  loopThroughButton();

  if (!SerialBT.hasClient()) {
    reconnectBT();
  }

  delay(50); // Small delay to avoid overwhelming the loop
}

void reconnectBT() {
  digitalWrite(BUILTIN_LED, LOW);
  Serial.println("Bluetooth Lost, reconnecting");
  delay(10000);
  connectBT();
}

void setupButtons() {
   // Set all button pins as input
  for (int i = 0; i < numButtons; i++)
  {
    pinMode(buttons[i].pin, INPUT);
  }
}

void readBTResponse() {
  // Check if data is received from the Motor device
  // TODO: this should probably return the motor state
  if (SerialBT.available())
  {
    // Read the incoming data from the motor device
    String received = SerialBT.readStringUntil('\n');
    Serial.println("Received from " + connectToBtName + ": " + received);
  }
}

void connectBT () {
  // Set the built-in LED pin as output
  pinMode(BUILTIN_LED, OUTPUT);
  // Start Bluetooth communication in Master mode with device name "ScreenControlPanel"
  // Passing 'true' as the second argument enables master mode
  SerialBT.begin(myBTName, true);
  Serial.println("ESP32 Master Bluetooth Serial Started. Discoverable as " + myBTName + ".");

  // Attempt to connect to the ScreenMotor
  while (!SerialBT.connect(connectToBtName))
  {
    Serial.println("Trying to connect to " + connectToBtName +"...");
    delay(1000); // Wait for 1 second before retrying
  }

  Serial.println("Connected to " + connectToBtName);
  // Turn on the built-in LED to indicate a successful connection
  digitalWrite(BUILTIN_LED, HIGH);
}

void loopThroughButton()
{
  // Loop through each button in the array
  for (int i = 0; i < numButtons; i++)
  {
    // Read the current state of the button
    buttons[i].currentState = digitalRead(buttons[i].pin);

    // Check if the button state has changed from its last recorded state
    if (buttons[i].currentState != buttons[i].lastState)
    {
      // Toggle the ON/OFF state of the button
      buttons[i].isOn =  (buttons[i].currentState == HIGH);

      // Create a JSON document to send the button state
      JsonDocument jsonDoc; 
      // Add the pin number and its state to the JSON document
      jsonDoc["request"] = buttons[i].buttonRequestType;
      jsonDoc["pin_status"] = buttons[i].isOn;

      // Serialize the JSON document into a string
      String jsonString;
      serializeJson(jsonDoc, jsonString);

      // Send the JSON string to the motor device via Bluetooth
      Serial.println("sending Json");
      SerialBT.println(jsonString);
      buttons[i].lastState = buttons[i].currentState;

      // Small delay to debounce the button press
      delay(50);
    }
  }
}
