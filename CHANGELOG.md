# Changelog

## Unreleased

### Added
- **Classic spectrum analyser in the WinAmp skin**: the right-side window (below the cover in portrait) now draws a Spectralissime-style analyser — LED bars in yellow over a green floor, the dashed −60 dB line, falling peak caps, a dB scale from −10 to −100 on both sides and a log frequency axis (31 Hz to 16 kHz). It renders straight from the live FFT, so it follows the track in real time.
- **OGG Vorbis radio streams** are supported next to MP3 and AAC; the codec is sniffed from the first bytes of the stream.
- **Radio stream test rig** for the desktop: `tools/preview/icy_server.py` (a tiny ICY/chunked radio server) and `tools/preview/net_test_host.c` (client test), so stream handling can be exercised without hardware.

### Fixed
- **Internet radio over plain http:// now plays.** The stream is opened on a raw socket and the response is parsed by hand: the `ICY 200 OK` status line that SHOUTcast-style servers send, missing Content-Length and similar quirks no longer abort the connection. This was the reason streams that played fine on a PC were silent in Vibe. Chunked responses are decoded, redirects are followed (including to the playlist path), and https:// streams keep going through sceHttp with certificate checks off.

### Changed
- The **Radio tab is visible again** (`RADIO_TAB=1`). The raw-socket fix above addresses the silent-stream bug; hardware testing is still pending, so please report stations that still refuse to play (the toast shows the error code).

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
