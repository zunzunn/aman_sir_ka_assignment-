#include "audio.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SYNTH_SAMPLE_RATE 16000
#define PI_F 3.14159265358979323846

typedef struct {
    const char *title;
    const char *artist;
    const char *filename;
    int duration_sec;
    int bpm;
    /* 4-chord progression root MIDI notes + 8-step melody offsets (semitones above root or -99 rest) */
    int roots[4];
    int chord_third[4]; /* 3 = minor, 4 = major */
    int melody[8];
} SampleRecipe;

static const SampleRecipe g_sample_recipes[AUDIO_SAMPLE_COUNT] = {
    {
        "Blinding Lights", "The Weeknd", "01_blinding_lights.wav", 16, 171,
        {53, 48, 51, 58}, {3, 3, 4, 4},
        {12, 12, 10, 12, 15, 12, 10, 7}
    },
    {
        "Bohemian Rhapsody", "Queen", "02_bohemian_rhapsody.wav", 20, 72,
        {58, 55, 53, 51}, {4, 3, 3, 4},
        {12, 14, 15, 14, 12, 10, 7, 12}
    },
    {
        "Levitating", "Dua Lipa", "03_levitating.wav", 16, 103,
        {59, 54, 57, 52}, {3, 3, 4, 3},
        {12, 15, 19, 15, 12, 10, 12, -99}
    },
    {
        "Starboy", "The Weeknd", "04_starboy.wav", 16, 186,
        {57, 55, 53, 52}, {3, 4, 4, 3},
        {12, -99, 15, 12, 10, 12, 7, -99}
    },
    {
        "Hotel California", "Eagles", "05_hotel_california.wav", 20, 75,
        {59, 54, 57, 52}, {3, 4, 4, 4},
        {12, 15, 19, 15, 14, 10, 14, 12}
    },
    {
        "Midnight City", "M83", "06_midnight_city.wav", 18, 105,
        {49, 52, 56, 54}, {3, 4, 3, 4},
        {15, 19, 15, 12, 15, 19, 24, 19}
    }
};

/* Pure-C sine approximation without requiring -lm */
static double fast_sin(double x) {
    const double two_pi = 2.0 * PI_F;
    x = x - (double)((long)(x / two_pi)) * two_pi;
    if (x > PI_F) x -= two_pi;
    if (x < -PI_F) x += two_pi;
    /* Bhaskara/parabolic + cubic refinement: smooth and accurate (<0.001 error) */
    const double B = 4.0 / PI_F;
    const double C = -4.0 / (PI_F * PI_F);
    double y = B * x + C * x * (x < 0.0 ? -x : x);
    return 0.225 * (y * (y < 0.0 ? -y : y) - y) + y;
}

static double midi_to_freq(int midi) {
    /* Pure-C 2^(semitones/12) via iterative multiplier from A4 = 440 Hz (MIDI 69) */
    static const double twelfth_root = 1.0594630943592953;
    double freq = 440.0;
    int diff = midi - 69;
    while (diff > 0) {
        freq *= twelfth_root;
        --diff;
    }
    while (diff < 0) {
        freq /= twelfth_root;
        ++diff;
    }
    return freq;
}

static void write_le16(unsigned char *dst, uint16_t v) {
    dst[0] = (unsigned char)(v & 0xFFU);
    dst[1] = (unsigned char)((v >> 8) & 0xFFU);
}

static void write_le32(unsigned char *dst, uint32_t v) {
    dst[0] = (unsigned char)(v & 0xFFU);
    dst[1] = (unsigned char)((v >> 8) & 0xFFU);
    dst[2] = (unsigned char)((v >> 16) & 0xFFU);
    dst[3] = (unsigned char)((v >> 24) & 0xFFU);
}

static uint32_t read_le32(const unsigned char *src) {
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) |
           ((uint32_t)src[3] << 24);
}

