# Vibe — music player for PS Vita

A lightweight native homebrew music player for the PlayStation Vita (tuned for the
PCH-1000 OLED), with four animated skins, portrait and landscape layouts,
background playback and an aggressive battery policy.

![portrait](docs/hero_portrait.png)
![landscape](docs/hero_landscape.png)

*(Renders from the desktop preview tool — same drawing code as the Vita build.)*

## Features

- **Formats:** MP3 (mpg123), OGG Vorbis, FLAC (up to 24-bit / 192 kHz — hi-res is
  decimated to ≤48 kHz), WAV (8/16/24/32-bit PCM, 32-bit float). Tags (ID3v1/v2,
  Vorbis comments, RIFF INFO) incl. Cyrillic; embedded cover art (ID3 APIC, FLAC
  PICTURE, OGG METADATA_BLOCK_PICTURE) or `cover.jpg` / `folder.jpg` in the folder.
- **File browser** over `ux0:` and `uma0:` (plus `imc0:` / `xmc0:` / `ur0:` when present),
  natural sort (track 2 before track 10). Selecting a file queues its folder.
- **Controls:** play, pause, stop, next, previous, seek/scrub, shuffle,
  repeat off / track / all.
- **Background audio:** keeps playing when you press PS (LiveArea) or the power
  button. L/R still skip tracks while the screen is off.
- **Screen off timer:** 5 / 10 / 15 s of inactivity (or never) while playing; any
  button or a touch wakes the display.
- **Always On:** on-screen bulb button or □; holds the OLED awake. Optional
  burn-in protection slowly shifts the whole UI by a few pixels.
- **Orientation:** landscape, portrait (console turned left, buttons up) or portrait
  flipped. D-pad and touch are remapped so "up" is always up on screen.
- **Internet radio** tab: add, rename, re-address and delete stations; group them in folders;
  paste an `.m3u` playlist URL and it becomes a folder with all its stations. MP3, AAC and OGG streams over
  HTTP/HTTPS, with live song titles from ICY metadata. Playing a station queues its folder, so
  L/R switch between stations. Stations live in `ux0:data/Vibe/radio.txt`.
- **Equalizer** (Settings → equalizer): 10 bands (31 Hz – 16 kHz, ±12 dB), 10 built-in presets
  (Flat, Pop, Rock, Jazz, Classical, Dance, Hip-Hop, Acoustic, Bass Booster, Vocal Booster)
  and 2 user presets you save yourself.
- **Audio enhancer** (Settings → audio enhancer): bass boost, stereo width, clarity (high shelf)
  and output gain, with a soft limiter so boosted peaks don't clip. A smaller set than
  JamesDSP: no convolver, reverb or crossfeed.
