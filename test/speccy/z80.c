/* A small Z80 with 64K of RAM, for running the original game's code beside the
 * new engine. T-states are those of a 48K Spectrum without contention.
 *
 * run() stops at a stop address, or after a number of T-states. The program
 * outside gives the values of LD A,R, and gets a list of the times at which bit
 * 4 of port 0xFE changed. */
#include <stdint.h>
#include <string.h>

uint8_t mem[65536], keys[8], kempston, stops[65536];
uint8_t a, f, b, c, d, e, h, l, i_reg, im, iff, halted, border;
uint8_t a2, f2, b2, c2, d2, e2, h2, l2;
uint16_t ix, iy, sp, pc;
uint64_t t, next_int;
uint32_t frame_t = 69888;
/* LD A,R: values are taken from rnd[] in order; rnd_n counts them. */
uint8_t rnd[1 << 20];
uint32_t rnd_n;
uint16_t rnd_pc[1 << 20];
uint64_t edges[1 << 20];
uint32_t edge_n;
uint32_t ints, lost;
static uint8_t spk;

enum { C_ = 1, N_ = 2, P_ = 4, H_ = 16, Z_ = 64, S_ = 128 };
static uint8_t par(uint8_t v) { v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return v & 1 ? 0 : P_; }
#define SZ(v) (((v) & 0x80) | ((v) ? 0 : Z_) | ((v) & 0x28))
#define HL (h << 8 | l)
#define DE (d << 8 | e)
#define BC (b << 8 | c)
static uint8_t rd(uint16_t p) { return mem[p]; }
static void wr(uint16_t p, uint8_t v) { if (p >= 0x4000) mem[p] = v; }
static uint16_t rd2(uint16_t p) { return rd(p) | rd(p + 1) << 8; }
static void wr2(uint16_t p, uint16_t v) { wr(p, v); wr(p + 1, v >> 8); }
static uint8_t im8(void) { return rd(pc++); }
static uint16_t im16(void) { uint16_t v = rd2(pc); pc += 2; return v; }
static void push(uint16_t v) { sp -= 2; wr2(sp, v); }
static uint16_t pop(void) { uint16_t v = rd2(sp); sp += 2; return v; }
static uint8_t in(uint16_t p)
{
    uint8_t v = 0xFF, n;
    if (!(p & 1)) { v = 0xBF; for (n = 0; n < 8; n++) if (!(p >> (8 + n) & 1)) v &= ~keys[n]; }
    else if ((p & 0xFF) == 0x1F) v = kempston;
    return v;
}
static void out(uint16_t p, uint8_t v)
{
    if (p & 1) return;
    border = v & 7;
    if ((v >> 4 & 1) != spk) { spk = v >> 4 & 1; if (edge_n < 1 << 20) edges[edge_n++] = t; }
}
static void alu(int op, uint8_t v)
{
    unsigned r; uint8_t cy = f & 1;
    switch (op) {
    case 0: case 1: if (!op) cy = 0; r = a + v + cy;
        f = SZ(r & 255) | (r >> 8 & 1) | ((a ^ v ^ r) & H_) | ((a ^ r) & (v ^ r) & 0x80 ? P_ : 0); a = r; break;
    case 2: case 3: case 7: if (op != 3) cy = 0; r = a - v - cy;
        f = SZ(r & 255) | (r >> 8 & 1) | N_ | ((a ^ v ^ r) & H_) | ((a ^ v) & (a ^ r) & 0x80 ? P_ : 0);
        if (op != 7) a = r; break;
    case 4: a &= v; f = SZ(a) | H_ | par(a); break;
    case 5: a ^= v; f = SZ(a) | par(a); break;
    case 6: a |= v; f = SZ(a) | par(a); break;
    }
}
static uint8_t inc(uint8_t v) { v++; f = (f & 1) | SZ(v) | (v & 15 ? 0 : H_) | (v == 0x80 ? P_ : 0); return v; }
static uint8_t dec(uint8_t v) { v--; f = (f & 1) | SZ(v) | N_ | ((v & 15) == 15 ? H_ : 0) | (v == 0x7F ? P_ : 0); return v; }
static uint8_t rot(int op, uint8_t v)
{
    uint8_t o = v;
    switch (op) {
    case 0: v = v << 1 | v >> 7; f = o >> 7; break;
    case 1: v = v >> 1 | v << 7; f = o & 1; break;
    case 2: v = v << 1 | (f & 1); f = o >> 7; break;
    case 3: v = v >> 1 | (f & 1) << 7; f = o & 1; break;
    case 4: v <<= 1; f = o >> 7; break;
    case 5: v = (int8_t)v >> 1; f = o & 1; break;
    case 6: v = v << 1 | 1; f = o >> 7; break;
    case 7: v >>= 1; f = o & 1; break;
    }
    f |= SZ(v) | par(v);
    return v;
}
static int cond(int n)
{
    static const uint8_t m[4] = { Z_, C_, P_, S_ };
    return !(f & m[n >> 1]) == !(n & 1);
}
static uint16_t add16(uint16_t x, uint16_t y)
{
    uint32_t r = x + y;
    f = (f & (S_ | Z_ | P_)) | (r >> 16) | (((x ^ y ^ r) >> 8) & H_);
    return r;
}
static uint8_t *const R8[8] = { &b, &c, &d, &e, &h, &l, 0, &a };

