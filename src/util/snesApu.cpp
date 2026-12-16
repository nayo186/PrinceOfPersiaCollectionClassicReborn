#include "util/snesApu.h"

#include <algorithm>
#include <cmath>

namespace util {

namespace {

enum : uint8_t { FlagC = 0x01, FlagZ = 0x02, FlagI = 0x04, FlagH = 0x08, FlagB = 0x10, FlagP = 0x20, FlagV = 0x40, FlagN = 0x80 };

// The cycles of each instruction (a taken branch adds 2)
constexpr uint8_t kCycles[256] = {
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 4, 6, 8,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 6, 5, 2, 2, 4, 6,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 4, 5, 4,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 6, 5, 2, 2, 3, 8,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 4, 6, 6,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 4, 5, 2, 2, 4, 3,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 4, 5, 5,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 3, 6,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 2, 4, 5,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 12, 5,
    3, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 2, 4, 4,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 3, 4,
    3, 8, 4, 5, 4, 5, 4, 7, 2, 5, 6, 4, 5, 2, 4, 9,
    2, 8, 4, 5, 5, 6, 6, 7, 4, 5, 5, 5, 2, 2, 6, 3,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 4, 5, 3, 4, 3, 4, 3,
    2, 8, 4, 5, 4, 5, 5, 6, 3, 4, 5, 4, 2, 2, 4, 3,
};

// The envelope rates: every how many samples a step, and the offset
constexpr int kRatePeriod[32] = {
    0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80,
    64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1,
};
constexpr int kRateOffset[32] = {
    0, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536,
    0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0,
};

// The DSP registers
enum : uint8_t {
    VolL = 0, VolR = 1, PitchL = 2, PitchH = 3, Srcn = 4, Adsr1 = 5, Adsr2 = 6, Gain = 7, Envx = 8, Outx = 9,
    Mvoll = 0x0c, Mvolr = 0x1c, Evoll = 0x2c, Evolr = 0x3c, Kon = 0x4c, Koff = 0x5c, Flg = 0x6c, Endx = 0x7c,
    Efb = 0x0d, Pmon = 0x2d, Non = 0x3d, Eon = 0x4d, Dir = 0x5d, Esa = 0x6d, Edl = 0x7d,
};

int clamp16(int v) { return std::clamp(v, -32768, 32767); }

// The weights of the 4 samples around a point (a bell curve, the console's
// smoothing), for 256 fractions
struct Smoothing {
    int w[256][4];
    Smoothing()
    {
        for (int f = 0; f < 256; ++f) {
            const double t = f / 256.0;
            double g[4], sum = 0;
            for (int k = 0; k < 4; ++k) {
                const double d = (k - 1) - t;   // sample k against the point (between 1 and 2)
                g[k] = std::exp(-d * d / (2 * 0.63 * 0.63));
                sum += g[k];
            }
            for (int k = 0; k < 4; ++k)
                w[f][k] = int(std::lround(g[k] / sum * 2048));
        }
    }
};
const Smoothing kSmoothing;

} // namespace

void SnesApu::reset()
{
    ram_.fill(0);
    a_ = x_ = y_ = 0;
    sp_ = 0xef;
    psw_ = 0x02;
    pc_ = 0;
    stopped_ = true;
    in_.fill(0);
    out_.fill(0);
    control_ = 0;
    dspAddress_ = 0;
    timerTarget_.fill(0);
    timerCounter_.fill(0);
    timerStage_.fill(0);
    timerDivider_.fill(0);
    cycleRemainder_ = 0;
    sampleClock_ = 0;
    dsp_.fill(0);
    dsp_[Flg] = 0xe0;
    voices_ = {};
    counter_ = 0;
    noise_ = 0x4000;
    echoOffset_ = echoLength_ = 0;
    echoHistory_ = {};
    echoHistoryPos_ = 0;
    konPending_ = 0;
    everyOther_ = false;
    samples_.clear();
}

void SnesApu::start(uint16_t pc)
{
    pc_ = pc;
    sp_ = 0xef;
    psw_ = 0x02;
    stopped_ = false;
}

std::vector<int16_t> SnesApu::takeSamples()
{
    std::vector<int16_t> out;
    out.swap(samples_);
    return out;
}

// ---------------------------------------------------------------- memory

uint8_t SnesApu::read(uint16_t address)
{
    if (address >= 0xf0 && address <= 0xff) {
        switch (address) {
        case 0xf2: return dspAddress_;
        case 0xf3: return dspRead(dspAddress_ & 0x7f);
        case 0xf4: case 0xf5: case 0xf6: case 0xf7: return in_[address - 0xf4];
        case 0xfd: case 0xfe: case 0xff: {
            const size_t t = size_t(address - 0xfd);
            const uint8_t v = timerCounter_[t] & 0x0f;
            timerCounter_[t] = 0;
            return v;
        }
        case 0xf8: case 0xf9: return ram_[address];
        default: return 0;
        }
    }
    return ram_[address];
}

void SnesApu::write(uint16_t address, uint8_t value)
{
    if (address >= 0xf0 && address <= 0xff) {
        switch (address) {
        case 0xf1:
            for (int t = 0; t < 3; ++t)
                if ((value & (1 << t)) && !(control_ & (1 << t))) {
                    timerStage_[size_t(t)] = 0;
                    timerCounter_[size_t(t)] = 0;
                }
            if (value & 0x10) in_[0] = in_[1] = 0;
            if (value & 0x20) in_[2] = in_[3] = 0;
            control_ = value;
            break;
        case 0xf2: dspAddress_ = value; break;
        case 0xf3: if (dspAddress_ < 0x80) dspWrite(dspAddress_, value); break;
        case 0xf4: case 0xf5: case 0xf6: case 0xf7: out_[address - 0xf4] = value; break;
        case 0xfa: case 0xfb: case 0xfc: timerTarget_[address - 0xfa] = value; break;
        default: break;
        }
    }
    ram_[address] = value;
}

uint16_t SnesApu::readDpWord(uint8_t address)
{
    return uint16_t(readDp(address) | (readDp(uint8_t(address + 1)) << 8));
}

uint16_t SnesApu::fetchWord()
{
    const uint8_t lo = fetch();
    return uint16_t(lo | (fetch() << 8));
}

void SnesApu::setNZ(uint8_t v)
{
    psw_ = uint8_t((psw_ & ~(FlagN | FlagZ)) | (v & 0x80) | (v ? 0 : FlagZ));
}

// ---------------------------------------------------------------- timing

void SnesApu::tickTimers(int cycles)
{
    static constexpr int kDivider[3] = {128, 128, 16};
    for (int t = 0; t < 3; ++t) {
        timerDivider_[size_t(t)] += cycles;
        while (timerDivider_[size_t(t)] >= kDivider[t]) {
            timerDivider_[size_t(t)] -= kDivider[t];
            if (!(control_ & (1 << t)))
                continue;
            ++timerStage_[size_t(t)];
            if (timerStage_[size_t(t)] == timerTarget_[size_t(t)] || (timerTarget_[size_t(t)] == 0 && timerStage_[size_t(t)] == 0)) {
                timerStage_[size_t(t)] = 0;
                timerCounter_[size_t(t)] = uint8_t((timerCounter_[size_t(t)] + 1) & 0x0f);
            }
        }
    }
}

void SnesApu::run(int cycles)
{
    cycleRemainder_ += cycles;
    while (cycleRemainder_ > 0) {
        const int used = stopped_ ? 2 : step();
        cycleRemainder_ -= used;
        tickTimers(used);
        sampleClock_ += used;
        while (sampleClock_ >= 32) {
            sampleClock_ -= 32;
            dspSample();
        }
    }
}

// ---------------------------------------------------------------- processor

int SnesApu::step()
{
    const uint8_t op = fetch();
    int cycles = kCycles[op];
    auto dp = [&]() { return uint16_t(dpBase() | fetch()); };
    auto dpx = [&]() { return uint16_t(dpBase() | uint8_t(fetch() + x_)); };
    auto dpy = [&]() { return uint16_t(dpBase() | uint8_t(fetch() + y_)); };
    auto abs = [&]() { return fetchWord(); };
    auto absx = [&]() { return uint16_t(fetchWord() + x_); };
    auto absy = [&]() { return uint16_t(fetchWord() + y_); };
    auto indX = [&]() { return uint16_t(dpBase() | x_); };
    auto indY = [&]() { return uint16_t(dpBase() | y_); };
    auto idx = [&]() { const uint8_t d = uint8_t(fetch() + x_); return readDpWord(d); };
    auto idy = [&]() { const uint8_t d = fetch(); return uint16_t(readDpWord(d) + y_); };
    auto branch = [&](bool taken) {
        const int8_t rel = int8_t(fetch());
        if (taken) {
            pc_ = uint16_t(pc_ + rel);
            cycles += 2;
        }
    };
    auto adc = [&](uint8_t a, uint8_t b) {
        const int r = a + b + (psw_ & FlagC);
        psw_ &= uint8_t(~(FlagV | FlagH | FlagC));
        if (~(a ^ b) & (a ^ r) & 0x80) psw_ |= FlagV;
        if ((a ^ b ^ r) & 0x10) psw_ |= FlagH;
        if (r > 0xff) psw_ |= FlagC;
        setNZ(uint8_t(r));
        return uint8_t(r);
    };
    auto cmp = [&](uint8_t a, uint8_t b) {
        const int r = a - b;
        psw_ = uint8_t((psw_ & ~FlagC) | (r >= 0 ? FlagC : 0));
        setNZ(uint8_t(r));
    };
    // the 6 operations of the first rows: OR, AND, EOR, CMP, ADC, SBC
    auto alu = [&](int kind, uint8_t a, uint8_t b) -> uint8_t {
        switch (kind) {
        case 0: a |= b; setNZ(a); return a;
        case 1: a &= b; setNZ(a); return a;
        case 2: a ^= b; setNZ(a); return a;
        case 3: cmp(a, b); return a;
        case 4: return adc(a, b);
        default: return adc(a, uint8_t(~b));
        }
    };
    // the shifts and counts of columns B and C: ASL, ROL, LSR, ROR, DEC, INC
    auto shift = [&](int kind, uint8_t v) -> uint8_t {
        int c = psw_ & FlagC;
        switch (kind) {
        case 0: c = v >> 7; v = uint8_t(v << 1); break;
        case 1: { const int n = v >> 7; v = uint8_t((v << 1) | c); c = n; break; }
        case 2: c = v & 1; v = uint8_t(v >> 1); break;
        case 3: { const int n = v & 1; v = uint8_t((v >> 1) | (c << 7)); c = n; break; }
        case 4: --v; break;
        default: ++v; break;
        }
        if (kind < 4)
            psw_ = uint8_t((psw_ & ~FlagC) | c);
        setNZ(v);
        return v;
    };
    auto bitAddress = [&](uint16_t& address) {
        const uint16_t w = fetchWord();
        address = w & 0x1fff;
        return w >> 13;
    };
    auto call = [&](uint16_t target) {
        push(uint8_t(pc_ >> 8));
        push(uint8_t(pc_));
        pc_ = target;
    };

    const int hi = op >> 4, lo = op & 0x0f;

    // the operations with A and memory (rows 0-B, columns 4-9)
    if (hi < 0x0c && lo >= 4 && lo <= 9) {
        const int kind = hi >> 1;
        const bool odd = hi & 1;
        switch (lo) {
        case 4: { const uint16_t ad = odd ? dpx() : dp(); a_ = alu(kind, a_, read(ad)); return cycles; }
        case 5: { const uint16_t ad = odd ? absx() : abs(); a_ = alu(kind, a_, read(ad)); return cycles; }
        case 6: { const uint16_t ad = odd ? absy() : indX(); a_ = alu(kind, a_, read(ad)); return cycles; }
        case 7: { const uint16_t ad = odd ? idy() : idx(); a_ = alu(kind, a_, read(ad)); return cycles; }
        case 8:
            if (!odd) {
                a_ = alu(kind, a_, fetch());
            } else {
                const uint8_t imm = fetch();
                const uint16_t ad = dp();
                const uint8_t r = alu(kind, read(ad), imm);
                if (kind != 3) write(ad, r);
            }
            return cycles;
        default:
            if (!odd) {
                const uint8_t src = read(dp());
                const uint16_t ad = dp();
                const uint8_t r = alu(kind, read(ad), src);
                if (kind != 3) write(ad, r);
            } else {
                const uint8_t src = read(indY());
                const uint16_t ad = indX();
                const uint8_t r = alu(kind, read(ad), src);
                if (kind != 3) write(ad, r);
            }
            return cycles;
        }
    }
    // the shifts and counts (rows 0-B, columns B and C)
    if (hi < 0x0c && (lo == 0x0b || lo == 0x0c)) {
        const int kind = hi >> 1;
        const bool odd = hi & 1;
        if (lo == 0x0c && odd) {
            a_ = shift(kind, a_);
        } else {
            const uint16_t ad = lo == 0x0b ? (odd ? dpx() : dp()) : abs();
            write(ad, shift(kind, read(ad)));
        }
        return cycles;
    }
    if (lo == 0x01) {   // TCALL n
        const uint16_t v = uint16_t(0xffde - hi * 2);
        call(uint16_t(read(v) | (read(uint16_t(v + 1)) << 8)));
        return cycles;
    }
    if (lo == 0x02) {   // SET1 / CLR1 d.n
        const uint16_t ad = dp();
        const uint8_t bit = uint8_t(1 << (hi >> 1));
        write(ad, (hi & 1) ? uint8_t(read(ad) & ~bit) : uint8_t(read(ad) | bit));
        return cycles;
    }
    if (lo == 0x03) {   // BBS / BBC d.n, r
        const uint8_t v = read(dp());
        const bool set = v & (1 << (hi >> 1));
        branch((hi & 1) ? !set : set);
        return cycles;
    }

    switch (op) {
    // column 0: branches and flags
    case 0x00: break;
    case 0x10: branch(!(psw_ & FlagN)); break;
    case 0x20: psw_ &= uint8_t(~FlagP); break;
    case 0x30: branch(psw_ & FlagN); break;
    case 0x40: psw_ |= FlagP; break;
    case 0x50: branch(!(psw_ & FlagV)); break;
    case 0x60: psw_ &= uint8_t(~FlagC); break;
    case 0x70: branch(psw_ & FlagV); break;
    case 0x80: psw_ |= FlagC; break;
    case 0x90: branch(!(psw_ & FlagC)); break;
    case 0xa0: psw_ |= FlagI; break;
    case 0xb0: branch(psw_ & FlagC); break;
    case 0xc0: psw_ &= uint8_t(~FlagI); break;
    case 0xd0: branch(!(psw_ & FlagZ)); break;
    case 0xe0: psw_ &= uint8_t(~(FlagV | FlagH)); break;
    case 0xf0: branch(psw_ & FlagZ); break;

    // moves of A, X, Y with memory
    case 0xc4: write(dp(), a_); break;
    case 0xd4: write(dpx(), a_); break;
    case 0xc5: write(abs(), a_); break;
    case 0xd5: write(absx(), a_); break;
    case 0xc6: write(indX(), a_); break;
    case 0xd6: write(absy(), a_); break;
    case 0xc7: write(idx(), a_); break;
    case 0xd7: write(idy(), a_); break;
    case 0xe4: a_ = read(dp()); setNZ(a_); break;
    case 0xf4: a_ = read(dpx()); setNZ(a_); break;
    case 0xe5: a_ = read(abs()); setNZ(a_); break;
    case 0xf5: a_ = read(absx()); setNZ(a_); break;
    case 0xe6: a_ = read(indX()); setNZ(a_); break;
    case 0xf6: a_ = read(absy()); setNZ(a_); break;
    case 0xe7: a_ = read(idx()); setNZ(a_); break;
    case 0xf7: a_ = read(idy()); setNZ(a_); break;
    case 0xc8: cmp(x_, fetch()); break;
    case 0xd8: write(dp(), x_); break;
    case 0xe8: a_ = fetch(); setNZ(a_); break;
    case 0xf8: x_ = read(dp()); setNZ(x_); break;
    case 0xc9: write(abs(), x_); break;
    case 0xd9: write(dpy(), x_); break;
    case 0xe9: x_ = read(abs()); setNZ(x_); break;
    case 0xf9: x_ = read(dpy()); setNZ(x_); break;
    case 0xcb: write(dp(), y_); break;
    case 0xdb: write(dpx(), y_); break;
    case 0xeb: y_ = read(dp()); setNZ(y_); break;
    case 0xfb: y_ = read(dpx()); setNZ(y_); break;
    case 0xcc: write(abs(), y_); break;
    case 0xdc: --y_; setNZ(y_); break;
    case 0xec: y_ = read(abs()); setNZ(y_); break;
    case 0xfc: ++y_; setNZ(y_); break;
    case 0x8f: { const uint8_t imm = fetch(); write(dp(), imm); break; }
    case 0xfa: { const uint8_t v = read(dp()); write(dp(), v); break; }
    case 0xaf: write(indX(), a_); ++x_; break;
    case 0xbf: a_ = read(indX()); ++x_; setNZ(a_); break;

    // column D: registers and the stack
    case 0x0d: push(psw_); break;
    case 0x1d: --x_; setNZ(x_); break;
    case 0x2d: push(a_); break;
    case 0x3d: ++x_; setNZ(x_); break;
    case 0x4d: push(x_); break;
    case 0x5d: x_ = a_; setNZ(x_); break;
    case 0x6d: push(y_); break;
    case 0x7d: a_ = x_; setNZ(a_); break;
    case 0x8d: y_ = fetch(); setNZ(y_); break;
    case 0x9d: x_ = sp_; setNZ(x_); break;
    case 0xad: cmp(y_, fetch()); break;
    case 0xbd: sp_ = x_; break;
    case 0xcd: x_ = fetch(); setNZ(x_); break;
    case 0xdd: a_ = y_; setNZ(a_); break;
    case 0xed: psw_ ^= FlagC; break;
    case 0xfd: y_ = a_; setNZ(y_); break;

    // column E
    case 0x0e: case 0x4e: {   // TSET1 / TCLR1 !a
        const uint16_t ad = abs();
        const uint8_t v = read(ad);
        setNZ(uint8_t(a_ - v));
        write(ad, op == 0x0e ? uint8_t(v | a_) : uint8_t(v & ~a_));
        break;
    }
    case 0x1e: cmp(x_, read(abs())); break;
    case 0x3e: cmp(x_, read(dp())); break;
    case 0x5e: cmp(y_, read(abs())); break;
    case 0x7e: cmp(y_, read(dp())); break;
    case 0x2e: { const uint8_t v = read(dp()); branch(a_ != v); break; }
    case 0xde: { const uint8_t v = read(dpx()); branch(a_ != v); break; }
    case 0x6e: { const uint16_t ad = dp(); const uint8_t v = uint8_t(read(ad) - 1); write(ad, v); branch(v != 0); break; }
    case 0xfe: --y_; branch(y_ != 0); break;
    case 0x8e: psw_ = pop(); break;
    case 0xae: a_ = pop(); break;
    case 0xce: x_ = pop(); break;
    case 0xee: y_ = pop(); break;
    case 0x9e: {   // DIV YA, X
        const unsigned ya = unsigned(y_) << 8 | a_;
        psw_ &= uint8_t(~(FlagV | FlagH));
        if (y_ >= x_) psw_ |= FlagV;
        if ((y_ & 15) >= (x_ & 15)) psw_ |= FlagH;
        if (y_ < (x_ << 1)) {
            a_ = uint8_t(ya / x_);
            y_ = uint8_t(ya % x_);
        } else {
            a_ = uint8_t(255 - (ya - (unsigned(x_) << 9)) / (256 - x_));
            y_ = uint8_t(x_ + (ya - (unsigned(x_) << 9)) % (256 - x_));
        }
        setNZ(a_);
        break;
    }
    case 0xbe: {   // DAS
        if (!(psw_ & FlagC) || a_ > 0x99) { a_ = uint8_t(a_ - 0x60); psw_ &= uint8_t(~FlagC); }
        if (!(psw_ & FlagH) || (a_ & 15) > 9) a_ = uint8_t(a_ - 6);
        setNZ(a_);
        break;
    }
    case 0xdf: {   // DAA
        if ((psw_ & FlagC) || a_ > 0x99) { a_ = uint8_t(a_ + 0x60); psw_ |= FlagC; }
        if ((psw_ & FlagH) || (a_ & 15) > 9) a_ = uint8_t(a_ + 6);
        setNZ(a_);
        break;
    }

    // column F
    case 0x0f: {   // BRK
        push(uint8_t(pc_ >> 8));
        push(uint8_t(pc_));
        push(psw_);
        psw_ = uint8_t((psw_ | FlagB) & ~FlagI);
        pc_ = uint16_t(read(0xffde) | (read(0xffdf) << 8));
        break;
    }
    case 0x1f: { const uint16_t ad = absx(); pc_ = uint16_t(read(ad) | (read(uint16_t(ad + 1)) << 8)); break; }
    case 0x2f: branch(true); break;
    case 0x3f: { const uint16_t t = abs(); call(t); break; }
    case 0x4f: { const uint8_t u = fetch(); call(uint16_t(0xff00 | u)); break; }
    case 0x5f: pc_ = abs(); break;
    case 0x6f: { const uint8_t l = pop(); pc_ = uint16_t(l | (pop() << 8)); break; }
    case 0x7f: { psw_ = pop(); const uint8_t l = pop(); pc_ = uint16_t(l | (pop() << 8)); break; }
    case 0x9f: a_ = uint8_t((a_ >> 4) | (a_ << 4)); setNZ(a_); break;
    case 0xcf: { const unsigned r = unsigned(y_) * a_; a_ = uint8_t(r); y_ = uint8_t(r >> 8); setNZ(y_); break; }
    case 0xef: case 0xff: stopped_ = true; break;

    // column A: bits and words
    case 0x0a: case 0x2a: case 0x4a: case 0x6a: case 0x8a: case 0xaa: {
        uint16_t ad;
        const int bit = bitAddress(ad);
        bool v = (read(ad) >> bit) & 1;
        if (op == 0x2a || op == 0x6a) v = !v;
        bool c = psw_ & FlagC;
        if (op == 0x0a || op == 0x2a) c = c || v;
        else if (op == 0x4a || op == 0x6a) c = c && v;
        else if (op == 0x8a) c = c != v;
        else c = v;
        psw_ = uint8_t((psw_ & ~FlagC) | (c ? FlagC : 0));
        break;
    }
    case 0xca: {   // MOV1 m.b, C
        uint16_t ad;
        const int bit = bitAddress(ad);
        const uint8_t v = read(ad);
        write(ad, (psw_ & FlagC) ? uint8_t(v | (1 << bit)) : uint8_t(v & ~(1 << bit)));
        break;
    }
    case 0xea: {   // NOT1 m.b
        uint16_t ad;
        const int bit = bitAddress(ad);
        write(ad, uint8_t(read(ad) ^ (1 << bit)));
        break;
    }
    case 0x1a: case 0x3a: {   // DECW / INCW d
        const uint8_t d = fetch();
        uint16_t v = readDpWord(d);
        v = uint16_t(op == 0x1a ? v - 1 : v + 1);
        writeDp(d, uint8_t(v));
        writeDp(uint8_t(d + 1), uint8_t(v >> 8));
        psw_ = uint8_t((psw_ & ~(FlagN | FlagZ)) | ((v & 0x8000) ? FlagN : 0) | (v ? 0 : FlagZ));
        break;
    }
    case 0x5a: case 0x7a: case 0x9a: {   // CMPW / ADDW / SUBW YA, d
        const uint16_t w = readDpWord(fetch());
        const unsigned ya = unsigned(y_) << 8 | a_;
        unsigned r;
        if (op == 0x7a) {
            r = ya + w;
            psw_ &= uint8_t(~(FlagV | FlagH | FlagC));
            if (~(ya ^ w) & (ya ^ r) & 0x8000) psw_ |= FlagV;
            if ((ya ^ w ^ r) & 0x1000) psw_ |= FlagH;
            if (r > 0xffff) psw_ |= FlagC;
        } else {
            r = ya - w;
            psw_ &= uint8_t(~FlagC);
            if (ya >= w) psw_ |= FlagC;
            if (op == 0x9a) {
                psw_ &= uint8_t(~(FlagV | FlagH));
                if ((ya ^ w) & (ya ^ r) & 0x8000) psw_ |= FlagV;
                if (!((ya ^ w ^ r) & 0x1000)) psw_ |= FlagH;
            }
        }
        r &= 0xffff;
        psw_ = uint8_t((psw_ & ~(FlagN | FlagZ)) | ((r & 0x8000) ? FlagN : 0) | (r ? 0 : FlagZ));
        if (op != 0x5a) {
            a_ = uint8_t(r);
            y_ = uint8_t(r >> 8);
        }
        break;
    }
    case 0xba: {   // MOVW YA, d
        const uint16_t w = readDpWord(fetch());
        a_ = uint8_t(w);
        y_ = uint8_t(w >> 8);
        psw_ = uint8_t((psw_ & ~(FlagN | FlagZ)) | ((w & 0x8000) ? FlagN : 0) | (w ? 0 : FlagZ));
        break;
    }
    case 0xda: {   // MOVW d, YA
        const uint8_t d = fetch();
        writeDp(d, a_);
        writeDp(uint8_t(d + 1), y_);
        break;
    }
    default: break;
    }
    return cycles;
}

// ---------------------------------------------------------------- sound mixer

uint8_t SnesApu::dspRead(uint8_t address)
{
    return dsp_[address];
}

void SnesApu::dspWrite(uint8_t address, uint8_t value)
{
    if (address == Endx) {
        dsp_[Endx] = 0;
        return;
    }
    dsp_[address] = value;
    if (address == Kon)
        konPending_ |= value;
}

bool SnesApu::rateTick(int rate) const
{
    if (rate == 0)
        return false;
    return (counter_ + kRateOffset[rate]) % kRatePeriod[rate] == 0;
}

void SnesApu::decodeBlock(Voice& v)
{
    const uint8_t header = ram_[v.blockAddress];
    const int shift = header >> 4, filter = (header >> 2) & 3;
    for (int i = 0; i < 16; ++i) {
        const uint8_t byte = ram_[uint16_t(v.blockAddress + 1 + i / 2)];
        int s = (i & 1) ? (byte & 0x0f) : (byte >> 4);
        if (s >= 8) s -= 16;
        if (shift <= 12)
            s = (s << shift) >> 1;
        else
            s = s < 0 ? -2048 : 0;
        const int p1 = v.brrPrev1, p2 = v.brrPrev2;
        switch (filter) {
        case 1: s += p1 + ((-p1) >> 4); break;
        case 2: s += (p1 << 1) + ((-(p1 + (p1 << 1))) >> 5) - p2 + (p2 >> 4); break;
        case 3: s += (p1 << 1) + ((-(p1 + (p1 << 2) + (p1 << 3))) >> 6) - p2 + ((p2 + (p2 << 1)) >> 4); break;
        default: break;
        }
        s = clamp16(s);
        s = int16_t(uint16_t(s << 1)) >> 1;   // kept in 15 bits
        v.brrPrev2 = int16_t(p1);
        v.brrPrev1 = int16_t(s);
        v.decoded[i] = int16_t(s << 1);
    }
}

void SnesApu::keyOn(int n)
{
    Voice& v = voices_[size_t(n)];
    const uint8_t* r = &dsp_[size_t(n * 16)];
    const uint16_t entry = uint16_t(dsp_[Dir] * 0x100 + r[Srcn] * 4);
    v.blockAddress = uint16_t(ram_[entry] | (ram_[uint16_t(entry + 1)] << 8));
    v.blockSample = 16;
    v.brrPrev1 = v.brrPrev2 = 0;
    for (int16_t& h : v.history) h = 0;
    v.pitchCounter = 0;
    v.envelope = 0;
    v.envelopeMode = 0;
    v.keyOnDelay = 5;
    v.endReached = false;
    dsp_[Endx] &= uint8_t(~(1 << n));
}

void SnesApu::updateEnvelope(int n)
{
    Voice& v = voices_[size_t(n)];
    const uint8_t* r = &dsp_[size_t(n * 16)];
    int env = v.envelope;
    if (v.envelopeMode == 3) {
        env -= 8;
        v.envelope = std::max(env, 0);
        return;
    }
    const uint8_t a1 = r[Adsr1], a2 = r[Adsr2];
    int rate;
    if (a1 & 0x80) {
        if (v.envelopeMode == 0) {
            rate = (a1 & 0x0f) * 2 + 1;
            if (rateTick(rate))
                env += rate == 31 ? 1024 : 32;
            if (env > 0x7ff) {
                env = 0x7ff;
                v.envelopeMode = 1;
            }
        } else if (v.envelopeMode == 1) {
            rate = ((a1 >> 4) & 7) * 2 + 16;
            if (rateTick(rate))
                env -= ((env - 1) >> 8) + 1;
            if ((env >> 8) == (a2 >> 5))
                v.envelopeMode = 2;
        } else {
            rate = a2 & 0x1f;
            if (rateTick(rate))
                env -= ((env - 1) >> 8) + 1;
        }
    } else {
        const uint8_t g = r[Gain];
        if (!(g & 0x80)) {
            env = (g & 0x7f) * 16;
        } else {
            rate = g & 0x1f;
            if (rateTick(rate)) {
                switch ((g >> 5) & 3) {
                case 0: env -= 32; break;
                case 1: env -= ((env - 1) >> 8) + 1; break;
                case 2: env += 32; break;
                default: env += env < 0x600 ? 32 : 8; break;
                }
            }
        }
    }
    v.envelope = std::clamp(env, 0, 0x7ff);
}

void SnesApu::dspSample()
{
    // the rates' counter
    counter_ = counter_ == 0 ? 0x77ff : counter_ - 1;

    // key on and off every other sample
    everyOther_ = !everyOther_;
    if (everyOther_) {
        for (int n = 0; n < 8; ++n)
            if (konPending_ & (1 << n))
                keyOn(n);
        konPending_ = 0;
        dsp_[Kon] = 0;
        for (int n = 0; n < 8; ++n)
            if (dsp_[Koff] & (1 << n))
                voices_[size_t(n)].envelopeMode = 3;
    }
    if (dsp_[Flg] & 0x80) {
        for (Voice& v : voices_) {
            v.envelopeMode = 3;
            v.envelope = 0;
        }
    }

    // the noise
    if (rateTick(dsp_[Flg] & 0x1f)) {
        const int feedback = (noise_ << 13) ^ (noise_ << 14);
        noise_ = (feedback & 0x4000) | (noise_ >> 1);
    }

    int mainL = 0, mainR = 0, echoL = 0, echoR = 0;
    int previousOutput = 0;
    for (int n = 0; n < 8; ++n) {
        Voice& v = voices_[size_t(n)];
        uint8_t* r = &dsp_[size_t(n * 16)];
        int pitch = (r[PitchL] | (r[PitchH] << 8)) & 0x3fff;
        if (n > 0 && (dsp_[Pmon] & (1 << n)))
            pitch += ((previousOutput >> 5) * pitch) >> 10;

        int output = 0;
        if (v.keyOnDelay > 0) {
            --v.keyOnDelay;
        } else {
            // the samples
            while (v.pitchCounter >= 0x1000 || v.blockSample == 16) {
                if (v.blockSample == 16) {
                    if (v.endReached) {
                        break;
                    }
                    decodeBlock(v);
                    v.blockSample = 0;
                }
                if (v.pitchCounter < 0x1000)
                    break;
                v.pitchCounter -= 0x1000;
                for (int k = 0; k < 3; ++k) v.history[k] = v.history[k + 1];
                v.history[3] = v.decoded[v.blockSample++];
                if (v.blockSample == 16) {
                    const uint8_t header = ram_[v.blockAddress];
                    if (header & 1) {
                        dsp_[Endx] |= uint8_t(1 << n);
                        if (header & 2) {
                            const uint16_t entry = uint16_t(dsp_[Dir] * 0x100 + r[Srcn] * 4);
                            v.blockAddress = uint16_t(ram_[uint16_t(entry + 2)] | (ram_[uint16_t(entry + 3)] << 8));
                        } else {
                            v.envelopeMode = 3;
                            v.envelope = 0;
                            v.endReached = true;
                        }
                    } else {
                        v.blockAddress = uint16_t(v.blockAddress + 9);
                    }
                }
            }
            int sample;
            if (dsp_[Non] & (1 << n)) {
                sample = int16_t(uint16_t(noise_ << 1));
            } else {
                const int* w = kSmoothing.w[(v.pitchCounter >> 4) & 0xff];
                sample = (v.history[0] * w[0] + v.history[1] * w[1] + v.history[2] * w[2] + v.history[3] * w[3]) >> 11;
                sample = clamp16(sample);
            }
            updateEnvelope(n);
            output = (sample * v.envelope) >> 11;
            v.pitchCounter += uint32_t(pitch);
        }
        v.output = output;
        previousOutput = output;
        r[Envx] = uint8_t(v.envelope >> 4);
        r[Outx] = uint8_t(output >> 8);

        int l = (output * int8_t(r[VolL])) >> 7;
        int rr = (output * int8_t(r[VolR])) >> 7;
        const int percent = groupPercent_[r[Srcn] >= groupSplit_ ? 1 : 0];
        if (percent != 100) {
            l = l * percent / 100;
            rr = rr * percent / 100;
        }
        mainL = clamp16(mainL + l);
        mainR = clamp16(mainR + rr);
        if (dsp_[Eon] & (1 << n)) {
            echoL = clamp16(echoL + l);
            echoR = clamp16(echoR + rr);
        }
    }

    // the echo
    const uint16_t echoAddress = uint16_t(dsp_[Esa] * 0x100 + echoOffset_);
    int fir[2];
    for (int c = 0; c < 2; ++c) {
        const uint16_t at = uint16_t(echoAddress + c * 2);
        const int16_t s = int16_t(ram_[at] | (ram_[uint16_t(at + 1)] << 8));
        echoHistory_[size_t(c)][size_t(echoHistoryPos_)] = s >> 1;
    }
    for (int c = 0; c < 2; ++c) {
        int sum = 0;
        for (int i = 0; i < 8; ++i) {
            const int h = echoHistory_[size_t(c)][size_t((echoHistoryPos_ + 1 + i) & 7)];
            sum += (h * int8_t(dsp_[size_t(i * 16 + 0x0f)])) >> 6;
        }
        fir[c] = clamp16(sum);
    }
    echoHistoryPos_ = (echoHistoryPos_ + 1) & 7;
    if (!(dsp_[Flg] & 0x20)) {
        const int in[2] = {echoL, echoR};
        for (int c = 0; c < 2; ++c) {
            const int w = clamp16(in[c] + ((fir[c] * int8_t(dsp_[Efb])) >> 7)) & ~1;
            const uint16_t at = uint16_t(echoAddress + c * 2);
            ram_[at] = uint8_t(w);
            ram_[uint16_t(at + 1)] = uint8_t(w >> 8);
        }
    }
    if (echoOffset_ == 0)
        echoLength_ = (dsp_[Edl] & 0x0f) * 0x800;
    echoOffset_ += 4;
    if (echoOffset_ >= echoLength_)
        echoOffset_ = 0;

    int outL = clamp16(((mainL * int8_t(dsp_[Mvoll])) >> 7) + ((fir[0] * int8_t(dsp_[Evoll])) >> 7));
    int outR = clamp16(((mainR * int8_t(dsp_[Mvolr])) >> 7) + ((fir[1] * int8_t(dsp_[Evolr])) >> 7));
    if (dsp_[Flg] & 0x40)
        outL = outR = 0;
    samples_.push_back(int16_t(outL));
    samples_.push_back(int16_t(outR));
}

} // namespace util
