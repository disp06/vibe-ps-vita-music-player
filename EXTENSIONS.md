# Vibe 01.57 test build

Based on disp06/vibe-ps-vita-music-player v1.47, commit 4bc7f2cad304cc44c5577d2ed372b5a1d4e1e371. This is a separate branch of development from 01.52. It uses the same VIBE00001 title ID and data folder. Back up ux0:data/Vibe before switching builds.

Open Settings → Extensions Store → Update repo. Choose Add/Del extensions → Skins or Visualizations. Select a package and confirm Install, Update or Uninstall with X. Circle goes back. Use Screen → Skin or Screensaver → Scene to select an installed item. No restart is required. Removing an active add-on selects a built-in fallback. The last catalog and installed data remain available offline in ux0:data/Vibe/extensions.

## Data format

The catalog at https://github.com/disp06/vibe_extensions contains an ID, version in hundredths, SHA-256 digest of the exact downloaded bytes and display name on each line. Keep stable numeric IDs from 0 to 23. Slot 6 runs the Geiss preset. All other slots use the skin renderer. Additional visualization engines require a player update. The catalog and individual files are limited to 8192 bytes each. Use LF endings. The VPK contains the renderer and Mozilla trust roots, with no bundled store packages.

Each .vbe starts with V1, ID, version and five RGB hex colors. Skin colors control background, text, secondary text, lines and accent. Up to 160 records describe a 320-unit square. R draws a rectangle, L a line, D a disk and T the elapsed time. Each uses a hex color and four integers for geometry. Geiss uses a G record for trail count, petals, radial spacing and wave amplitude. Packages contain no executable code.

## Build and checks
 
01.54 preserves the already linked ARM branches inside memmove and memcpy and disables relocation compression. Python 3 is required for the post-link check.

Use a hard-float VitaSDK with the original dependencies plus curl-mbedtls, mbedtls and zstd. Run cmake -S . -B build and cmake --build build -j4. The bundled roots come from Debian ca-certificates, Mozilla trust store.

For desktop previews, copy the extension repository files into testdata/ and run make -C tools/preview with Cairo development headers installed. Run tools/preview/vibe_preview --test or tools/preview/vibe_preview /tmp 9. Desktop networking is stubbed. For storage tests compile tools/store_test.c with gcc -ffunction-sections -Wl,--gc-sections and run the binary in a scratch directory with the seven .vbe files and catalog.txt. The test writes a testdata subdirectory.

01.56 restores the six v1.47 font files, FreeType metrics, shaping and nine language choices. The Vita reads fonts into memory and writes glyphs to an RGBA texture. Settings strings use initial capitals where the script supports them. Numeric units and original English fallback labels are preserved. Desktop preview mode 10 prints settings rows and renders each language.

01.57 replaces the runtime font atlas with triangles generated from the same original typefaces. Latin and Cyrillic are embedded. The Noto geometry ships in assets/fonts/scripts.bin. Regenerate with python3 tools/font_mesh.py using fontTools and Shapely 2.1 or later. Desktop preview mode 11 captures English and Russian settings screens. The Vita writes ux0:data/Vibe/font-status.txt after 30 frames.
