# TODO / Ideas

## Robot Companion for Obsidian

- [ ] Display info about the currently opened note
- [ ] Reminders configured in a note file
- [ ] Behaviour controlled via note file

## Audio Visualisation

- [ ] Real-time visualisation from audio streamed from PC (e.g. capture PC audio output, stream to board, render FFT/bars on display)

## Sound Library

- [ ] Curate a consistent sound library for the robot (UI feedback sounds, alerts, expressions, etc.) to give it a cohesive personality

## Microphone

- [ ] Add a microphone for voice input (voice commands, ambient sound reactivity, etc.)

## Refactor

- [ ] Audit module structure for consistency (all modules should follow the same patterns, reusable base classes, uniform init/update/teardown lifecycle, etc.)
- [ ] Rearrange menus — UX will likely change drastically once AI layer is in place

## AI / Decisional Layer

- [ ] Add an AI/decisional layer that can control everything autonomously
- [ ] All features as pluggable modules the AI can orchestrate (radio, animations, display, sound, etc.)
- [ ] Robot should be able to make its own decisions about what to display, play, and how to behave
- [ ] Some events are forced/external and override AI decisions (e.g. audio incoming from PC triggers visualisation regardless of current AI state)
- [ ] Some events will be collected/queued for the AI to process and decide how to react (not all inputs require immediate action)

## Internal Memory

- [ ] Robot should remember things (user preferences, past interactions, context)
- [ ] Interface with a physical/persistent memory system, potentially via server-side storage
- [ ] AI should be able to learn from user interactions and adapt its behaviour over time

## Server / Software Companion

- [ ] Offload heavy computation to a PC-side software or server companion (AI inference, audio processing, memory storage, etc.)
- [ ] ESP32 stays lightweight — handles display, input, and real-time feedback; server handles the brain
- [ ] WebSocket-based communication between ESP32 and server (replace HTTP polling, enable bidirectional push: PC→Robot events, Robot→PC status)

## WiFi

- [ ] Runtime WiFi configuration (currently hardcoded credentials) — e.g. captive portal, NVS-stored creds, or serial config

## macOS Integration

- [ ] Extend Python server as macOS bridge (active app, media now-playing, notifications, screen state)
- [ ] macOS audio capture via ScreenCaptureKit (native API, macOS 13+) → FFT → stream visualisation data to ESP32 (no virtual audio devices)
- [ ] Obsidian plugin or vault file watcher for note metadata / reminders

## Spotify / Media Integration

- [ ] Spotify Web API via Python server (OAuth2 handled server-side, ESP32 just receives data)
- [ ] Fetch audio features (energy, valence, tempo, danceability) to drive robot mood/animation
- [ ] Now-playing metadata (track, artist, album art) displayed or reacted to by robot
- [ ] Fallback: macOS Now Playing API (no API key, works with any audio source)
