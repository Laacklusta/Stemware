#define _POSIX_C_SOURCE 200809L
#include "stemware/te_import.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#if defined(_WIN32)
#include <io.h>
#else
#include <sys/types.h>
#endif

typedef struct { FILE *file; uint32_t last_sector; } output_t;

static int seek_file(FILE *file, uint64_t offset)
{
#if defined(_WIN32)
    return _fseeki64(file, (__int64)offset, SEEK_SET);
#else
    return fseeko(file, (off_t)offset, SEEK_SET);
#endif
}

static uint8_t *read_file(const char *path, size_t *size_out)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "error: cannot open %s: %s\n", path, strerror(errno));
        return NULL;
    }
#if defined(_WIN32)
    if (_fseeki64(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    __int64 length = _ftelli64(file);
#else
    if (fseeko(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    off_t length = ftello(file);
#endif
    if (length < 44 || seek_file(file, 0u) != 0) {
        fprintf(stderr, "error: %s is too short or cannot be seeked\n", path);
        fclose(file);
        return NULL;
    }
    if ((uint64_t)length > SIZE_MAX) {
        fprintf(stderr, "error: %s is too large for this host\n", path);
        fclose(file);
        return NULL;
    }
    uint8_t *bytes = (uint8_t *)malloc((size_t)length);
    if (bytes == NULL) { fclose(file); return NULL; }
    if (fread(bytes, 1u, (size_t)length, file) != (size_t)length) {
        fprintf(stderr, "error: short read from %s\n", path);
        free(bytes);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *size_out = (size_t)length;
    return bytes;
}

static bool write_sector(void *context, uint32_t sector_index,
                         const uint8_t sector[SW_TE_SECTOR_SIZE])
{
    output_t *out = (output_t *)context;
    if (out == NULL || out->file == NULL || sector == NULL ||
        sector_index == 0u || sector_index > SW_TE_MAX_ALBUM_SECTORS)
        return false;
    const uint64_t offset = (uint64_t)sector_index * SW_TE_SECTOR_SIZE;
    if (seek_file(out->file, offset) != 0 ||
        fwrite(sector, 1u, SW_TE_SECTOR_SIZE, out->file) != SW_TE_SECTOR_SIZE)
        return false;
    out->last_sector = sector_index;
    return true;
}

static void usage(const char *program)
{
    fprintf(stderr,
        "Usage:\n  %s <output.tealbum> <album-title> "
        "<track-title> <artist> <bpm> <8ch-24bit-48kHz.wav> [track tuple ...]\n"
        "\nEach track tuple contains title, artist, BPM, and one interleaved 8-channel "
        "signed-24-bit PCM WAV file. The image is streamed to disk; root metadata is "
        "written only after all song sectors and the terminal marker succeed.\n",
        program);
}

int main(int argc, char **argv)
{
    if (argc < 7 || ((argc - 3) % 4) != 0) {
        usage(argv[0]);
        return 2;
    }
    const uint32_t count = (uint32_t)(argc - 3) / 4;
    if (count == 0u || count > SW_TE_MAX_SONGS) {
        fprintf(stderr, "error: track count must be 1..%u\n", SW_TE_MAX_SONGS);
        return 2;
    }

    uint8_t *file_bytes[SW_TE_MAX_SONGS] = {0};
    size_t file_sizes[SW_TE_MAX_SONGS] = {0};
    sw_te_wav_t wavs[SW_TE_MAX_SONGS];
    sw_te_wav_track_t tracks[SW_TE_MAX_SONGS];
    memset(wavs, 0, sizeof(wavs));
    memset(tracks, 0, sizeof(tracks));

    for (uint32_t i = 0u; i < count; ++i) {
        const char *title = argv[3u + i * 4u];
        const char *artist = argv[4u + i * 4u];
        const char *bpm_text = argv[5u + i * 4u];
        const char *wav_path = argv[6u + i * 4u];
        char *end = NULL;
        const double bpm = strtod(bpm_text, &end);
        if (end == bpm_text || *end != '\0') {
            fprintf(stderr, "error: invalid BPM for track '%s': %s\n", title, bpm_text);
            goto cleanup;
        }
        file_bytes[i] = read_file(wav_path, &file_sizes[i]);
        if (file_bytes[i] == NULL) goto cleanup;
        if (!sw_te_wav_open(&wavs[i], file_bytes[i], file_sizes[i])) {
            fprintf(stderr, "error: %s is not supported 24-bit/48kHz PCM WAV (code %u)\n",
                    wav_path, (unsigned)sw_te_wav_error(&wavs[i]));
            goto cleanup;
        }
        tracks[i] = (sw_te_wav_track_t){
            .title = title, .artist = artist, .bpm = bpm, .wav = &wavs[i]
        };
        fprintf(stderr, "preflight: %s — %u frames, %u channels\n",
                title, wavs[i].frame_count, wavs[i].channels);
    }

    FILE *output_file = fopen(argv[1], "wb+");
    if (output_file == NULL) {
        fprintf(stderr, "error: cannot create %s: %s\n", argv[1], strerror(errno));
        goto cleanup;
    }
    output_t output = {.file = output_file, .last_sector = 0u};
    uint8_t metadata[SW_TE_SECTOR_SIZE];
    uint32_t total_sectors = 0u;
    if (!sw_te_import_album_stream(argv[2], tracks, (uint8_t)count,
                                   metadata, &total_sectors,
                                   write_sector, &output)) {
        fprintf(stderr, "error: album encoding failed; output has no published metadata root\n");
        fclose(output_file);
        goto cleanup;
    }
    if (output.last_sector != total_sectors - 1u ||
        seek_file(output_file, 0u) != 0 ||
        fwrite(metadata, 1u, sizeof(metadata), output_file) != sizeof(metadata) ||
        fflush(output_file) != 0) {
        fprintf(stderr, "error: failed to finalize album image metadata\n");
        fclose(output_file);
        goto cleanup;
    }
    fclose(output_file);
    fprintf(stderr, "created %s: %u TE sectors, %.2f MiB, %u tracks\n",
            argv[1], total_sectors,
            (double)total_sectors * SW_TE_SECTOR_SIZE / (1024.0 * 1024.0), count);

    for (uint32_t i = 0u; i < count; ++i) free(file_bytes[i]);
    return 0;

cleanup:
    for (uint32_t i = 0u; i < count; ++i) free(file_bytes[i]);
    return 1;
}
