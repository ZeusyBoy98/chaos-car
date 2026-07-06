# chaos-car
A chaotic rc car that anyone can control

Try it out here: [https://zeusyboy.com/chaos-car/App](https://zeusyboy.com/chaos-car/App)

## Firmware

See [firmware/README.md](firmware/README.md) for how the ESP32-C3 polls the Go API (`/api/esp/state`, `/api/esp/ack`) and maps `pitch`/`yaw` to differential drive.