static int synthesize_sample_wav(const SampleRecipe *rec, const char *path) {
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return -1;
    }

    uint32_t total_samples = (uint32_t)(rec->duration_sec * SYNTH_SAMPLE_RATE);
    uint32_t data_bytes = total_samples * 2U;

    unsigned char hdr[44];
    memcpy(hdr + 0, "RIFF", 4);
    write_le32(hdr + 4, 36U + data_bytes);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    write_le32(hdr + 16, 16U);              /* PCM fmt chunk size */
    write_le16(hdr + 20, 1U);               /* PCM format */
    write_le16(hdr + 22, 1U);               /* Mono */
    write_le32(hdr + 24, SYNTH_SAMPLE_RATE);
    write_le32(hdr + 28, SYNTH_SAMPLE_RATE * 2U);
    write_le16(hdr + 32, 2U);               /* Block align */
    write_le16(hdr + 34, 16U);              /* Bits per sample */
    memcpy(hdr + 36, "data", 4);
    write_le32(hdr + 40, data_bytes);

    if (fwrite(hdr, 1, sizeof(hdr), fp) != sizeof(hdr)) {
        fclose(fp);
        return -1;
    }

    double step_sec = 30.0 / (double)rec->bpm; /* Eighth-note step */
    if (step_sec < 0.15) step_sec = 0.15;
    if (step_sec > 0.50) step_sec = 0.50;

    unsigned char chunk_buf[4096];
    size_t chunk_pos = 0;

    for (uint32_t i = 0; i < total_samples; ++i) {
        double t = (double)i / (double)SYNTH_SAMPLE_RATE;
        int step_idx = (int)(t / step_sec);
        double step_t = t - (double)step_idx * step_sec;
        double step_u = step_t / step_sec;

        int bar = (step_idx / 8) % 4;
        int sub = step_idx % 8;

        int root = rec->roots[bar];
        int third = root + rec->chord_third[bar];
        int fifth = root + 7;

        /* Warm pad chord (root - 12 bass + triad) */
        double bass_f = midi_to_freq(root - 12);
        double c1_f = midi_to_freq(root);
        double c2_f = midi_to_freq(third);
        double c3_f = midi_to_freq(fifth);

        double pad = 0.30 * fast_sin(2.0 * PI_F * bass_f * t) +
                     0.14 * fast_sin(2.0 * PI_F * c1_f * t) +
                     0.11 * fast_sin(2.0 * PI_F * c2_f * t) +
                     0.11 * fast_sin(2.0 * PI_F * c3_f * t);

        /* Soft bass pulse on downbeats */
        double bass_env = (step_u < 0.04) ? (step_u / 0.04) : (1.0 - 0.65 * step_u);
        double bass = 0.22 * bass_env *
                      (fast_sin(2.0 * PI_F * bass_f * t) + 0.35 * fast_sin(4.0 * PI_F * bass_f * t));

        /* Lead melody / arpeggio voice */
        double lead = 0.0;
        int mel_off = rec->melody[sub];
        if (mel_off > -50) {
            double lead_f = midi_to_freq(root + mel_off);
            double env = (step_u < 0.03) ? (step_u / 0.03) : (1.0 - step_u);
            env = env * env;
            lead = 0.32 * env *
                   (fast_sin(2.0 * PI_F * lead_f * t) +
                    0.28 * fast_sin(4.0 * PI_F * lead_f * t) +
                    0.10 * fast_sin(6.0 * PI_F * lead_f * t));
        }

        double mix = pad + bass + lead;

        /* Master fade-in (0.4s) & fade-out (1.2s) */
        if (t < 0.4) {
            mix *= (t / 0.4);
        } else if (t > (double)rec->duration_sec - 1.2) {
            double rem = ((double)rec->duration_sec - t) / 1.2;
            if (rem < 0.0) rem = 0.0;
            mix *= rem;
        }

        /* Soft clip */
        if (mix > 0.95) mix = 0.95;
        if (mix < -0.95) mix = -0.95;

        int16_t pcm = (int16_t)(mix * 22000.0);
        write_le16(chunk_buf + chunk_pos, (uint16_t)pcm);
        chunk_pos += 2;

        if (chunk_pos == sizeof(chunk_buf)) {
            if (fwrite(chunk_buf, 1, chunk_pos, fp) != chunk_pos) {
                fclose(fp);
                return -1;
            }
            chunk_pos = 0;
        }
    }

    if (chunk_pos > 0) {
        if (fwrite(chunk_buf, 1, chunk_pos, fp) != chunk_pos) {
            fclose(fp);
            return -1;
        }
    }

    fclose(fp);
    return 0;
}

