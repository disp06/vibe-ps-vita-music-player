#ifndef VIBE_CUE_H
#define VIBE_CUE_H

/* CUE sheet: one audio file (typically FLAC) split into virtual tracks.
 * Frame is 1/75 s, as in the CUE INDEX fields. */

typedef struct {
    int num;                 /* TRACK number from the sheet */
    char title[256];
    char performer[256];
    double start;            /* seconds from the start of the audio file */
    double end;              /* seconds, -1 = until the audio file ends */
} CueTrack;

typedef struct {
    char audio[512];         /* audio file the sheet points to, resolved */
    CueTrack *t;             /* n tracks, start times ascending */
    int n;
} Cue;

/* parses the sheet; audio path is resolved against the sheet's folder.
 * returns 0 on success (caller frees with cue_free), -1 on failure. */
int cue_open(const char *cue_path, Cue *c);
void cue_free(Cue *c);

/* entries of the player queue that point into a sheet look like
 * "path/to/album.cue#3" (1-based track). Splits such a path; returns 1 when
 * it is a cue entry and fills audio/start/end/title/performer. */
int cue_split(const char *entry, char *audio, int amax, double *start, double *end,
              char *title, int tmax, char *performer, int pmax);

int is_cue_path(const char *name);      /* *.cue (case-insensitive) */
int is_m3u_path(const char *name);      /* *.m3u / *.m3u8 (case-insensitive) */

#endif
