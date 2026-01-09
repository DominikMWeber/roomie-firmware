# Captive Portal Module

WiFi credential provisioning via HTTP captive portal.

## Overview

When the device has no stored WiFi credentials, it enters AP (Access Point) mode and hosts a web server. Users can:
1. Connect to the "Roomie_Setup" hotspot
2. Open any website (or go to 192.168.4.1)
3. Enter WiFi SSID and password
4. Device saves credentials and connects to WiFi

## Architecture

- **C Interface**: Pure C API for integration with rest of firmware
- **C++ Implementation**: Uses `esp_http_server` (ESP-IDF native, portable)
- **Separate HTML**: Easy-to-customize landing page in `data/portal.html`
- **Auto-embedded**: HTML is embedded into C++ at build time via `build_embed_html.py`

## Build System

The `build_embed_html.py` script:
- Runs before compilation (configured in `platformio.ini`)
- Reads `data/portal.html`
- Generates `lib/captive_portal/portal_html.h` with embedded HTML
- This allows easy HTML customization without C++ changes

## Usage

```c
#include "captive_portal.h"
#include "credential_storage.h"

void setup() {
    credential_storage_init();
    
    // Check if credentials exist
    char ssid[32], password[64];
    int result = credential_storage_load_wifi(ssid, 32, password, 64);
    
    if (result != CRED_STORAGE_OK) {
        // No credentials - start portal
        captive_portal_init();
        captive_portal_start();
        
        // Wait for user to provide credentials
        while (!captive_portal_is_configured()) {
            captive_portal_loop();
            delay(100);
        }
        
        // Stop portal and proceed with WiFi connection
        captive_portal_stop();
    }
    
    // Now WiFi credentials are available
    // Continue with WiFi setup...
}
```

## Customization

Edit `data/portal.html` to change:
- Colors, fonts, styling
- Form labels
- Instructions text
- Logo/branding

The HTML file is self-contained with embedded CSS and JavaScript.

## Technical Details

- **AP Mode SSID**: `Roomie_Setup`
- **AP Password**: `roomie1234`
- **Server Address**: `192.168.4.1`
- **Endpoints**:
  - `GET /` - Serve HTML
  - `POST /api/configure` - Accept credentials
  - `GET /*` - Redirect all other URLs to root (standard captive portal behavior)
- **Storage**: Credentials saved to NVS via `credential_storage_save_wifi()`

## ESP-IDF Portability

Uses only ESP-IDF native APIs:
- `esp_http_server.h` - HTTP server (built into ESP-IDF)
- `esp_wifi.h` - WiFi control
- `lwip/sockets.h` - Networking

When migrating to pure ESP-IDF (without Arduino), only build configuration changes are needed.
