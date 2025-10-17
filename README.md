# ESP32 Web Radio

This project implements a web radio on an ESP32 microcontroller using PlatformIO. It features audio streaming, real-time audio analysis with FFT, and various LED matrix animations synchronized to the music.

## Features

- Web radio streaming
- Audio output with FFT analysis
- Multiple LED animations: Aquarium, Bars, Bubble, Clock, DNA, Fish School, Fish
- Menu system for configuration
- AudioManager for handling audio playback

## Requirements

- ESP32 development board
- PlatformIO IDE or CLI
- Internet connection for streaming

## Setup

1. Install PlatformIO: Follow the instructions at [platformio.org](https://platformio.org/)

2. Clone or download this repository.

3. Open the project in PlatformIO.

4. Build and upload to your ESP32:
   ```
   platformio run --target upload
   ```

## Usage

- Power on the ESP32.
- Connect to the WiFi network configured in the code.
- Access the web interface (if implemented) or use the menu to select stations and animations.

## Project Structure

- `src/`: Source code
  - `main.cpp`: Main entry point
  - `AudioManager.cpp/h`: Audio management
  - `audio_analyzer.cpp/h`: FFT analysis
  - `MenuManager.cpp/h`: Menu system
  - `animations/`: Various LED animations
- `platformio.ini`: PlatformIO configuration
- `data/`: Sound files

## Contributing

Feel free to submit issues and pull requests.

## License

[Add license if any]