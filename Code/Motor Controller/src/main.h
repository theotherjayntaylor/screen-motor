#include <ArduinoJson.h>

void reconnectBT();
void connectBT();
void spinForward();
void spinBackward();
void stopAll(int delayTime);
void doAction(int delayTime);
JsonDocument processBT();
void convertRequestToAction(JsonDocument jsonDoc);
void respondToController(JsonDocument jsonDoc);
void handlePositionSensor(int positionSensor);