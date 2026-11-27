# Nelva

> A lightweight, enterprise-grade digital audio workstation for Linux.

![version](https://img.shields.io/badge/version-0.0.1-blue)
![license](https://img.shields.io/badge/license-MIT-green)
![platform](https://img.shields.io/badge/platform-Linux-lightgrey)

Nelva is a minimal DAW written in C11, built directly on OS primitives
(ALSA for audio, X11 for UI) with **no third-party runtime libraries**.
It is designed for low latency, deterministic behavior, and clean,
maintainable code.

## Status

**0.0.1 — skeleton**. See [CHANGELOG.md](CHANGELOG.md) for scope.

## Features (0.0.1)

- ALSA stereo playback @ 48 kHz, 256-frame buffer
- WAV loader (16/24/32-bit PCM, mono/stereo)
- Transport (play/stop/BPM)
- Single test synth voice (sine)
- Master gain + peak meter
- X11 window with transport controls
- JSON project save/load
- Unit tests + AddressSanitizer support

Deferred to later releases: multi-track mixer, MIDI I/O, plugin hosting,
piano roll, automation.

## Installation

### From source (any distro)

```sh
git clone https://github.com/Cynthefer/Nelva.git
cd Nelva
./install.sh                    # systemwide to /usr
```