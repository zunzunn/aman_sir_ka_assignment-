#ifndef AUDIO_H
#define AUDIO_H

#include "playlist.h"
#include <stddef.h>

#define AUDIO_SAMPLE_COUNT 6

typedef struct {
    int last_song_id;
    PlaybackState last_state;
    unsigned int last_generation;
    int warned_error;
} AudioSync;

/* Lifecycle & playback controls (implemented per-platform in audio_posix.c / audio_win.c) */
void audio_init(void);
void audio_shutdown(void);

int  audio_play(const char *file_path);
int  audio_play_at(const char *file_path, long offset_ms);
void audio_pause(void);
void audio_resume(void);
void audio_stop(void);

/* Non-blocking check: returns 1 once when the active track finishes naturally on its own. */
int  audio_poll_finished(void);
int  audio_is_active(void);
int  audio_is_paused(void);

const char *audio_backend_name(void);
const char *audio_last_error(void);

/* Probes duration in seconds (WAV header + OS tool fallback); returns -1 if unknown. */
int  audio_probe_duration(const char *file_path);
int  audio_os_probe_duration(const char *file_path);
int  audio_os_mkdir(const char *dir);

/* Shared helpers in audio_common.c */
void audio_sync_init(AudioSync *sync);
int  audio_sync_update(AudioSync *sync, const MusicPlaylist *pl, unsigned int generation,
                       long elapsed_ms, char *err_buf, size_t err_size);

int  audio_ensure_sample_wavs(const char *dir);
void audio_get_sample_info(int index, const char *dir,
                           const char **out_title, const char **out_artist,
                           int *out_duration_sec, char *out_path, size_t path_size);

OpStatus audio_add_file(MusicPlaylist *pl, const char *file_path);
int      audio_load_directory(MusicPlaylist *pl, const char *dir);

#endif /* AUDIO_H */