int audio_ensure_sample_wavs(const char *dir) {
    if (dir == NULL || dir[0] == '\0') {
        return 0;
    }
    if (audio_os_mkdir(dir) != 0) {
        return 0;
    }

    int ready = 0;
    for (int i = 0; i < AUDIO_SAMPLE_COUNT; ++i) {
        char path[MAX_PATH_LEN];
        snprintf(path, sizeof(path), "%s/%s", dir, g_sample_recipes[i].filename);
        FILE *existing = fopen(path, "rb");
        if (existing != NULL) {
            fclose(existing);
            ++ready;
            continue;
        }
        if (synthesize_sample_wav(&g_sample_recipes[i], path) == 0) {
            ++ready;
        }
    }
    return ready;
}

void audio_get_sample_info(int index, const char *dir,
                           const char **out_title, const char **out_artist,
                           int *out_duration_sec, char *out_path, size_t path_size) {
    if (index < 0 || index >= AUDIO_SAMPLE_COUNT) {
        return;
    }
    const SampleRecipe *r = &g_sample_recipes[index];
    if (out_title) *out_title = r->title;
    if (out_artist) *out_artist = r->artist;
    if (out_duration_sec) *out_duration_sec = r->duration_sec;
    if (out_path && path_size > 0) {
        if (dir != NULL && dir[0] != '\0') {
            snprintf(out_path, path_size, "%s/%s", dir, r->filename);
        } else {
            out_path[0] = '\0';
        }
    }
}

static int probe_wav_duration(const char *file_path) {
    FILE *fp = fopen(file_path, "rb");
    if (fp == NULL) {
        return -1;
    }

    unsigned char riff[12];
    if (fread(riff, 1, 12, fp) != 12 ||
        memcmp(riff, "RIFF", 4) != 0 ||
        memcmp(riff + 8, "WAVE", 4) != 0) {
        fclose(fp);
        return -1;
    }

    uint32_t byte_rate = 0;
    uint32_t data_size = 0;
    int got_fmt = 0;
    int got_data = 0;

    unsigned char chdr[8];
    while (fread(chdr, 1, 8, fp) == 8) {
        uint32_t sz = read_le32(chdr + 4);
        if (memcmp(chdr, "fmt ", 4) == 0 && sz >= 16) {
            unsigned char fmt[16];
            if (fread(fmt, 1, 16, fp) != 16) break;
            byte_rate = read_le32(fmt + 8);
            got_fmt = 1;
            if (sz > 16) {
                fseek(fp, (long)(sz - 16), SEEK_CUR);
            }
        } else if (memcmp(chdr, "data", 4) == 0) {
            data_size = sz;
            got_data = 1;
            break;
        } else {
            long skip = (long)sz + (long)(sz & 1U);
            if (fseek(fp, skip, SEEK_CUR) != 0) break;
        }
    }

    fclose(fp);
    if (!got_fmt || !got_data || byte_rate == 0) {
        return -1;
    }
    uint32_t secs = (data_size + (byte_rate / 2U)) / byte_rate;
    if (secs == 0 && data_size > 0) secs = 1U;
    return (int)secs;
}

int audio_probe_duration(const char *file_path) {
    if (file_path == NULL || file_path[0] == '\0') {
        return -1;
    }
    int wav_sec = probe_wav_duration(file_path);
    if (wav_sec > 0) {
        return wav_sec;
    }
    return audio_os_probe_duration(file_path);
}

