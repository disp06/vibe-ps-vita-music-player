#ifndef VIBE_STATS_H
#define VIBE_STATS_H

/* local listening statistics: plays and listening time per track (no network) */
void stats_load(const char *path);
void stats_save(void);                    /* writes only when something changed */
void stats_play(const char *track);       /* counts a play and makes it the current track */
void stats_tick(double seconds);          /* listening time for the current track */
void stats_totals(int *plays, double *seconds);

#endif
