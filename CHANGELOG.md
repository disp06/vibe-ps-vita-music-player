# Changelog

## Vibe 1.57 · 23 December 2026

Install **vibe.vpk** with VitaShell. Title ID `VIBE00001`, package version `01.57`. This is the build tested on a physical PS Vita.

- Open Settings → Extensions Store → Update repo, then Add/Del extensions to install, update or remove downloads.
- Six optional skins are available from the [extensions repository](https://github.com/disp06/vibe_extensions) — Nostalgia, RoadTrip, Oldschool, GameSkin, Quartz and LCD Green.
- Geiss adds an optional waveform and bass-reactive screensaver.
- Playback and installed extensions work offline. Wi-Fi is only needed to refresh the catalog and download packages. Vibe verifies each download against the catalog SHA-256.
- Fixed startup crashes and missing text. The new renderer draws the original typefaces as vector shapes and keeps all nine language choices. Settings labels now start with capitals where applicable.

SHA-256 for `vibe.vpk` is `92354d5a4a8610967d629496ec3c56c65995a0a08b0ab374f15d8f43f3902e32`.

## Vibe 1.47 · 19 December 2026

Install **vibe.vpk** with VitaShell. Title ID `VIBE00001`, package version `01.47`. This includes the 1.46 visualization and timer changes.

### Sleep timer
- Choose a local clock time, a custom duration, 15, 30, 45, 60, 90 or 120 minutes, or the end of the current folder. Automatic folder completion follows playback order and overrides repeat. Manual Stop cancels folder sleep.
- When the timer ends, Vibe stops playback and requests system suspend. Choose **Sleep test (15 sec)** to try it. **Last sleep check** reports whether Vibe received a system resume event.
- Vibe retries once in the foreground after eight seconds without confirmation or after 20 seconds without input following a resume. Press a button or touch the screen to cancel the retry. A deliberate wake without detectable input can look like an unattended wake.

### Full-screen visualizations
- Classic LED, Aurora, Prism Bloom, Starflight, Liquid Orbit and Neon Tide use live audio, a 512-point FFT and procedural graphics.
- Double-press Back (normally Circle) within 400 ms. Change the shortcut under **Settings → Screensaver**. Automatic start defaults to Off and supports delays from five seconds to ten minutes during playback.
- Use Left/Right or tap an edge to switch scenes. Back or a center tap exits. Double-press Triangle within 400 ms to open Playlists.

### Settings and shortcuts
- About is now the last Settings entry. Tap the version ten times for Engineering Mode. Hold L + R + SELECT in Settings for three seconds for TPS-L2 mode.
- With screen-off controls enabled, mapped skips leave the display dark. Wake to see the track lock screen. With controls disabled, wake returns directly to your previous page.

**vibe.vpk** · 2,168,649 bytes · SHA-256 `41b6935ac63ce95b681c56ece6cd109462ee99a01ebac4689a59091df7c050fa`

## Vibe 1.45 · 12 December 2026

**Install `vibe.vpk` with VitaShell.** This release keeps title ID `VIBE00001` and uses Vita package version `01.45`. Music stays on your storage. Vibe starts in `ux0:music` and also browses `uma0:`.

**Upgrading from 1.2.0:** This is the local music player build. Playlists replace Radio. HTTP, HLS, MPEG-TS, AAC streaming, the FAAD2 dependency and the WinAmp skin are removed. A saved WinAmp selection opens Retro. Keep the [earlier radio build](https://github.com/disp06/vibe-ps-vita-music-player/releases/tag/v.1.2.0) if you depend on streaming.

### Skipping tracks with the display off

Open **Settings → Controls → Screen-off controls**. Use **SELECT** or the playback timer to blank the display while Vibe is in the foreground.

| Setting | While the display is dark | When you wake Vibe |
| --- | --- | --- |
| Enabled, single press | R advances. L goes directly to the previous track, even after three seconds of playback. Neither key wakes the display. | The lock screen shows the **currently playing track** after any skips, with artist, elapsed time, duration and progress. |
| Enabled, double press | Press, release and press the same mapped key again within 450 ms. The first tap only arms the action. Both taps leave the display dark. | The same track lock appears. Press **START** or tap the bottom prompt to unlock. |
| Disabled | Screen-off bindings are inactive. Vibe requests system display-off. | **New in 1.45:** Vibe returns directly to your previous page without showing the track lock or requiring START. |

An unbound key or touch wakes Vibe. The wake input is consumed so it does not also activate a control. PS and power events can show the lock when Vibe receives them or regains focus. The system UI takes priority. This playback lock has no passcode. While locked, the mapped skip keys still work and the track information updates.

Screen-off bindings are independent of normal controls. Assigning the other direction’s key swaps the bindings. With controls enabled, Vibe draws a black frame, polls the pad at roughly 10 ms intervals and requests zero brightness only when it can read the level to restore. The LCD backlight may remain on if brightness control is unavailable. System standby or LiveArea can interrupt input.

### Hidden menus and controls

- **Walkman TPS-L2 (1979)** — In Settings, hold **L + R + SELECT together for three seconds**. Repeat to return to the previous skin. The blue-and-silver deck winds tape between two reels. Their speed changes with elapsed time and spool radius. Play, pause and stop use synthesized two-part mechanical clicks. Turn off the optional tape noise under **Settings → Sound → DSP → TPS-L2 tape hiss**.
- **Wolfson DAC Engineering Mode** — In the main Settings list, tap the **Vibe 01.45** version on the About row **10 times**, with no more than two seconds between taps. Tap **Analog Warmth** or press confirm to toggle it. Use Back to exit. The name describes the panel. Vibe neither identifies the installed DAC chip nor writes hardware audio registers.
- **Xeno visualizers** — Choose **Settings → Screen → Style → Xeno**. Tap the eye or the active visualization to cycle through Iris, Pulse, Fold, Quasar, Tunnel and Lattice. Vibe remembers the selection.

### Hi-Fi playback and DSP

The decoder produces signed 16-bit PCM. The DSP runs in floating point on the decode thread, in this order.

1. **Equalizer.** Ten peaking biquads at 31, 62, 125, 250, 500 Hz and 1, 2, 4, 8, 16 kHz. Each band has ±12 dB adjustment and Q = 1. Flat bands and centers above 45% of the processing rate are skipped. Ten factory presets and two user slots are available.
2. **Enhancer.** A 100 Hz low shelf adds up to 12 dB of bass. A 7 kHz high shelf adds up to 8 dB of clarity where the sample rate permits. Mid/side width ranges from 0% (mono) through 100% (original width) to 200%. Output gain ranges from −12 to +6 dB.
3. **Headphone crossfeed.** Enable it under **Settings → Sound → DSP**. Each ear receives 84% direct signal and 16% delayed, low-pass-filtered signal from the opposite channel. The delay rounds 250 µs to 11 frames at 44.1 kHz or 12 at 48 kHz. A one-pole 700 Hz filter rolls off the opposite channel’s treble. The stereo delay uses 512 bytes of sample storage. This is a custom software implementation.
4. **Analog Warmth.** The asymmetric saturator combines soft compression with an even component that produces a second harmonic. For normalized input x, the compression curve is `x / sqrt(1 + 0.20x²)`. The added term is `0.095x² / (1 + x²)`. An 8 Hz per-channel tracker subtracts the slowly varying offset from that added term, preserving the original bass path.
5. **Output.** When DSP is active, a soft knee above 0.9 full scale bends peaks toward the 16-bit limit using tanh. With all processing disabled, the DSP stage bypasses the samples. Tape hiss and clicks are mixed separately on the output thread after the playback fade. For clean playback, leave TPS-L2 mode and disable the optional effects.

**Input and output limits.** MP3 uses mpg123, Ogg Vorbis uses libvorbisfile and FLAC uses libFLAC. WAV supports 8/16/24/32-bit PCM and 32-bit float. High-resolution files including 24-bit/192 kHz FLAC can be decoded. Output is stereo 16-bit PCM. Above 48 kHz, Vibe averages groups of samples and reduces the rate by powers of two. For example, 88.2 kHz becomes 44.1 kHz and 192 kHz becomes 48 kHz. High-resolution input does not imply bit-perfect high-resolution output.

**Buffering and transitions.** A 65,536-frame stereo ring holds about 1.37 seconds at 48 kHz. A separate output thread submits 2,048-frame blocks to the Vita BGM port and reopens it after an output failure. Pause and resume use 80 ms ramps. Gapless playback is enabled by default. Automatic advance queues the next song behind the previous tail and skips the normal fade-in. Matching sample rates are preferable because a rate change can require port reconfiguration.

### Engineering readouts

- Model family comes from `sceKernelGetModel`. The revision field is the hexadecimal product sub-code from the platform PS code. Battery temperature is displayed in °C.
- CPU load uses changes in active-core idle clocks. RAM tracks Vibe’s allocated heap against its 64 MiB budget. The graphs sample about four times per second and hold 72 points, roughly 18 seconds.
- Bitrate follows the PCM that reaches playback through rate tags stored alongside the ring. MP3 uses frame information, Vorbis uses instantaneous bitrate, FLAC estimates bytes per decoded block and WAV uses the PCM format. Missing readings can show dashes.

### Library, interface and reliability

- Create, rename, delete and reorder playlists. Use **Square** for item actions. Open local M3U/M3U8 files with relative paths and browse CUE albums as individual tracks with titles, performers, seeking and playlist support.
- Screen, Sound and Controls group the settings. Remap 12 actions, restore defaults, choose landscape or either portrait orientation, and use the 5, 10 or 15 second display timer or disable it. Always On supports pixel shifting.
- Metro, Retro, Minimal and Xeno share the player controls. Retro alternates cassette sides and winding direction. Metro restores the correct Settings and Playlists titles. Xeno uses a 512-point FFT, 24 logarithmic bands and waveform samples for its visualizations.
- Fixed a crash when adding a single file to a playlist, muted playback after a pause during track advance, inaccessible mapping menus and the L/R shortcut that bypassed double-press settings. The screen-off path skips visualizer and cover texture work.
- Settings, playlists and listening statistics are local to `ux0:data/Vibe/` in `config.txt`, `playlists.txt` and `stats.txt`. The new DSP and visualization settings persist.

### Build history since the previous public release

| Vita build | Main changes |
| --- | --- |
| 01.40–01.41 | Local playlists and CUE support, settings reorganization, remapping, gapless transitions and playback fixes |
| 01.42 | Retro reel direction, Metro page titles and controller sampling changes |
| 01.43 | Crossfeed, TPS-L2, Xeno, direct previous-track selection while dark and double-press routing |
| 01.44 | Foreground display blanking, playback lock, engineering panel, Analog Warmth, bitrate metering and five additional Xeno views |
| 01.45 | Wake directly to the previous page when screen-off controls are disabled |

### Verification

The VitaSDK build and archive checks passed. Desktop tests covered both wake settings, remapping, double presses, hidden shortcuts, the visualizer cycle, crossfeed delay and the warmth effect’s second harmonic and DC offset. Hardware-dependent brightness restoration, PS/power event delivery, sensor readings and audio performance still need on-device verification.

**vibe.vpk** · 2,159,919 bytes · SHA-256 `cc0a540a0bfbe80cba80954a106b11f308088dcd0294ddc99474abfc304f40b5`


## Development after 1.2.0

[Commit 66fb5cf](https://github.com/disp06/vibe-ps-vita-music-player/commit/66fb5cfacfdc6e6813a01df8b620018716afcccd) added an HTTP radio parser, Ogg streams, desktop stream tests and a WinAmp spectrum analyzer. The local playback build retires these features.

## 1.2.0 — 10 December 2026

### Added
- **WinAmp skin** (`src/skin_winamp.c`): bevelled grey desktop-player windows with a dark LCD for time and track title, green spectrum bars, an equalizer window with the ten bands and a green-on-black playlist window. Drawn with the app's own fonts and vector icons, so it is close to the look, not a pixel copy. Selected in Settings → skin.
- **Internet radio tab** (issue #3). Add a station by typing its name and URL, change the URL or name, rename or delete stations, and group them in folders. Pasting an `.m3u` playlist URL creates a folder with every station in the playlist. MP3 streams over HTTP/HTTPS, with ICY song titles shown while playing. Playing a station queues its folder, so L/R move between stations. Stations are saved in `ux0:data/Vibe/radio.txt`. Press □ on a station or folder for its menu.
- **On-screen keyboard** for station names and URLs (d-pad, ✕ or touch).
- **Equalizer** in Settings: 10 bands (31 Hz to 16 kHz, ±12 dB), 10 built-in presets (Flat, Pop, Rock, Jazz, Classical, Dance, Hip-Hop, Acoustic, Bass Booster, Vocal Booster), and 2 user presets to save your own curves.
- **Audio enhancer** in Settings: bass boost, stereo width, clarity, output gain and a soft limiter. This is a much smaller feature set than JamesDSP.
- **Settings scroll**: d-pad scrolling follows the selection, and there is a scroll bar.
- **D-pad Up / Down on the Now playing screen**: Up cycles the repeat mode, Down toggles shuffle, alongside the existing ←/→ seek.
- **AAC radio**: streams are now decoded as AAC (ADTS, via faad2) as well as MP3. The codec is detected from the stream itself. This covers the radiorecord and waveretro streams.
- **HLS radio** (`.m3u8`): live HLS playlists with MPEG-TS AAC segments. Master playlists are followed to their first variant, and the live playlist is re-read as it grows. AES-encrypted playlists are not supported.
- **Radio error codes**: when a station fails, the message shows the network error code, so a failed HTTPS connection can be told apart from a codec problem.
- **Power saving** (Settings → power saving, off by default): while playing with the screen off, the CPU drops to 222 MHz (GPU 83 MHz) 5 seconds after the screen goes off. Any button or touch raises the clock again at once. Audio-only playback can go one step lower still: 166 MHz CPU / 41 MHz GPU, which leaves about 4x headroom for FLAC/Vorbis decode on SD2Vita.
- **Display state machine** (`display_state.c`): the screen moves through active, dimming, off and waking, replacing the display logic that had grown inside `main_vita.c`. The automatic sleep waits 2 seconds after a wake, so the screen can't flicker.
- **Fades**: pause fades the volume out over 80 ms before stopping, resume fades it back in, and each new track starts from silence.
- **Listening statistics** (local only): play count and listening time per track, saved to `ux0:data/Vibe/stats.txt`. Shown in Settings → listening stats, with total plays and total hours across the library. Stream plays are not counted.
- **Release script** (`tools/release.ps1`): tags the current commit with the given version, builds with VitaSDK and copies the VPK to `../vpk/vibe-<version>.vpk`.
- **GitHub Actions workflow** (`.github/workflows/build-vpk.yml`): builds the VPK on every push and uploads it as an artifact.

### Changed
- HTTPS radio streams skip all certificate and CN checks. The Vita may still reject a server's TLS version or cipher; the error code shows this.
- **Retro tape deck**: tracks alternate sides. Side A runs left to right, side B right to left, and the reels spin to match.
- **Language selector** in Settings (9 languages: English (default), Русский, Українська, 简体中文, Español, Português, हिन्दी, العربية, Français). The choice is saved as `lang=` in `ux0:data/Vibe/config.txt`.
- **Text shaping** (`src/shape.c`): Arabic letter joining with lam-alef ligatures, right-to-left run ordering, and Devanagari vowel-sign reordering.
- **Script fallback fonts** in `assets/fonts/`: Noto Sans SC (GB2312 level 1, 3,755 characters), Noto Sans Devanagari, and Noto Sans Arabic. All are subsets under the SIL OFL, with the licence in `OFL-NotoSans.txt`.
- **i18n module** (`src/i18n.c`, `src/i18n.h`) with translated UI strings for all skins.
- Settings list now has a language row before "about" (10 rows).
- Tag text is converted to valid UTF-8: Latin-1 fallback for ID3v1 and RIFF INFO, and truncation respects character boundaries.
- Device labels (memory card, USB, internal storage) are translated.
- Retro skin's HUD labels, tabs, and hints are translated. Technical tokens such as SCOPE, CH-A, and KBPS stay in English.
- README: languages, VPK size (about 2.1 MB), font licences, and source layout.
- `tools/preview/Makefile`: added `shape.c` and `i18n.c`.
- Settings list has two new rows before "about" (equalizer, audio enhancer). Both open a sub list.
- The About line and the package version now say 1.2 (`01.20`). The 1.0.1 build showed "Vibe 1.0.1" in About, which was out of date.
- Radio, equalizer and enhancer strings are English only for now. Other languages fall back to English until they are translated.

### Fixed
- **Audio port auto-restart**: if the audio output fails, the port is released and reopened on the next audio grain, so playback continues instead of going silent.
- **Screen state kept across suspend/resume**: returning to the app restores the screen state the user chose, and no longer turns the screen on by itself.
- **Flicker on track skip (L/R):** the glyph atlas was cleared in the middle of a frame, so text already queued for that frame blinked. Atlas compaction now happens only at frame start.
- **Cover decode stutter:** cover art for a skipped track is decoded only after skipping settles (0.4 s), so rapid L/R presses no longer trigger repeated JPEG decodes.
- **Clock on wake:** the CPU clock rises to the UI level as soon as the screen wakes, so the first frames aren't drawn at screen-off clocks.
- **`ux0:music` not opening:** the browser now tries spelling and case variants, then the exact on-disk name from the device root listing. Errors still show as a toast with the error code.

### Known limitations
- Issue #1 (`ux0:music` shows "can't open folder 0x80010001"): the fixes above are in this build, but I could not reproduce it or test on a Vita, so please report whether it still happens.
- The flicker, `ux0:music`, and font rendering fixes are not yet confirmed on hardware.
- Hindi conjunct ligatures are not implemented (no HarfBuzz, to keep the binary small).
- Arabic is reordered but lists are still left-aligned.
- Chinese characters outside GB2312 level 1 render blank, and Chinese GBK ID3v1 tags are not decoded.
- Script fallback fonts are Regular weight; the Light weight applies to Latin and Cyrillic only.


## 1.1.0 · 26 November 2026

### Added
- **Language selector** in Settings (9 languages: English (default), Русский, Українська, 简体中文, Español, Português, हिन्दी, العربية, Français). The choice is saved as `lang=` in `ux0:data/Vibe/config.txt`.
- **Text shaping** (`src/shape.c`): Arabic letter joining with lam-alef ligatures, right-to-left run ordering, and Devanagari vowel-sign reordering.
- **Script fallback fonts** in `assets/fonts/`: Noto Sans SC (GB2312 level 1, 3,755 characters), Noto Sans Devanagari, and Noto Sans Arabic. All are subsets under the SIL OFL, with the licence in `OFL-NotoSans.txt`.
- **i18n module** (`src/i18n.c`, `src/i18n.h`) with translated UI strings for all skins.

### Changed
- Settings list now has a language row before "about" (10 rows).
- Tag text is converted to valid UTF-8: Latin-1 fallback for ID3v1 and RIFF INFO, and truncation respects character boundaries.
- Device labels (memory card, USB, internal storage) are translated.
- Retro skin's HUD labels, tabs, and hints are translated. Technical tokens such as SCOPE, CH-A, and KBPS stay in English.
- README: languages, VPK size (about 2.1 MB), font licences, and source layout.
- `tools/preview/Makefile`: added `shape.c` and `i18n.c`.

### Fixed
- **Flicker on track skip (L/R):** the glyph atlas was cleared in the middle of a frame, so text already queued for that frame blinked. Atlas compaction now happens only at frame start.
- **Cover decode stutter:** cover art for a skipped track is decoded only after skipping settles (0.4 s), so rapid L/R presses no longer trigger repeated JPEG decodes.
- **Clock on wake:** the CPU clock rises to the UI level as soon as the screen wakes, so the first frames aren't drawn at screen-off clocks.
- **`ux0:music` not opening:** the browser now tries spelling and case variants, then the exact on-disk name from the device root listing. Errors still show as a toast with the error code.

### Known limitations
- The flicker, `ux0:music`, and font rendering fixes are not yet confirmed on hardware.
- Hindi conjunct ligatures are not implemented (no HarfBuzz, to keep the binary small).
- Arabic is reordered but lists are still left-aligned.
- Chinese characters outside GB2312 level 1 render blank, and Chinese GBK ID3v1 tags are not decoded.
- Script fallback fonts are Regular weight; the Light weight applies to Latin and Cyrillic only.

## 1.0.1 · 20 November 2026

[First published build and commit history](https://github.com/disp06/vibe-ps-vita-music-player/commits/v1.0.1).
