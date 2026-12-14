typedef enum requested {
  REQ_NONE,
  REQ_UP,
  REQ_DOWN,
  REQ_STOP
} ActionRequest;

typedef enum action {
  ACTION_UP,
  ACTION_DOWN,
  ACTION_IDLE
} Action;

// Which limit the screen last definitively confirmed it reached. Persisted
// across reboots since the screen doesn't un-learn its position just
// because power was cycled.
typedef enum position {
  POSITION_UNKNOWN,
  POSITION_TOP,
  POSITION_BOTTOM
} ScreenPosition;