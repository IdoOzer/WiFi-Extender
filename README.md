# ESP32-S3 WiFi Range Extender (repeater with NAT)

> **v1** — working repeater using the Arduino WiFi API. A lower-level **v2**
> (ESP-IDF / lwIP deep dive) is coming soon.

Turns an **ESP32-S3** into a WiFi range extender. The board joins your existing
home WiFi as a client, broadcasts a **new** WiFi network of its own, and routes
traffic between the two using **NAPT** (NAT) so devices on the new network reach
the internet through the home router.

## What it demonstrates

- Running as **station and access point at the same time** (`WIFI_AP_STA`)
- A built-in **DHCP server** handing out addresses on the AP side
- **NAPT / NAT** routing between two interfaces (`WiFi.AP.enableNAPT(true)`)
- Event-driven WiFi handling (connect, got-IP, disconnect)
- A separate subnet (`192.168.50.x`) chosen to avoid clashing with the router

## How it works

```mermaid
sequenceDiagram
    participant P as Phone
    participant E as ESP32 extender
    participant R as Home router
    participant N as Internet
    P->>E: request from 192.168.50.2
    Note over E: NAT rewrites sender<br/>to 192.168.0.114
    E->>R: forwarded
    R->>N: out to the internet
    N-->>R: reply
    R-->>E: reply to 192.168.0.114
    Note over E: NAT restores<br/>to 192.168.50.2
    E-->>P: reply delivered
```

1. **AP side:** starts a new network and a DHCP server on `192.168.50.1`.
2. **STA side:** connects to the home WiFi and gets an IP from the router.
3. When the STA side gets its IP, **NAPT is enabled**, so packets from AP-side
   clients are translated and forwarded out through the home connection.

Status is printed over serial (115200): STA IP + gateway, AP SSID + IP, and
`NAPT enabled`.

## Hardware

- ESP32-S3 DevKitC-1 (N16R8)
- USB-C data cable for power/flashing

## Configure

Your home WiFi credentials live in a separate `secrets.h` file that is **not**
committed to git (see `.gitignore`), so your password never ends up on GitHub.

1. Copy the template:
   ```bash
   cp secrets.h.example secrets.h
   ```
2. Edit `secrets.h` with your home WiFi:
   ```c
   #define STA_SSID "YOUR-HOME-WIFI-NAME"
   #define STA_PASS "YOUR-HOME-WIFI-PASSWORD"
   ```

The new network defaults to SSID `ESP32-Extender`, password `extender1234`
(change these in `WiFiExtender.ino` if you like).

## Build & flash (Arduino CLI)

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi WiFiExtender
arduino-cli upload  --fqbn esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi -p <PORT> WiFiExtender
```

## Notes & limits

- 2.4 GHz only.
- First version, no extra encryption layer beyond WPA2 on both links.
- Range depends on placement — put the board between the router and the weak spot.