- **Settings scroll:** drag or use the d-pad, with a scroll bar.
- **Themes:** true-black dark (#000000) and light, 6 accent colours.
- **Languages:** English (default), Русский, Українська, 简体中文, Español, Português,
  हिन्दी, العربية, Français. Pick one in Settings → language; it is saved to
  `ux0:data/Vibe/config.txt` (`lang=0..8`). Arabic joins its letters and runs right-to-left;
  Hindi vowel signs are placed before their consonant (no conjunct ligatures yet).
  Chinese covers the 3 755 common GB2312 characters.
- **Skins:**
  - **Windows Phone Metro** — panorama "music" hub with parallax gradient header,
    pivots, circle buttons, app bar, Zune-style giant drifting artist name,
    turnstile list entry, continuum title slides, WP toasts.
  - **Retro-Futurism** — thin-line HUD: spinning tape reels whose packs follow the
    playback position, oscilloscope, 24-band spectrum with peak hold, stereo level
    meters, radar sweep, segmented seek bar, scan-line page wipe.
  - **Minimal** — clean default layout with mini spectrum.
  - **WinAmp classic** — bevelled grey desktop-player windows with a dark LCD for
    time and track title, green spectrum bars, an equalizer window with the ten
    bands and a green-on-black playlist window, plus a classic spectrum analyser
    (LED bars in yellow over a green floor with falling peak caps and a log
    frequency axis). Drawn with the app's own fonts and
    vector icons — close to the look, not a pixel copy.
- **Power saving** (Settings → power saving, off by default): while playing with the
  screen off, clocks drop 5 s later to 222/83 MHz, and audio-only playback can go as
  low as 166 MHz CPU / 41 MHz GPU.
- **Listening statistics** (local only): play count and listening time per track,
  saved to `ux0:data/Vibe/stats.txt` and shown in Settings → listening stats.

## Buttons

| Button | Action |
|---|---|
| L / R | previous / next track (works with the screen off too) |
| ✕ (enter) | play/pause · open folder or play file · change setting |
| ○ (back) | up a folder / back |
| △ | switch Now playing ↔ Library |
| □ | Always On toggle (on the Radio tab: station menu) |
| START | Settings |
| SELECT | screen off now |
| D-pad (Now playing) | ←/→ seek 10 s · ↑ repeat mode · ↓ shuffle |
| D-pad (lists) | move · ←/→ page |

Touch: tap anything, drag the seek bar, flick lists, swipe left/right to change page.
Enter/back follow the console's ✕/○ setting.

## Install

Grab `vibe.vpk` from [Releases](https://github.com/disp06/vibe-ps-vita-music-player/releases/latest), copy it to the Vita and install it with VitaShell (HENkaku/Enso).
Put music anywhere on `ux0:` or `uma0:` — `ux0:music` opens first.
Settings live in `ux0:data/Vibe/config.txt`.

## Battery & performance

- Decode thread feeds a ~1.3 s ring buffer; a separate output thread drains it to a
  BGM audio port, so SD2Vita read stalls don't reach the speaker.
- Clocks: 333 MHz while animating/interacting, 222 MHz when the UI is static,
  **166 MHz CPU / 41 MHz GPU with the screen off or in the background** (no rendering at all).
- 30 fps when nothing is moving (60 fps during touch, scrolling and transitions;
  optional permanent 60 fps in settings).
- Portrait rotation and burn-in shift are folded into the GPU projection matrix,
  so they cost nothing.
- VPK ≈ 2.1 MB; fonts are subset (Latin/Cyrillic, GB2312 Chinese, Devanagari, Arabic),
  no bitmap assets besides LiveArea.

## Building

```sh
export VITASDK=/usr/local/vitasdk   # VitaSDK 2026.08 channel
vdpm install libvita2d mpg123 libvorbis libogg flac libpng zlib freetype libjpeg-turbo
mkdir build && cd build && cmake .. && make   # -> vibe.vpk
```

Desktop preview (renders every skin/page/orientation to PNG, needs cairo + freetype):

```sh
make -C tools/preview && tools/preview/vibe_preview docs/previews
```

## Source layout

| File | Role |
|---|---|
| `src/main_vita.c` | loop, input mapping/rotation, screen-off & clock policy |
| `src/player.c` | decode + output threads, queue, shuffle/repeat, seek |
| `src/dec_*.c` | MP3 / OGG / FLAC / WAV decoders + tag & cover parsing |
| `src/sys_vita.c` | background run, BGM port, power ticks, display, clocks |
| `src/gfx_vita.c` / `gfx_host.c` | vita2d backend (rotation via projection) / Cairo preview backend |
| `src/font.c` | FreeType glyph atlas with script fallback (Regular → CJK / Devanagari / Arabic) |
| `src/shape.c` | Arabic joining + lam-alef, Devanagari vowel-sign order, RTL run order |
| `src/i18n.c` | UI strings for the nine languages |
| `src/app.c`, `ui.c` | pages, touch/buttons, settings, FFT visualiser, icons |
| `src/dsp.c` | equalizer, presets, audio enhancer, soft limiter |
| `src/radio.c` | station list, folders, `.m3u` import |
| `src/kbd.c` | on-screen keyboard for names and URLs |
| `src/net_vita.c`, `net_host.c` | sceNet / sceHttp (Vita) and the no-network preview stub |
| `src/dec_stream.c` | internet radio: HTTP stream into mpg123 (feed mode) |
| `src/display_state.c` | screen state machine: active → dimming → off → waking |
| `src/stats.c` | per-track play count and listening time |
| `src/skin_*.c` | the four skins |

## How it was made

Vibe was written end-to-end by an AI (Claude, by Anthropic) from a design brief and
reference screenshots, then tested on hardware by the project owner. It is listed
with the AI flag in NeoVitaDB.

## Credits & licences

- Background-playback recipe (SFO `ATTRIBUTE=0x88008`, BGM port, shell close
  event) follows [ABSvita](https://github.com/DarthTigerson/ABSvita) by DarthTigerson (MIT).
- [libvita2d](https://github.com/xerpi/libvita2d), mpg123 (LGPL-2.1), libvorbis/libogg
  (BSD), libFLAC (BSD), FreeType (FTL), libjpeg-turbo, libpng, zlib.
- Fonts: Open Sans and Share Tech Mono, SIL Open Font License (`assets/fonts/OFL-*.txt`).
  Noto Sans SC, Noto Sans Devanagari and Noto Sans Arabic subsets, also OFL (`assets/fonts/OFL-NotoSans.txt`).
- Not affiliated with Microsoft or Sony; the Metro skin is an homage to the WP7/8 design language.