static void derive_title_artist_from_path(const char *file_path,
                                          char *title_out, size_t title_sz,
                                          char *artist_out, size_t artist_sz) {
    const char *base = file_path;
    for (const char *p = file_path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }

    char stem[MAX_TITLE_LEN];
    snprintf(stem, sizeof(stem), "%s", base);
    char *dot = strrchr(stem, '.');
    if (dot != NULL && dot != stem) {
        *dot = '\0';
    }
    for (char *p = stem; *p != '\0'; ++p) {
        if (*p == '_') {
            *p = ' ';
        }
    }

    char *sep = strstr(stem, " - ");
    if (sep != NULL && sep > stem) {
        *sep = '\0';
        snprintf(artist_out, artist_sz, "%s", stem);
        snprintf(title_out, title_sz, "%s", sep + 3);
    } else {
        snprintf(artist_out, artist_sz, "Local Audio");
        snprintf(title_out, title_sz, "%s", stem);
    }
}

OpStatus audio_add_file(MusicPlaylist *pl, const char *file_path) {
    if (pl == NULL || file_path == NULL || file_path[0] == '\0') {
        return OP_INVALID_INPUT;
    }

    FILE *fp = fopen(file_path, "rb");
    if (fp == NULL) {
        return OP_NOT_FOUND;
    }
    fclose(fp);

    char title[MAX_TITLE_LEN];
    char artist[MAX_ARTIST_LEN];
    derive_title_artist_from_path(file_path, title, sizeof(title), artist, sizeof(artist));

    int dur = audio_probe_duration(file_path);
    if (dur <= 0) {
        dur = 180;
    }

    return playlist_add_at_end_with_file(pl, title, artist, dur, file_path);
}

void audio_sync_init(AudioSync *sync) {
    if (sync == NULL) {
        return;
    }
    sync->last_song_id = -1;
    sync->last_state = STATE_STOPPED;
    sync->last_generation = 0;
    sync->warned_error = 0;
}

int audio_sync_update(AudioSync *sync, const MusicPlaylist *pl, unsigned int generation,
                      long elapsed_ms, char *err_buf, size_t err_size) {
    if (err_buf != NULL && err_size > 0) {
        err_buf[0] = '\0';
    }
    if (sync == NULL || pl == NULL) {
        return 0;
    }

    if (pl->count == 0 || pl->current == NULL || pl->playback_state == STATE_STOPPED) {
        if (audio_is_active()) {
            audio_stop();
        }
        sync->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
        sync->last_state = STATE_STOPPED;
        sync->last_generation = generation;
        sync->warned_error = 0;
        return 0;
    }

    int track_changed = (pl->current->id != sync->last_song_id) ||
                        (generation != sync->last_generation);

    if (track_changed) {
        sync->warned_error = 0;
    }

    if (pl->playback_state == STATE_PLAYING) {
        if (track_changed || sync->last_state == STATE_STOPPED) {
            if (pl->current->file_path[0] != '\0') {
                if (audio_play_at(pl->current->file_path, 0) != 0) {
                    if (!sync->warned_error && err_buf != NULL && err_size > 0) {
                        snprintf(err_buf, err_size, "%s", audio_last_error());
                        sync->warned_error = 1;
                    }
                    sync->last_song_id = pl->current->id;
                    sync->last_state = STATE_PLAYING;
                    sync->last_generation = generation;
                    return -1;
                }
            } else {
                audio_stop();
            }
        } else if (sync->last_state == STATE_PAUSED) {
            if (pl->current->file_path[0] != '\0') {
                if (audio_is_active() && audio_is_paused()) {
                    audio_resume();
                } else if (audio_play_at(pl->current->file_path, elapsed_ms) != 0) {
                    if (!sync->warned_error && err_buf != NULL && err_size > 0) {
                        snprintf(err_buf, err_size, "%s", audio_last_error());
                        sync->warned_error = 1;
                    }
                    sync->last_song_id = pl->current->id;
                    sync->last_state = STATE_PLAYING;
                    sync->last_generation = generation;
                    return -1;
                }
            } else {
                audio_stop();
            }
        }
    } else if (pl->playback_state == STATE_PAUSED) {
        if (track_changed) {
            audio_stop();
        } else if (audio_is_active() && !audio_is_paused()) {
            audio_pause();
        }
    }

    sync->last_song_id = pl->current->id;
    sync->last_state = pl->playback_state;
    sync->last_generation = generation;
    return 0;
}
