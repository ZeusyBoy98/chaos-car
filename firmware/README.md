# chaos-car firmware

ESP32-C3 sketch that polls a SnackYou-style Go API and drives two DRV8833 motors plus a hammer servo.

## API usage

The firmware only talks to the **ESP endpoints** on the Go backend. The web app and other clients use the lock/state/fire endpoints; the robot reads the resulting state and acknowledges fire.

```mermaid
sequenceDiagram
    participant App as Web app
    participant API as Go API
    participant ESP as ESP32-C3

    App->>API: POST /api/lock
    App->>API: PUT /api/state { yaw, pitch }
    API-->>ESP: GET /api/esp/state
    ESP->>ESP: drive motors from yaw + pitch

    App->>API: POST /api/fire
    API-->>ESP: GET /api/esp/state (fire=true)
    ESP->>ESP: servo 0° → 90° → 0°
    ESP->>API: POST /api/esp/ack { version }
```

### Endpoints the firmware calls

| Method | Path | Purpose |
|--------|------|---------|
| GET | `/api/esp/state` | Poll current commands (~10 Hz) |
| POST | `/api/esp/ack` | Clear the transient `fire` flag after hammer strike |

Set `API_BASE_URL` in `chaos_car.ino` to the base including `/api`, e.g. `http://192.168.1.10:8080/api`.

### State response

```json
{
  "yaw": 0,
  "pitch": 0,
  "fire": false,
  "version": 12
}
```

| Field | Firmware meaning |
|-------|------------------|
| `pitch` | Forward/back speed, `-10` (fast reverse) to `10` (fast forward), `0` = stop |
| `yaw` | Turn speed, `-10` (clockwise/right) to `10` (anticlockwise/left), `0` = no turn |
| `fire` | When `true`, run the hammer servo sequence once for this `version` |
| `version` | Increments on every state change or fire; used to dedupe fire and ack |

Values are clamped to `-10..10` in firmware even if the API sends something outside that range.

### Differential drive mapping

Each poll applies:

```
left  = pitch + yaw
right = pitch - yaw
```

Both sides are clamped to `-10..10`, then mapped to DRV8833 PWM. Positive = forward, negative = reverse.

Examples:

| pitch | yaw | Result |
|-------|-----|--------|
| `5` | `0` | Drive forward |
| `-3` | `0` | Drive backward |
| `0` | `-4` | Turn right in place |
| `0` | `4` | Turn left in place |
| `6` | `-2` | Forward while turning right |

### Fire + ack

1. Web client with the lock calls `POST /api/fire`.
2. API sets `fire: true` and bumps `version`.
3. Firmware sees `fire: true` with a new `version`, stops motors, moves the servo `0° → 90° → 0°`.
4. Firmware calls `POST /api/esp/ack` with `{ "version": <same version> }`.
5. API clears `fire` back to `false`.

Fire is only executed once per `version` so repeated polls do not re-trigger the hammer.

### Safety

If WiFi drops or state polling fails for more than 2 seconds, both motors are stopped until polling succeeds again.

## Flashing

1. Install board support for **ESP32-C3** and libraries **ArduinoJson** + **ESP32Servo**.
2. Set `WIFI_SSID`, `WIFI_PASSWORD`, and `API_BASE_URL` in `chaos_car.ino`.
3. Set `API_USE_HTTPS` to `1` if the base URL uses `https://`.
4. Upload `chaos_car.ino` from the Arduino IDE.

The full client-side API (lock, state, fire) follows the same model as [SnackYou](https://github.com/ZeusyBoy98/SnackYou/blob/main/api/docs.md), minus camera endpoints.
