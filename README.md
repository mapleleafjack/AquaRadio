# AquaRadio

An ESP32-based web radio and interactive robot companion with real-time audio-reactive visualisations on a 128×160 ST7735 TFT display. Features internet radio streaming, AI-powered chat via a local TTS/Chat server (OpenAI), and a rotary encoder-driven menu system. All user settings persist to NVS flash.

---

## Table of Contents

- [Features](#features)
- [Hardware](#hardware)
- [Pin Mapping](#pin-mapping)
- [Software Architecture](#software-architecture)
- [Project Structure](#project-structure)
- [Visualisations](#visualisations)
- [Menu System & UI States](#menu-system--ui-states)
- [Audio Pipeline](#audio-pipeline)
- [Robo-Buddy TTS/Chat Server](#robo-buddy-ttschat-server)
- [Configuration Reference](#configuration-reference)
- [NVS Persistent Settings](#nvs-persistent-settings)
- [Build & Flash](#build--flash)
- [Adding a New Visualisation](#adding-a-new-visualisation)
- [Adding a New Radio Station](#adding-a-new-radio-station)
- [Contributing](#contributing)
- [License](#license)

---

## Features

- **Internet radio streaming** — MP3 streams via ICY protocol with automatic retry and exponential backoff
- **6 visualisations** — DNA helix, Aquarium (fish school + bubbles), Frequency Bars, Digital Clock, Rainbow, and Robot Face
- **Audio-reactive animations** — real-time FFT analysis feeds amplitude data to visualisations
- **AI Robot Companion (Robo-Buddy)** — GPT-4o-mini chat with OpenAI TTS, mood-aware animated robot eyes
- **Web Chat UI** — browser-based chat interface that queues messages for device playback
- **Rotary encoder + button** — navigate menus, adjust settings, play/pause radio
- **Per-visualisation settings** — sensitivity, colors, speed, eye geometry, mood, etc.
- **NVS persistence** — all user settings saved to ESP32 flash with debounced writes
- **Dual-core architecture** — audio streaming on core 0, UI/rendering on core 1
- **PWM backlight control** — adjustable display brightness (0–255)
- **NTP time sync** — used by the Digital Clock visualisation
- **Boot logo** — 64×64 octopus icon shown on startup

---

## Hardware

| Component | Specification |
|---|---|
| **MCU** | ESP32 DevKit v1 (dual-core, 240 MHz) |
| **Display** | 128×160 ST7735 TFT (SPI, GreenTab2 variant) |
| **Audio DAC** | I2S external DAC (e.g. MAX98357A or PCM5102) |
| **Input** | Rotary encoder with push button (full quadrature) |
| **Framework** | Arduino via PlatformIO (`espressif32@6.5.0`) |

---

## Pin Mapping

### TFT Display (SPI)

| Signal | GPIO | Notes |
|---|---|---|
| MOSI (DIN) | 23 | SPI data |
| SCLK (SCK) | 18 | SPI clock |
| CS | 15 | Chip select |
| DC (RS) | 2 | Data/command |
| RST (RES) | 4 | Reset |
| BL | 32 | Backlight (PWM, channel 0, 5 kHz) |
| MISO | -1 | Not connected |

### I2S Audio DAC

| Signal | GPIO |
|---|---|
| BCLK | 14 |
| LRC (WS) | 12 |
| DOUT (DIN) | 22 |

### Rotary Encoder

| Signal | GPIO | Notes |
|---|---|---|
| CLK (A) | 26 | Full quadrature mode |
| DT (B) | 27 | Full quadrature mode |
| SW (Button) | 25 | Active LOW, internal pull-up, 15 ms debounce |

> **Detent divisor:** Every 4 raw encoder counts = 1 logical detent (configured via `kDetent` in `types.cpp`).

---

## Software Architecture

```
┌─────────────────────────────────────────────────────────┐
│                     CORE 1 (loop)                       │
│                                                         │
│  ┌──────────┐   ┌──────────────┐   ┌────────────────┐  │
│  │  Input    │──▶│  MenuManager │──▶│  Screen Owner  │  │
│  │ (encoder) │   │  (state +    │   │  (one at a     │  │
│  │           │   │   menus)     │   │   time)        │  │
│  └──────────┘   └──────────────┘   │                 │  │
│                                     │  Display (Vis)  │  │
│                                     │  Menu           │  │
│                                     │  Adjust*        │  │
│                                     └────────────────┘  │
├─────────────────────────────────────────────────────────┤
│                     CORE 0 (tasks)                      │
│                                                         │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐  │
│  │ streamTask   │  │ ttsTask      │  │ devicePoll   │  │
│  │ (MP3 radio)  │  │ (TTS/Chat)   │  │ (3s poll)    │  │
│  └──────────────┘  └──────────────┘  └──────────────┘  │
└─────────────────────────────────────────────────────────┘
```

### Key Design Rules

- **Screen transitions happen ONLY at the top of `loop()`** — never inside callbacks or ISRs
- **Menu callbacks ONLY set state variables and dirty flags** — zero TFT calls, zero heap allocation
- **Only one visualisation is instantiated at a time** — others are freed via `std::unique_ptr`
- **Audio runs on core 0**, UI/rendering on core 1 — no shared TFT access across cores
- **NVS writes are debounced** (500 ms) to avoid flash wear

### State Machines

**`UiState`** — controls which screen owns the display:

| State | Description |
|---|---|
| `Display` | Active visualisation (full-screen animation) |
| `Menu` | Scrollable menu list |
| `AdjustVolume` | Single-value editor for volume |
| `AdjustBrightness` | Single-value editor for brightness |
| `AdjustStation` | Radio station selector |
| `AdjustVisValue` | Generic per-visualisation parameter editor |

**`VisKind`** — which visualisation is loaded:

| Value | Class | Audio-reactive |
|---|---|---|
| `DNA` | `DNA` | Yes (32-band amplitude → helix rungs) |
| `Aquarium` | `Aquarium` | Yes (average level → fish speed) |
| `Bands` | `Bars` | Yes (FFT bands → bar heights) |
| `Clock` | `DigitalClock` | No |
| `Rainbow` | `Rainbow` | No |
| `RobotFace` | `RobotFace` | Yes (level → mouth animation) |

---

## Project Structure

```
NewBoard/
├── platformio.ini              # Build config, pin defines, library deps
├── include/
│   └── User_Setup.h            # TFT_eSPI driver config (ST7735, pins, fonts)
├── src/
│   ├── main.cpp                # Setup, loop, state transitions, vis lifecycle
│   ├── types.h                 # Enums (UiState, VisKind), VisSetting struct, externs
│   ├── types.cpp               # Radio station list, encoder/volume tuning constants
│   ├── AudioManager.h/cpp      # Audio streaming, TTS, chat — runs on core 0
│   ├── MenuManager.h/cpp       # Menu tree, input handling, NVS save, adjust screens
│   ├── audio_analyzer.h/cpp    # Real-time FFT (arduinoFFT), thread-safe sample FIFO
│   ├── audio_output_fft.h      # I2S output subclass that taps samples for FFT
│   ├── utils.h/cpp             # HSV→RGB565, color quantisation helpers
│   ├── Icons.h                 # 64×64 boot logo (PROGMEM bitmap)
│   ├── components/
│   │   └── menu.h/cpp          # Generic scrollable `Menu` class (label + callback)
│   └── animations/
│       ├── dna.h/cpp           # Double-helix visualisation (sprite-based)
│       ├── aquarium.h/cpp      # Fish school + bubbles (sprite-based)
│       ├── fish_school.h/cpp   # Fish swarm logic (up to 10 fish)
│       ├── fish.h/cpp          # Individual fish entity
│       ├── bubble.h/cpp        # Rising bubble particles
│       ├── bars.h/cpp          # Frequency bar chart (sprite-based)
│       ├── clock.h/cpp         # NTP digital clock with color-cycling
│       ├── rainbow.h/cpp       # Static rainbow gradient
│       └── robot_face.h/cpp    # Animated robot eyes (RoboEyes library)
├── lib/
│   └── RoboEyesTFT/
│       └── RoboEyesTFT_eSPI.h  # TFT_RoboEyes: double-buffered eye animation engine
├── server/
│   ├── tts_server.py           # Flask server: TTS proxy + Chat AI (Robo-Buddy)
│   ├── requirements.txt        # Python deps: flask, openai, python-dotenv, pydub
│   └── static/
│       └── index.html          # Web chat UI for Robo-Buddy
├── data/
│   └── sounds/
│       └── yamete.wav          # Sound asset
└── test/
    └── README
```

---

## Visualisations

### DNA Helix
A rotating double-helix rendered with sprite-based double buffering. Audio amplitude modulates the rung thickness/brightness across 32 interpolated bands.

**Adjustable settings:**
| Setting | Variable | Range | Step |
|---|---|---|---|
| Sensitivity | `gSensitivity` | 0.1 – 3.0 | 0.1 |
| Rotation | `gHelixRot` | -180 – 180 | 1.0 |

### Aquarium
An underwater scene with a school of up to 10 fish and rising bubbles. Audio level modulates fish swimming speed. Fish positions are preserved across vis switches.

**Adjustable settings:**
| Setting | Variable | Range | Step |
|---|---|---|---|
| Sensitivity | `gSensitivity` | 0.1 – 3.0 | 0.1 |
| Fish speed | `gFishSpeed` | 0.1 – 2.0 | 0.1 |
| Fish count | `gFishCount` | 1 – 32 | 1.0 |
| Fish color | `gFishHue` | 0 – 359 | 1.0 |
| Bg color | `gBgHue` | 0 – 359 | 1.0 |

### Frequency Bars
Classic frequency spectrum bar chart driven by real-time FFT analysis. Uses `AudioAnalyzer` for band computation.

**Adjustable settings:**
| Setting | Variable | Range | Step |
|---|---|---|---|
| Sensitivity | `gSensitivity` | 0.1 – 3.0 | 0.1 |
| Bar color | `gBarsHue` | 0 – 359 | 1.0 |

### Digital Clock
NTP-synced digital clock with color-cycling digits. No adjustable settings.

### Rainbow
Static rainbow gradient fill. No adjustable settings.

### Robot Face (Robo-Buddy)
Animated robot eyes using the `TFT_RoboEyes` library with double-buffered sprite rendering. Supports moods (default, tired, angry, happy), auto-blink, idle eye movement, and audio-reactive mouth animation.

**Special behaviors:**
- **Stops radio playback** when entering this mode
- **Sends a greeting** on first load via the TTS/Chat server
- **Short click** triggers a random expression + sends a chat request
- **Background polling** (every 3s) checks for queued messages from the web UI
- **Mood is set dynamically** from the AI server response (`X-Mood` header)

**Adjustable settings:**
| Setting | Variable | Range | Step |
|---|---|---|---|
| Eye size | `gRoboEyeSize` | 10 – 50 | 2.0 |
| Eye spacing | `gRoboEyeSpace` | 2 – 30 | 2.0 |
| Corner rounding | `gRoboEyeRadius` | 0 – 20 | 1.0 |
| Eye color | `gRoboEyeHue` | 0 – 350 | 10.0 |
| Mood | `gRoboMood` | 0 – 3 | 1.0 |

> Mood values: 0 = default, 1 = tired, 2 = angry, 3 = happy

---

## Menu System & UI States

### Input Controls

| Action | Context | Effect |
|---|---|---|
| **Long press** (≥1s) | Display | Open main menu |
| **Long press** (≥1s) | Menu/Adjust | Return to display |
| **Short click** | Display (radio vis) | Play/pause radio |
| **Short click** | Display (Robot Face) | Trigger expression + chat |
| **Short click** | Menu | Select highlighted item |
| **Short click** | Adjust screen | Confirm value, return to menu |
| **Rotate** | Display (playing) | Adjust volume live |
| **Rotate** | Display (DNA, idle) | Rotate helix |
| **Rotate** | Menu | Scroll up/down |
| **Rotate** | Adjust screen | Change value by step |

### Menu Tree

```
Main Menu
├── Volume          → AdjustVolume screen
├── Visualisation   → Per-vis settings sub-menu
│   ├── [DNA]       → Sensitivity, Rotation
│   ├── [Aquarium]  → Sensitivity, Fish speed, Fish count, Fish color, Bg color
│   ├── [Bars]      → Sensitivity, Bar color
│   ├── [RobotFace] → Eye size, Eye spacing, Corner rnd, Eye color, Mood
│   └── [others]    → "No settings"
├── Animation       → Vis type selector
│   ├── DNA
│   ├── Aquarium
│   ├── Bands
│   ├── Clock
│   ├── Rainbow
│   └── Robot Face
├── Brightness      → AdjustBrightness screen
├── Radio station   → AdjustStation screen (cycles through station list)
└── Close           → Return to Display
```

### VisSetting Struct

All adjustable parameters use a generic descriptor:

```cpp
struct VisSetting {
    const char* name;   // Display label
    float*      value;  // Pointer to the global variable
    float       step;   // Increment per encoder detent
    float       min;    // Minimum value
    float       max;    // Maximum value
};
```

This allows the menu system to edit any parameter without knowing its type — the `AdjustVisValue` screen is fully generic.

---

## Audio Pipeline

```
ICY Stream (HTTP) ──▶ AudioGeneratorMP3 ──▶ AudioOutputI2SRms ──▶ I2S DAC
                                                  │
                                                  ├──▶ RMS amplitude queue (FreeRTOS)
                                                  │         └──▶ Visualisations
                                                  └──▶ pushSampleToAnalyzer()
                                                            └──▶ AudioAnalyzer (FFT)
                                                                    └──▶ Bars vis
```

### Key Classes

- **`AudioManager`** — manages radio streaming and TTS playback on core 0. Non-blocking request API (`requestPlay`, `requestStop`, `requestTTS`, `requestChat`, `requestFetchDevice`). Processes requests in `poll()` called from `loop()`.
- **`AudioOutputI2SRms`** — subclass of `AudioOutputI2S` that intercepts every sample to compute RMS amplitude (windowed, 512 samples) and feed the FFT analyzer.
- **`AudioAnalyzer`** — thread-safe FFT processor using `arduinoFFT`. Accepts PCM samples via a spinlock-protected FIFO, computes frequency bands on demand.

### Retry Logic

If `mp3.begin()` fails (e.g. network error), the stream task schedules an automatic retry with exponential backoff: 2s → 4s → 8s, up to 3 attempts. User-initiated play resets the retry counter.

### TTS Playback

TTS audio is downloaded as a complete MP3 into a RAM buffer (up to 60 KB), then played from memory via `AudioFileSourcePROGMEM`. TTS volume is boosted 3× relative to radio volume.

---

## Robo-Buddy TTS/Chat Server

A local Python Flask server (`server/tts_server.py`) that acts as a proxy between the ESP32 and OpenAI APIs.

### Requirements

- Python 3.8+
- `OPENAI_API_KEY` environment variable
- FFmpeg (required by `pydub` for audio processing)

### Setup

```bash
cd server
pip install -r requirements.txt
export OPENAI_API_KEY=sk-...
python tts_server.py
```

The server runs on `0.0.0.0:5123`.

### Endpoints

| Method | Path | Description |
|---|---|---|
| `GET` | `/tts?text=...` | Text-to-speech → pitched-up MP3 |
| `POST` | `/chat` | Chat with Robo-Buddy → JSON `{reply, mood, msg_id}` |
| `GET` | `/chat/esp?message=...` | ESP32-friendly chat → MP3 + `X-Mood` header |
| `GET` | `/device/check` | Lightweight poll: `{pending: true/false}` |
| `GET` | `/device/fetch` | Fetch next queued audio → MP3 + `X-Mood` + `X-Msg-Id` |
| `POST/GET` | `/device/played/<id>` | Confirm playback finished |
| `GET` | `/device/status/<id>` | Web UI polls delivery status |
| `GET` | `/audio/<id>.mp3` | Serve cached chat audio |
| `POST` | `/chat/reset` | Clear conversation history |
| `GET` | `/` | Web chat UI |
| `GET` | `/health` | Health check |

### AI Personality

The server uses GPT-4o-mini with a system prompt defining "Robo-Buddy" — a cute, cheerful robot companion. Responses are kept under 2–3 sentences. Each response starts with a mood tag (`[HAPPY]`, `[ANGRY]`, `[TIRED]`, `[LAUGH]`, `[CONFUSED]`, `[DEFAULT]`) which is parsed and sent to the ESP32 via the `X-Mood` HTTP header.

### Audio Processing

TTS audio from OpenAI is pitch-shifted up by 4 semitones and volume-boosted by +10 dB using `pydub`, giving Robo-Buddy a distinctive high-pitched voice.

### Message Queue Flow

```
Web UI ──POST /chat──▶ Server ──generates TTS──▶ device_messages queue
                                                        │
ESP32 ──GET /device/check──▶ {pending: true}            │
ESP32 ──GET /device/fetch──▶ MP3 audio ◀────────────────┘
ESP32 ──GET /device/played/<id>──▶ status = "played"
Web UI ──GET /device/status/<id>──▶ tracks delivery
```

---

## Configuration Reference

### `platformio.ini`

```ini
[env:esp32dev]
platform = espressif32@6.5.0
board = esp32dev
framework = arduino
upload_speed = 921600
monitor_speed = 115200
upload_port = /dev/cu.usbserial-0001
board_build.filesystem = littlefs
```

**TFT_eSPI configuration** is done entirely via build flags (no need to edit the library's `User_Setup.h`):

| Flag | Value | Purpose |
|---|---|---|
| `USER_SETUP_LOADED` | 1 | Tells TFT_eSPI to use build flags |
| `ST7735_DRIVER` | 1 | ST7735 display driver |
| `TFT_WIDTH` | 128 | Display width |
| `TFT_HEIGHT` | 160 | Display height |
| `ST7735_GREENTAB2` | 1 | GreenTab2 variant offset |
| `TFT_RGB_ORDER` | `TFT_RGB` | Color order |
| `SPI_FREQUENCY` | 8000000 | 8 MHz SPI clock |
| `LOAD_GLCD` | 1 | 8px Adafruit font |
| `LOAD_FONT2` | 1 | 16px font |
| `LOAD_GFXFF` | 1 | FreeFont support |

### Library Dependencies

| Library | Version | Purpose |
|---|---|---|
| `TFT_eSPI` | ^2.5.43 | TFT display driver |
| `Bounce2` | latest | Button debouncing |
| `ESP32Encoder` | ^0.11.7 | Rotary encoder (hardware quadrature) |
| `ESP8266Audio` | ^1.9.7 | MP3 decoding, I2S output, ICY streams |
| `ArduinoJson` | ^7.4.1 | JSON parsing (device poll responses) |
| `arduinoFFT` | ^2.0.4 | Real-time FFT for audio analysis |

### Local Library

- **`lib/RoboEyesTFT/`** — `TFT_RoboEyes` class: double-buffered animated robot eyes with mood expressions (tired, angry, happy), auto-blink, idle movement, curious mode, cyclops mode, laugh/confused animations, and configurable eye geometry/colors. Uses an 8-bit color depth sprite.

### Tuning Constants (`types.cpp`)

| Constant | Value | Purpose |
|---|---|---|
| `kVolStep` | 0.02 | Volume change per encoder detent |
| `kVolMin` | 0.00 | Minimum volume |
| `kVolMax` | 1.00 | Maximum volume |
| `kBrStep` | 4 | Brightness change per detent |
| `kDetent` | 4 | Raw encoder counts per logical detent |

### FFT Configuration (`main.cpp`)

| Constant | Value | Purpose |
|---|---|---|
| `FFT_SAMPLES` | 128 | FFT window size |
| `FFT_SAMPLING_FREQ` | 4000 Hz | Effective sample rate for FFT |
| `kTestVisBuffer` | 32 | Max visualisation bands |
| `kVisBuffer` | 32 | FreeRTOS amplitude queue depth |

---

## NVS Persistent Settings

All settings are stored in the `"radio"` NVS namespace. Writes are debounced (500 ms delay after last change).

| NVS Key | Type | Default | Description |
|---|---|---|---|
| `volume` | float | 0.25 | Playback volume (0.0–1.0) |
| `bright` | int | 255 | Backlight brightness (0–255) |
| `station` | int | 0 | Selected radio station index |
| `viskind` | uint8 | 0 (DNA) | Active visualisation |
| `visgain` | float | 1.0 | Visualisation gain multiplier |
| `sens` | float | 1.0 | Audio sensitivity |
| `fishspd` | float | 0.5 | Aquarium fish speed |
| `fishcount` | float | 8.0 | Number of fish |
| `fishhue` | float | 120.0 | Fish body color hue |
| `bghue` | float | 0.0 | Aquarium background hue |
| `helixrot` | float | 0.0 | DNA helix rotation |
| `barshue` | float | 200.0 | Bars color hue |
| `numbands` | int | 16 | Number of FFT bands |
| `robosz` | float | 28.0 | Robot eye size |
| `robospc` | float | 8.0 | Robot eye spacing |
| `robornd` | float | 6.0 | Robot eye corner radius |
| `robomood` | float | 3.0 | Robot mood (0–3) |
| `robohue` | float | 180.0 | Robot eye color hue |

---

## Build & Flash

### Prerequisites

- [PlatformIO](https://platformio.org/) (CLI or IDE plugin)
- USB cable connected to ESP32

### Build & Upload

```bash
# Build only
pio run

# Build and upload
pio run --target upload

# Monitor serial output
pio device monitor
```

### Upload Port

Default: `/dev/cu.usbserial-0001` — change in `platformio.ini` if your device enumerates differently.

### Running the TTS Server

```bash
cd server
pip install -r requirements.txt
export OPENAI_API_KEY=sk-your-key-here
python tts_server.py
```

> Update `kTtsServerHost` and `kTtsServerPort` in `main.cpp` to match your server's LAN IP.

---

## Adding a New Visualisation

1. Create `src/animations/myvis.h` and `src/animations/myvis.cpp`
2. Implement a class with at minimum:
   - Constructor taking `TFT_eSPI*`, width, height
   - `void run()` method called every frame (~30 fps)
3. Add a new value to `VisKind` enum in `src/types.h`
4. In `main.cpp`:
   - `#include` the new header
   - Add a `std::unique_ptr<MyVis>` instance
   - Handle the new kind in `loadVis()`, `freeVis()`, and `drawScreen()`
   - Optionally define a `VisSetting[]` array for adjustable parameters
5. In `MenuManager.cpp`:
   - Add a `_visSettingsMyVis` menu (or use `_visSettingsNone`)
   - Add an entry in `_visTypeMenu`
   - Wire it into the `Visualisation` sub-menu switch

---

## Adding a New Radio Station

Edit `src/types.cpp`:

```cpp
const char* kStationNames[] = {
    "PsyRadio Chill",
    "PsyRadio Progressive",
    "NPO Radio 1",
    "My New Station"          // ← add here
};

const char* kStationURLs[] = {
    "http://65.109.32.21:8020/stream",
    "http://65.109.32.21:8010/stream",
    "http://icecast.omroep.nl/radio1-bb-mp3",
    "http://example.com/stream"  // ← add here
};
```

`kStationCount` is computed automatically. The new station will appear in the station selector immediately.

---

## Contributing

Feel free to submit issues and pull requests.

## License

[Add license if any]