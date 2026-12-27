#ifndef KG_RS_H
#define KG_RS_H
#define KG_RS_MIN_R (-82)
#define KG_RS_MAX_R 770
struct kg_rs_state {
    long q;                    /* frame-length factor, Q12 */
    long acc;                  /* fractional periods, Q12 */
    int glide, nper;
    long sk[10], sa, sp, sm;   /* the previous frame */
    long k0[10], k1[10], a0, a1, p0, p1;
};
void kg_rs_save(struct kg_rs_state *s);
void kg_rs_load(const struct kg_rs_state *s);
void kg_rs_init(struct kg_rs_state *s);
void kg_rs_reset(void);
void kg_rs_pre(void);
void kg_rs_post(void);
void kg_rs_period(void);
int kg_rs_map(int r, long *q);
void kg_rs_set(long q);
/* index mark value that carries a rate change through the engine, in order */
#define KG_RS_MARK 255
#endif
