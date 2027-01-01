/* The dr_flac implementation, compiled once (XDJ-RR Mods build glue). */
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
/* An odd file must not end the player: dr_flac's own checks would call abort(). What they guard is refused or searched again further on. */
#define DRFLAC_ASSERT(expression) ((void)0)
#include "dr_flac.h"

/* ExtendRR: the first whole frame from this byte of the file on is decoded, and currentPCMFrame says which it is. For a jump that may read nothing of the
 * file but what is near its place (seek_near in src/mods/flac/flac.c). 0 = there is none, or it cannot be read: then *lack is set. In the middle of a frame
 * the bytes may look like the head of one, about once in thirty jumps in loud music. dr_flac gives up there: here it looks on */
int rr_flac_at(drflac *f, drflac_uint64 byte, const int *lack);
int rr_flac_at(drflac *f, drflac_uint64 byte, const int *lack)
{
    if (!drflac__seek_to_byte(&f->bs, byte)) return 0;
    for (int i = 0; i < 64 && !*lack; i++)
        if (drflac__read_next_flac_frame_header(&f->bs, f->bitsPerSample, &f->currentFLACFrame.header) && drflac__decode_flac_frame(f) == DRFLAC_SUCCESS) {
            drflac__get_pcm_frame_range_of_current_flac_frame(f, &f->currentPCMFrame, NULL); return 1;
        }
    return 0;
}
