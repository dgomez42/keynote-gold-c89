/*
 * kg_rs.c - speed split for Keynote GOLD (not in the original product).
 *
 * The phonetics (the language modules) speak between [r150] and [r0], the
 * default speed.  For rates beyond that, the LPC synthesiser in KNGMM plays
 * each frame for fewer or more pitch periods (fractions carried from frame to
 * frame), so speech is compressed or stretched evenly: about 20 wpm ([r770])
 * to about 960 wpm ([r-82]).  At slower rates it glides pitch, gain and the
 * reflection coefficients from one frame to the next over the frame's
 * periods, instead of holding each frame (stepping).  Inside [r0]..[r150]
 * nothing changes.
 *
 * Hooks in the generated KNGMM code (kg_kngmm_1_02.c): kg_rs_reset at the
 * synthesiser reset (0x8fec), kg_rs_pre / kg_rs_post around the frame load
 * (0x90b1 / 0x91a6), kg_rs_period before each pitch-period count-down
 * (0x94dc, 0x97e3).  Synthesiser state (KNGMM data segment): period count
 * 0x3192, excitation mode 0x318e, gain 0x318a, pitch period 0x3196,
 * reflection coefficients k0..k9 at 0x31be down to 0x319a.
 */
#include "kg_cpu.h"
#include "kg_rs.h"

/* state of the active engine instance (kgmm.c swaps it with kg_rs_save/load) */
static struct kg_rs_state st = { 4096 };
#define kg_rs_q st.q
#define acc st.acc
#define glide st.glide
#define nper st.nper
#define sk st.sk
#define sa st.sa
#define sp st.sp
#define sm st.sm
#define k0 st.k0
#define k1 st.k1
#define a0 st.a0
#define a1 st.a1
#define p0 st.p0
#define p1 st.p1
void kg_rs_save(struct kg_rs_state *s) { *s = st; }
void kg_rs_load(const struct kg_rs_state *s) { st = *s; }
void kg_rs_init(struct kg_rs_state *s) { struct kg_rs_state z = { 4096 }; *s = z; }

#define KA(i) (0x31beUL - 4UL * (unsigned long)(i))
static long sd(kg_u32 u) { u &= 0xffffffffUL; return u >= 0x80000000UL ? -(long)((~u + 1UL) & 0xffffffffUL) : (long)u; }
static long get(unsigned long a) { return sd(RD(SB[3] + a)); }
static void put(unsigned long a, long v) { WD(SB[3] + a, (kg_u32)v & 0xffffffffUL); }

void kg_rs_reset(void) { acc = 0; glide = 0; }

void kg_rs_pre(void)
{
    int i;
    for (i = 0; i < 10; i++) sk[i] = get(KA(i));
    sa = get(0x318aUL); sp = get(0x3196UL); sm = get(0x318eUL);
}

static void step(int j)
{
    int i;
    for (i = 0; i < 10; i++) put(KA(i), k0[i] + ((k1[i] - k0[i]) * j) / nper);
    put(0x318aUL, a0 + ((a1 - a0) * j) / nper);
    put(0x3196UL, p0 + ((p1 - p0) * j) / nper);
}

/* after a speech frame was loaded (ax = 1): set the number of periods it plays */
void kg_rs_post(void)
{
    long c, t, m;
    int i;
    glide = 0;
    if (kg_rs_q == 4096 || kg_rs_q <= 0) return;
    c = get(0x3192UL);
    t = c * kg_rs_q + acc;
    nper = (int)(t >> 12);
    acc = t & 0xfff;
    put(0x3192UL, nper);
    if (nper <= 0) { R[0] &= 0xffff0000UL; return; }     /* faster: the frame falls away (ax = 0) */
    m = get(0x318eUL);
    if (kg_rs_q > 4096 && nper > 1 && sm != 0 && m != 0 && ((sm == 0x20) == (m == 0x20))) {
        glide = 1;
        for (i = 0; i < 10; i++) { k0[i] = sk[i]; k1[i] = get(KA(i)); }
        a0 = sa; a1 = get(0x318aUL); p0 = sp; p1 = get(0x3196UL);
        step(1);
    }
}

/* before the count-down at the end of a pitch period */
void kg_rs_period(void)
{
    long c;
    if (!glide) return;
    c = get(0x3192UL);                  /* periods left, this one included */
    if (c - 1 <= 0) return;
    step((int)(nper - c + 2));
}

/* the rate asked for -> the rate the phonetics speak at, and the frame factor
   for the synthesiser (set with kg_rs_set when the stream gets there) */
int kg_rs_map(int r, long *q)
{
    int rp;
    if (r < KG_RS_MIN_R) r = KG_RS_MIN_R;
    if (r > KG_RS_MAX_R) r = KG_RS_MAX_R;
    rp = r < 0 ? 0 : r > 150 ? 150 : r;
    *q = rp == r ? 4096 : (long)(((100L + r) * 4096L + (100L + rp) / 2) / (100L + rp));
    return rp;
}
void kg_rs_set(long q) { kg_rs_q = q; }
