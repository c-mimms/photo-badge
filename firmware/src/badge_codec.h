#ifndef BADGE_CODEC_H
#define BADGE_CODEC_H

#define CODEC_BLOCKS 1
#define CODEC_LZ4    2

#define BLOCK_ROW_MAX (360 * 4 * 2)

int lz4_decode(const unsigned char *in, int n, unsigned char *out, int cap);
void block_row_decode(const unsigned char *in, int w, unsigned char *out);

#endif
