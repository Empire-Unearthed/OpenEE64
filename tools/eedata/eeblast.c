/* PKWARE Data Compression Library "explode" for the data tools (tools/eedata/blast.py is the same in Python, and
   the one the tools use where this library is not built). After zlib's contrib/blast.c, Mark Adler, zlib licence.

   Built as a small shared library (eeblast.dll, libeeblast.dylib, libeeblast.so) by tools/eedata/native.py and
   read through ctypes (tools/eedata/ssa.py): it unpacks a data.ssa entry many times faster, and without holding
   Python's interpreter lock, so several entries unpack at once. */
#include <stddef.h>
#include <string.h>

#ifdef _WIN32
#define EEBLAST_EXPORT __declspec(dllexport)
#else
#define EEBLAST_EXPORT __attribute__((visibility("default")))
#endif

#define MAXBITS 13

typedef struct {
    short count[MAXBITS + 1];
    short symbol[256];
} Huffman;

typedef struct {
    const unsigned char* in;
    size_t inlen;
    size_t pos;
    unsigned bitbuf;
    int bitcnt;
} State;

static int construct(Huffman* h, const unsigned char* rep, int n)
{
    short length[256];
    short offs[MAXBITS + 1];
    int symbols = 0;
    for (int i = 0; i < n; i++) {
        int len = rep[i] & 15;
        int times = (rep[i] >> 4) + 1;
        while (times--)
            length[symbols++] = (short)len;
    }
    memset(h->count, 0, sizeof(h->count));
    for (int s = 0; s < symbols; s++)
        h->count[length[s]]++;
    offs[1] = 0;
    for (int len = 1; len < MAXBITS; len++)
        offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (int s = 0; s < symbols; s++)
        if (length[s] != 0)
            h->symbol[offs[length[s]]++] = (short)s;
    return symbols;
}

static int bits(State* s, int need, unsigned* out)
{
    unsigned val = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->pos >= s->inlen)
            return -1;
        val |= (unsigned)s->in[s->pos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = val >> need;
    s->bitcnt -= need;
    *out = val & ((1u << need) - 1);
    return 0;
}

static int decode(State* s, const Huffman* h)
{
    int code = 0, first = 0, index = 0, len = 1;
    unsigned bitbuf = s->bitbuf;
    int left = s->bitcnt;
    const short* next = h->count + 1;
    for (;;) {
        while (left--) {
            code |= (bitbuf & 1) ^ 1;
            bitbuf >>= 1;
            int count = *next++;
            if (code < first + count) {
                s->bitbuf = bitbuf;
                s->bitcnt = (s->bitcnt - len) & 7;
                return h->symbol[index + (code - first)];
            }
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
            len++;
        }
        left = (MAXBITS + 1) - len;
        if (left <= 0)
            return -10;
        if (s->pos >= s->inlen)
            return -1;
        bitbuf = s->in[s->pos++];
        if (left > 8)
            left = 8;
    }
}

static const unsigned char kLitLen[] = {
    11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8, 9, 7, 6, 7, 8, 7, 6, 55, 8, 23, 24,
    12, 11, 7, 9, 11, 12, 6, 7, 22, 5, 7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25, 11, 8, 11, 9, 12, 8,
    12, 5, 38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27, 44, 253, 253, 253, 252, 252, 252, 13, 12,
    45, 12, 45, 12, 61, 12, 45, 44, 173};
static const unsigned char kLenLen[] = {2, 35, 36, 53, 38, 23};
static const unsigned char kDistLen[] = {2, 20, 53, 230, 247, 151, 248};
static const short kBase[16] = {3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264};
static const char kExtra[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};

/* One DCL implode stream (a "PK01" block's payload after its 12-byte header) into out, outcap bytes at most.
   -> the bytes written, or a negative error: -1 the input ends early, -2 a bad literal flag, -3 a bad dictionary
   size, -4 a distance too far back, -5 more output than outcap, -10 ran out of codes */
EEBLAST_EXPORT long long eeblast_explode(const unsigned char* in, size_t inlen, unsigned char* out, size_t outcap)
{
    static Huffman lit, length, distance;
    static int made = 0;
    if (!made) {   /* (the same tables every time: a race makes them twice, alike) */
        construct(&lit, kLitLen, (int)sizeof(kLitLen));
        construct(&length, kLenLen, (int)sizeof(kLenLen));
        construct(&distance, kDistLen, (int)sizeof(kDistLen));
        made = 1;
    }
    State s = {in, inlen, 0, 0, 0};
    unsigned litflag, dict, v;
    size_t n_out = 0;
    if (bits(&s, 8, &litflag) || bits(&s, 8, &dict))
        return -1;
    if (litflag > 1)
        return -2;
    if (dict < 4 || dict > 6)
        return -3;
    for (;;) {
        if (bits(&s, 1, &v))
            return -1;
        if (v) {
            int sym = decode(&s, &length);
            if (sym < 0)
                return sym;
            if (bits(&s, kExtra[sym], &v))
                return -1;
            unsigned len = (unsigned)kBase[sym] + v;
            if (len == 519)
                break;
            int extra = len == 2 ? 2 : (int)dict;
            int d = decode(&s, &distance);
            if (d < 0)
                return d;
            if (bits(&s, extra, &v))
                return -1;
            size_t dist = ((size_t)d << extra) + v + 1;
            if (dist > n_out)
                return -4;
            if (n_out + len > outcap)
                return -5;
            for (unsigned i = 0; i < len; i++, n_out++)
                out[n_out] = out[n_out - dist];
        } else {
            int sym;
            if (litflag) {
                sym = decode(&s, &lit);
                if (sym < 0)
                    return sym;
            } else {
                if (bits(&s, 8, &v))
                    return -1;
                sym = (int)v;
            }
            if (n_out >= outcap)
                return -5;
            out[n_out++] = (unsigned char)sym;
        }
    }
    return (long long)n_out;
}
