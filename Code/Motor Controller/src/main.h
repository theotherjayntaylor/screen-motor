#include <ArduinoJson.h>

void setupBT();
void maintainBtConnection();
void spinForward();
void spinBackward();
void stopAll(int delayTime);
void doAction(int delayTime);
JsonDocument processBT();
void convertRequestToAction(JsonDocument jsonDoc);
void respondToController(JsonDocument jsonDoc, bool borderDetected);
void handlePositionSensor(bool borderDetected);
bool sampleBorderOnce();
bool isBorderConfirmed();
bool shouldStopForBorder(bool borderDetected);
void setKnownPosition(ScreenPosition position);
bool wouldDriveIntoKnownLimit(ActionRequest req);
void enforceMaxMoveDuration();

void setupWifi();
void setupWebServer();
void addCorsHeaders();
void handleApiRoot();
void handleApiStatus();
void handleApiOptions();
void requestApiAction(ActionRequest req);
void handleApiUp();
void handleApiDown();
void handleApiStop();
