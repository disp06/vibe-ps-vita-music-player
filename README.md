# Vibe — music player for PS Vita

## Vibe 1.57

[Install the latest VPK](https://github.com/disp06/vibe-ps-vita-music-player/releases/latest/download/vibe.vpk) · [Full changelog and audio specifications](CHANGELOG.md)

Download six additional skins and the Geiss screensaver from **Settings → Extensions Store → Update repo → Add/Del extensions**. Installed packages work offline. See [Extensions Store](EXTENSIONS.md) for details.

This build plays local files and playlists. Users who need Internet radio or WinAmp can still download [1.2.0](https://github.com/disp06/vibe-ps-vita-music-player/releases/tag/v.1.2.0).

### Sleep timer
- Choose a local clock time, a custom duration, 15, 30, 45, 60, 90 or 120 minutes, or the end of the current folder. Automatic folder completion follows playback order and overrides repeat. Manual Stop cancels folder sleep.
- When the timer ends, Vibe stops playback and requests system suspend. Choose **Sleep test (15 sec)** to try it. **Last sleep check** reports whether Vibe received a system resume event.
- Vibe retries once in the foreground after eight seconds without confirmation or after 20 seconds without input following a resume. Press a button or touch the screen to cancel the retry. A deliberate wake without detectable input can look like an unattended wake.

### Full-screen visualizations
- Classic LED, Aurora, Prism Bloom, Starflight, Liquid Orbit and Neon Tide use live audio, a 512-point FFT and procedural graphics.
- Double-press Back (normally Circle) within 400 ms. Change the shortcut under **Settings → Screensaver**. Automatic start defaults to Off and supports delays from five seconds to ten minutes during playback.
- Use Left/Right or tap an edge to switch scenes. Back or a center tap exits. Double-press Triangle within 400 ms to open Playlists.

### Screen-off playback

Use SELECT or the timer. With screen-off controls enabled, L/R skip tracks without lighting the screen. Wake with an unbound key or touch to see the current track. Press START or tap the bottom prompt to unlock. With controls disabled, wake returns directly to your previous page. PS and power handling depends on system focus.

### Hidden menus

- **TPS-L2** — Hold L + R + SELECT together in Settings for three seconds. Repeat to exit. Switch tape hiss off under Sound → DSP.
- **Engineering Mode** — Tap the Vibe 01.57 version in Settings → About ten times to see hardware and playback readings or toggle Analog Warmth.
- **Xeno** — Tap the eye to cycle six visualizations.

A lightweight native homebrew music player for the PlayStation Vita (tuned for the
PCH-1000 OLED), with animated skins, portrait and landscape layouts,
background playback and an aggressive battery policy.

![portrait](docs/hero_portrait.png)
![landscape](docs/hero_landscape.png)

*(Renders from the desktop preview tool — same drawing code as the Vita build.)*

## Features

- **Formats:** MP3 (mpg123), OGG Vorbis, FLAC (up to 24-bit / 192 kHz — hi-res is
  decimated to ≤48 kHz), WAV (8/16/24/32-bit PCM, 32-bit float). Tags (ID3v1/v2,
  Vorbis comments, RIFF INFO) incl. Cyrillic; embedded cover art (ID3 APIC, FLAC
  PICTURE) or `cover.jpg` / `folder.jpg` in the folder.
- **File browser** over `ux0:` and `uma0:` (plus `imc0:` / `xmc0:` / `ur0:` when present),
  natural sort (track 2 before track 10). Selecting a file queues its folder.
- **Controls:** play, pause, stop, next, previous, seek/scrub, shuffle,
  repeat off / track / all.
- **Gapless playback** (Settings → sound, on by default): the next file opens while the
  tail of the current track is still playing and auto-advance skips the fade-in, so the
  tracks join without a pause.
- **Button mapping** (Settings → controls): bind any of the player actions - next/previous,
  play/pause, stop, seek ±10 s, repeat, shuffle, screen off, open settings, player/files,
  always-on - to any button: pick a row, press the button you want; the last row resets
  everything.
- **Screen-off keys** (Settings → controls): switch tracks with the display off (R next,
  L previous by default, both remappable), with optional double-press mode (450 ms) so pocket
  bumps don't skip tracks. The bound keys don't wake the screen.
- **Background audio:** keeps playing when you press PS (LiveArea) or the power
  button.
- **Screen off timer:** 5 / 10 / 15 s of inactivity (or never) while playing; an unbound
  button or a touch wakes the display.
- **Always On:** on-screen bulb button or □; holds the OLED awake. Optional
  burn-in protection slowly shifts the whole UI by a few pixels.
- **Orientation:** landscape, portrait (console turned left, buttons up) or portrait
  flipped. D-pad and touch are remapped so "up" is always up on screen.
- **Playlists** tab: create, rename and delete your own playlists; add tracks straight from
  the file browser (tap a track while in "add" mode), reorder them, remove them, or play a
  list from any position. Cue-sheet tracks are added as `album.cue#n` entries. Lists live in
  `ux0:data/Vibe/playlists.txt`.
- **CUE sheets & local .m3u:** a folder's `.cue` files expand into virtual tracks (flac+cue
  rips play track by track, with titles from the sheet); opening a local `.m3u`/`.m3u8` file
  in the browser queues its contents (relative paths supported).
- **Equalizer** (Settings → Sound → Equalizer): 10 bands (31 Hz – 16 kHz, ±12 dB), 10 built-in presets
  (Flat, Pop, Rock, Jazz, Classical, Dance, Hip-Hop, Acoustic, Bass Booster, Vocal Booster)
  and 2 user presets you save yourself.
- **Audio enhancer** (Settings → Sound → Audio enhancer): bass boost, stereo width, clarity (high shelf)
  and output gain with a soft limiter.
- **Headphone crossfeed** (Settings → Sound → DSP) mixes 16% of the opposite channel through a 250 µs delay and 700 Hz low-pass filter.
- **Settings in three groups:** screen (style, theme, accent, orientation, screen-off
  timer, always-on, burn-in shift, frame rate, language), sound (equalizer, enhancer,
  gapless, DSP) and controls (button mapping, screen-off keys) - O (back) climbs out of a
  sub list one level at a time.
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
  - **Minimal** — clean layout with mini spectrum.
  - **Xeno** — animated eye and five additional audio visualizations.

## Buttons

| Button | Action |
|---|---|
| L / R | previous / next track (remappable; the screen-off keys are separate and also remappable) |
| ✕ (enter) | play/pause · open folder or play file · change setting |
| ○ (back) | up a folder / back |
| △ | switch Now playing ↔ Library |
| □ | Always On toggle (on the Playlists tab: item menu) |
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
  166 MHz CPU / 41 MHz GPU in the default dark state. The optional power profile selects 222 MHz CPU / 83 MHz GPU after five seconds.
- 30 fps when nothing is moving (60 fps during touch, scrolling and transitions;
  optional permanent 60 fps in settings).
- Portrait rotation and burn-in shift are folded into the GPU projection matrix,
  so they cost nothing.
- VPK ≈ 2.1 MB; fonts are subset (Latin/Cyrillic, GB2312 Chinese, Devanagari, Arabic),
  no bitmap assets besides LiveArea.

## Building

The 1.57 build uses hard-float VitaSDK and Python 3. See [build and extension notes](EXTENSIONS.md). On older SDKs without `_vshSblAimgrGetPscode`, builds from main show `--` for the optional revision field. The model family still comes from `sceKernelGetModel`.

```sh
export VITASDK=/usr/local/vitasdk   # VitaSDK 2026.08 channel
vdpm install libvita2d mpg123 libvorbis libogg flac libpng zlib libjpeg-turbo bzip2 curl-mbedtls mbedtls zstd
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
| `src/playlists.c` | playlist storage, page rows and menus |
| `src/kbd.c` | on-screen keyboard (English, digits, symbols) |
| `src/cue.c` | CUE sheet parser, `album.cue#n` queue entries |
| `src/skin_*.c` | skin renderers |

## How it was made

Vibe was originally written with AI assistance (Claude, by Anthropic) from a design brief and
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
