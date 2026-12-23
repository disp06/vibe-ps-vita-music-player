# Desktop preview renderer (needs cairo + freetype dev packages). Run from repo root:
#   make -C tools/preview && tools/preview/vibe_preview docs/previews
ROOT := ../..
SRC := host_main.c stubs.c $(addprefix $(ROOT)/src/,es.c app.c panel.c saver.c ui.c font.c shape.c i18n.c gfx_common.c gfx_host.c skin_metro.c skin_retro.c skin_minimal.c config.c browser.c decoder.c cue.c dsp.c playlists.c kbd.c stats.c)
vibe_preview: $(SRC)
	$(CC) -O1 -DES_TEST -I$(ROOT)/src -o $@ $(SRC) $$(pkg-config --cflags --libs cairo) -lm