/* xy: 0, or the index register in use. */
static void step(uint16_t *xy)
{
    uint8_t op = im8(), v, y = op >> 3 & 7, z = op & 7;
    uint16_t p, w;
    int8_t o;
#define ADR() (xy ? (o = im8(), t += 8, (uint16_t)(*xy + o)) : (uint16_t)HL)
#define XHL (xy ? *xy : HL)
#define SETHL(v) do { w = (v); if (xy) *xy = w; else { h = w >> 8; l = w; } } while (0)
#define GET(n) ((n) == 4 && xy ? *xy >> 8 : (n) == 5 && xy ? *xy & 255 : *R8[n])
#define PUT(n, v) do { uint8_t q = (v); if ((n) == 4 && xy) *xy = (*xy & 255) | q << 8; \
        else if ((n) == 5 && xy) *xy = (*xy & 0xFF00) | q; else *R8[n] = q; } while (0)
    t += 4;
    if (op >= 0x40 && op < 0x80) {
        if (op == 0x76) { halted = 1; pc--; return; }
        if (y == 6) { p = ADR(); t += 3; wr(p, *R8[z]); }
        else if (z == 6) { p = ADR(); t += 3; *R8[y] = rd(p); }
        else PUT(y, GET(z));
        return;
    }
    if (op >= 0x80 && op < 0xC0) {
        if (z == 6) { p = ADR(); t += 3; v = rd(p); } else v = GET(z);
        alu(y, v);
        return;
    }
    switch (op) {
    case 0x00: break;
    case 0x08: v = a; a = a2; a2 = v; v = f; f = f2; f2 = v; break;
    case 0x10: o = im8(); t += 4; if (--b) { pc += o; t += 5; } break;
    case 0x18: o = im8(); pc += o; t += 8; break;
    case 0x20: case 0x28: case 0x30: case 0x38:
        o = im8(); t += 3; if (cond(y - 4)) { pc += o; t += 5; } break;
    case 0x01: w = im16(); b = w >> 8; c = w; t += 6; break;
    case 0x11: w = im16(); d = w >> 8; e = w; t += 6; break;
    case 0x21: p = im16(); SETHL(p); t += 6; break;
    case 0x31: sp = im16(); t += 6; break;
    case 0x09: p = add16(XHL, BC); SETHL(p); t += 7; break;
    case 0x19: p = add16(XHL, DE); SETHL(p); t += 7; break;
    case 0x29: p = add16(XHL, XHL); SETHL(p); t += 7; break;
    case 0x39: p = add16(XHL, sp); SETHL(p); t += 7; break;
    case 0x02: wr(BC, a); t += 3; break;
    case 0x12: wr(DE, a); t += 3; break;
    case 0x0A: a = rd(BC); t += 3; break;
    case 0x1A: a = rd(DE); t += 3; break;
    case 0x22: wr2(im16(), XHL); t += 12; break;
    case 0x2A: p = rd2(im16()); SETHL(p); t += 12; break;
    case 0x32: wr(im16(), a); t += 9; break;
    case 0x3A: a = rd(im16()); t += 9; break;
    case 0x03: if (!++c) b++; t += 2; break;
    case 0x13: if (!++e) d++; t += 2; break;
    case 0x23: p = XHL + 1; SETHL(p); t += 2; break;
    case 0x33: sp++; t += 2; break;
    case 0x0B: if (!c--) b--; t += 2; break;
    case 0x1B: if (!e--) d--; t += 2; break;
    case 0x2B: p = XHL - 1; SETHL(p); t += 2; break;
    case 0x3B: sp--; t += 2; break;
    case 0x34: p = ADR(); wr(p, inc(rd(p))); t += 7; break;
    case 0x35: p = ADR(); wr(p, dec(rd(p))); t += 7; break;
    case 0x36: p = ADR(); if (xy) t -= 3; wr(p, im8()); t += 6; break;
    case 0x04: case 0x0C: case 0x14: case 0x1C: case 0x24: case 0x2C: case 0x3C: v = inc(GET(y)); PUT(y, v); break;
    case 0x05: case 0x0D: case 0x15: case 0x1D: case 0x25: case 0x2D: case 0x3D: v = dec(GET(y)); PUT(y, v); break;
    case 0x06: case 0x0E: case 0x16: case 0x1E: case 0x26: case 0x2E: case 0x3E: v = im8(); PUT(y, v); t += 3; break;
    case 0x07: a = a << 1 | a >> 7; f = (f & (S_ | Z_ | P_)) | (a & 1); break;
    case 0x0F: f = (f & (S_ | Z_ | P_)) | (a & 1); a = a >> 1 | a << 7; break;
    case 0x17: v = a >> 7; a = a << 1 | (f & 1); f = (f & (S_ | Z_ | P_)) | v; break;
    case 0x1F: v = a & 1; a = a >> 1 | (f & 1) << 7; f = (f & (S_ | Z_ | P_)) | v; break;
    case 0x27: { uint8_t k = 0, cy = f & 1;
        if ((f & H_) || (a & 15) > 9) k = 6;
        if (cy || a > 0x99) { k |= 0x60; cy = 1; }
        v = f & N_ ? a - k : a + k;
        f = SZ(v) | par(v) | (f & N_) | cy | ((a ^ v) & H_); a = v; break; }
    case 0x2F: a = ~a; f |= H_ | N_; break;
    case 0x37: f = (f & (S_ | Z_ | P_)) | 1; break;
    case 0x3F: f = (f & (S_ | Z_ | P_)) | (f & 1 ? H_ : 1); break;
    case 0xC0: case 0xC8: case 0xD0: case 0xD8: case 0xE0: case 0xE8: case 0xF0: case 0xF8:
        t += 1; if (cond(y)) { pc = pop(); t += 6; } break;
    case 0xC9: pc = pop(); t += 6; break;
    case 0xC2: case 0xCA: case 0xD2: case 0xDA: case 0xE2: case 0xEA: case 0xF2: case 0xFA:
        p = im16(); t += 6; if (cond(y)) pc = p; break;
    case 0xC3: pc = im16(); t += 6; break;
    case 0xC4: case 0xCC: case 0xD4: case 0xDC: case 0xE4: case 0xEC: case 0xF4: case 0xFC:
        p = im16(); t += 6; if (cond(y)) { push(pc); pc = p; t += 7; } break;
    case 0xCD: p = im16(); push(pc); pc = p; t += 13; break;
    case 0xC1: p = pop(); b = p >> 8; c = p; t += 6; break;
    case 0xD1: p = pop(); d = p >> 8; e = p; t += 6; break;
    case 0xE1: p = pop(); SETHL(p); t += 6; break;
    case 0xF1: p = pop(); a = p >> 8; f = p; t += 6; break;
    case 0xC5: push(BC); t += 7; break;
    case 0xD5: push(DE); t += 7; break;
    case 0xE5: push(XHL); t += 7; break;
    case 0xF5: push(a << 8 | f); t += 7; break;
    case 0xC6: case 0xCE: case 0xD6: case 0xDE: case 0xE6: case 0xEE: case 0xF6: case 0xFE: alu(y, im8()); t += 3; break;
    case 0xC7: case 0xCF: case 0xD7: case 0xDF: case 0xE7: case 0xEF: case 0xF7: case 0xFF: push(pc); pc = op & 0x38; t += 7; break;
    case 0xD3: v = im8(); t += 7; out(a << 8 | v, a); break;
    case 0xDB: v = im8(); t += 7; a = in(a << 8 | v); break;
    case 0xD9: v = b; b = b2; b2 = v; v = c; c = c2; c2 = v; v = d; d = d2; d2 = v; v = e; e = e2; e2 = v;
        v = h; h = h2; h2 = v; v = l; l = l2; l2 = v; break;
    case 0xE3: p = rd2(sp); wr2(sp, XHL); SETHL(p); t += 15; break;
    case 0xEB: v = d; d = h; h = v; v = e; e = l; l = v; break;
    case 0xE9: pc = XHL; break;
    case 0xF9: sp = XHL; t += 2; break;
    case 0xF3: iff = 0; break;
    case 0xFB: iff = 2; break;                 /* 2: not until the next instruction is done */
    case 0xDD: step(&ix); break;
    case 0xFD: step(&iy); break;
    case 0xCB:
        if (xy) { o = im8(); p = *xy + o; op = im8(); v = rd(p); t += 12; }
        else { op = im8(); t += 4; p = HL; if ((op & 7) == 6) { v = rd(p); t += 4; } else v = *R8[op & 7]; }
        y = op >> 3 & 7; z = op & 7;
        if (op >> 6 == 1) { f = (f & 1) | H_ | (v >> y & 1 ? 0 : Z_ | P_) | (y == 7 ? v & 0x80 : 0); break; }
        if (op >> 6 == 0) v = rot(y, v); else if (op >> 6 == 2) v &= ~(1 << y); else v |= 1 << y;
        if (xy || z == 6) { wr(p, v); t += 3; }
        if (z != 6) *R8[z] = v;
        break;
    case 0xED:
        op = im8(); t += 4; y = op >> 3 & 7;
        switch (op) {
        case 0x42: case 0x52: case 0x62: case 0x72: case 0x4A: case 0x5A: case 0x6A: case 0x7A: {
            uint16_t q = y >> 1 == 0 ? BC : y >> 1 == 1 ? DE : y >> 1 == 2 ? HL : sp, x = HL; uint32_t r;
            if (y & 1) { r = x + q + (f & 1); f = ((x ^ r) & (q ^ r) & 0x8000 ? P_ : 0); }
            else { r = x - q - (f & 1); f = N_ | ((x ^ q) & (x ^ r) & 0x8000 ? P_ : 0); }
            f |= (r >> 16 & 1) | (r >> 8 & 0x80) | (r & 0xFFFF ? 0 : Z_) | (((x ^ q ^ r) >> 8) & H_);
            h = r >> 8; l = r; t += 7; break; }
        case 0x43: wr2(im16(), BC); t += 12; break;
        case 0x53: wr2(im16(), DE); t += 12; break;
        case 0x63: wr2(im16(), HL); t += 12; break;
        case 0x73: wr2(im16(), sp); t += 12; break;
        case 0x4B: p = rd2(im16()); b = p >> 8; c = p; t += 12; break;
        case 0x5B: p = rd2(im16()); d = p >> 8; e = p; t += 12; break;
        case 0x6B: p = rd2(im16()); h = p >> 8; l = p; t += 12; break;
        case 0x7B: sp = rd2(im16()); t += 12; break;
        case 0x44: v = a; a = 0; alu(2, v); break;
        case 0x45: case 0x4D: pc = pop(); t += 6; break;
        case 0x46: im = 0; break;
        case 0x56: im = 1; break;
        case 0x5E: im = 2; break;
        case 0x47: i_reg = a; t += 1; break;
        case 0x4F: t += 1; break;
        case 0x57: a = i_reg; t += 1; break;
        case 0x5F: rnd_pc[rnd_n & 0xFFFFF] = pc; a = rnd[rnd_n++ & 0xFFFFF]; f = (f & 1) | SZ(a); t += 1; break;
        case 0xB0: case 0xA0: case 0xB8: case 0xA8: {
            int s = op & 8 ? -1 : 1; uint16_t q = DE, n = BC; p = HL;
            wr(q, rd(p)); p += s; q += s; n--; h = p >> 8; l = p; d = q >> 8; e = q; b = n >> 8; c = n;
            f = (f & (S_ | Z_ | C_)) | (n ? P_ : 0); t += 8;
            if ((op & 16) && n) { pc -= 2; t += 5; } break; }
        default: if ((op & 0xC7) == 0x40) { v = in(BC); if (y != 6) *R8[y] = v; f = (f & 1) | SZ(v) | par(v); t += 4; }
                 else if ((op & 0xC7) == 0x41) { out(BC, y == 6 ? 0 : *R8[y]); t += 4; }
                 break;
        }
        break;
    }
}

/* Returns 1 at a stop address (before its instruction), 0 when the time is up.
 * It always does at least one instruction. */
int run(uint64_t limit)
{
    uint64_t end = t + limit;
    int first = 1;
    while (t < end) {
        if (t >= next_int) {
            if (iff == 1 && t < next_int + 32) {
                iff = 0; ints++;
                if (halted) { halted = 0; pc++; }
                push(pc); pc = im == 2 ? rd2(i_reg << 8 | 0xFF) : 0x38; t += 19;
            } else if (t >= next_int + 32)
                lost++;
            else goto go;
            next_int += frame_t;
        }
go:
        if (!first && stops[pc]) return 1;
        first = 0;
        if (iff == 2) { iff = 1; step(0); if (iff == 2) iff = 1; }
        else if (halted) t += 4;
        else step(0);
    }
    return 0;
}
