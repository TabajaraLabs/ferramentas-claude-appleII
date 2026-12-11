// TK2000 emulator - headless command line harness (no SDL, no window)
// Part of the TK2000 emulator fork. GPL, see LICENSE. Original emulator: (c) 2024 FBLabs.
//
// Usage: tk2000cli [options], processed in the order given:
//   --run-ms N            run N milliseconds of emulated time (1 ms = ~1023 cycles)
//   --run-until "TEXT" N  run until TEXT appears in the printed output (max N ms)
//   --type "TEXT"         type TEXT on the keyboard ("\r" = RETURN); waits until it is all typed
//   --peek ADDR LEN       print LEN bytes starting at ADDR (hex)
//   --poke ADDR VAL       write a byte to RAM (hex)
//   --regs                print CPU registers
//   --screen FILE.ppm     save the 280x192 video frame
//   --dump-ram FILE       save the 64K RAM image
//   --disk-rom FILE       enable the Disk II interface with this 256-byte P5 boot ROM (resets)
//   --disk1/--disk2 FILE  insert a .dsk/.do/.po image (143360 bytes) in drive 1/2
//   --count-c1            print how many instructions ran in $C100-$C1FF
//   --reset               reset the machine
// Everything the program prints through COUT ($FDED) goes to stdout.
#include "pch.h"
#include "Bus.h"
#include "Cpu6502.h"
#include "Ram.h"
#include "Rom.h"
#include "Tape.h"
#include "Video.h"
#include "DiskII.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Minimal stand-ins for devices that need SDL in the GUI build.
class CHKeyboard final : public CDevice {
public:
	CHKeyboard(CBus& bus) {
		bus.addDevice(EDevices::KEYBOARD, this);
		bus.registerAddr(EDevices::KEYBOARD, 0xC000, 0xC01F);
		bus.registerAddr(EDevices::KEYBOARD, 0xC05E, 0xC05F);
	}
	byte read(const word, const uint64_t) override {
		if (mKbOut == 1 && mShift) return 1;
		byte r = ((mKbOutCtrl && mCtrl) ? 1 : 0);
		for (int l = 0; l < 8; l++) if (mKbOut & (1 << l)) r |= mMatrix[l];
		return r;
	}
	void write(const word addr, const byte data, const uint64_t) override {
		if (addr == 0xC05E) { mKbOutCtrl = false; return; }
		if (addr == 0xC05F) { mKbOutCtrl = true; return; }
		if ((addr & 0xF0) == 0x00) mKbOut = data;
	}
	void update(const uint64_t) override {}
	void reset() override { memset(mMatrix, 0, sizeof(mMatrix)); mCtrl = mShift = false; }
	void press(int row, int col) { mMatrix[row] |= 1 << col; }
	void releaseAll() { memset(mMatrix, 0, sizeof(mMatrix)); mShift = false; }
	void setShift(bool s) { mShift = s; }
	void setCtrl(bool c) { mCtrl = c; }
private:
	byte mMatrix[8]{ 0 };
	bool mCtrl{ false }, mShift{ false }, mKbOutCtrl{ false };
	byte mKbOut{ 0 };
};

class CHAudio final : public CDevice {	// speaker clicks are ignored
public:
	CHAudio(CBus& bus) { bus.addDevice(EDevices::AUDIO, this); bus.registerAddr(EDevices::AUDIO, 0xC030, 0xC03F); }
	byte read(const word, const uint64_t) override { return 0xFF; }
	void write(const word, const byte, const uint64_t) override {}
	void update(const uint64_t) override {}
	void reset() override {}
};

// Keyboard matrix position of a character (row = KBOUT bit, col = KBIN bit).
struct KeyPos { int row, col; bool shift; };
static bool keyFor(char c, KeyPos& k) {
	static const char* rows[8] = {   // col 1..5 of each row (col 0 holds the special keys)
		"BVCXZ", "GFDSA", "TREWQ", "54321", "67890", "YUIOP", "HJKL:", "NM,.?" };
	if (c >= 'a' && c <= 'z') c -= 32;
	for (int r = 0; r < 8; r++)
		for (int i = 0; i < 5; i++)
			if (rows[r][i] == c) { k = { r, i + 1, false }; return true; }
	static const struct { char ch; int r, c; } sh[] = { {'!',3,5},{';',6,5},{'\'',4,2},{'"',3,4},{'#',3,3},{'$',3,2},{'%',3,1},{'&',4,1},{'(',4,3},{')',4,4},
		{'=',5,4},{'-',5,3},{'+',5,5},{'*',4,5},{'^',6,3},{'@',6,4},{'/',7,5} };
	for (auto& e : sh) if (e.ch == c) { k = { e.r, e.c, true }; return true; }
	if (c == ' ')  { k = { 2, 0, false }; return true; }
	if (c == '\r') { k = { 7, 0, false }; return true; }
	return false;
}

struct Machine {
	CBus bus;
	CCpu6502 cpu{ bus };
	CRom rom{ bus };
	CRam ram{ bus };
	CVideo video{ bus, ram.data() };
	CTape tape{ bus, cpu };
	CHKeyboard kbd{ bus };
	CHAudio audio{ bus };
	CDiskII disk{ bus };
	std::string out;			// everything printed through COUT
	std::string pending;		// characters still to be typed
	uint64_t keyChangeAt{ 0 };
	bool keyDown{ false };
	uint64_t c1Count{ 0 };		// instructions executed in $C100-$C1FF
	uint64_t total{ 0 };
	bool trace{ false }, brkSeen{ false };
	bool coutS{ false };
	bool mliRingOnce{ false };
	bool zpDiff{ false }; byte zpSave[256];
	std::vector<int> logAt;
	int ringAt{ -1 };
	word lastPc{ 0 }; int recCmd{ -1 }; int recLeft{ 0 }; std::vector<word> recv;
	uint16_t lastPC{0}, prevPC{0};
	int watchAddr{ -1 }; int watchVal{ -1 }; int watchCount{ 0 };
	uint64_t lastCout{ 0 };
	bool mliLog{ false }; int mliRet{ -1 }; int mliCount{ 0 };
	#define RING_N 262144
	word ring[RING_N]{}; int ringPos{ 0 }; bool ringFull{ true }; word romLast{ 0 }; int ringShow{ 500 };
	void dumpRing() { std::vector<std::string> tok; bool inRom = false; word first = 0, last = 0; const int N = RING_N; for (int k = 0; k < N; k++) { word p = ring[(ringPos + k) & (N - 1)]; if (p >= 0xC000) { if (!inRom) { inRom = true; first = p; } last = p; } else { if (inRom) { char b[32]; snprintf(b, sizeof b, "[ROM %04X..%04X]", first, last); tok.push_back(b); inRom = false; } char b[8]; snprintf(b, sizeof b, "%04X", p); tok.push_back(b); } } if (inRom) { char b[32]; snprintf(b, sizeof b, "[ROM %04X..%04X]", first, last); tok.push_back(b); } printf("\nraw tail:"); for (int k = N - 700; k < N; k++) printf(" %04X", ring[(ringPos + k) & (N - 1)]); printf("\nlast PCs:"); size_t st = tok.size() > (size_t)ringShow ? tok.size() - ringShow : 0; for (size_t k = st; k < tok.size(); k++) printf(" %s", tok[k].c_str()); printf("\n"); }

	void reset() { bus.resetAll(); }

	void step() {
		if (cpu.getPC() == 0xFDED || cpu.getPC() == 0xFDF0) {	// COUT / COUT1 (BASIC.SYSTEM e outros trocam o CSW)
			if (cpu.getPC() == 0xFDF0 && cpu.getCumulativeCycles() - lastCout < 16) goto skipcout;
			lastCout = cpu.getCumulativeCycles();
			char c = cpu.getA() & 0x7F;
			if (c == 0x0D) c = '\n';
			if (coutS && c < 0x20 && c != 0x0D) printf("[CTL %02X@%04X S=%02X]", (unsigned)(cpu.getA() & 0xFF), (unsigned)cpu.getPC(), (unsigned)cpu.getS());
			if (c == '\n' || c >= 0x20) { out += c; putchar(c); if (coutS) printf("[%02X@%04X S=%02X]", (unsigned)(cpu.getA() & 0xFF), (unsigned)cpu.getPC(), (unsigned)cpu.getS()); }
		}
		skipcout:
		if ((cpu.getPC() & 0xFF00) == 0xC100) c1Count++;
		if (mliLog && cpu.getPC() == 0xBF00 && mliCount < 5000) { byte* r = ram.data(); int s = 0x100 + cpu.getS(); int ret = r[s + 1] | (r[s + 2] << 8); int p = r[(ret + 2) & 0xFFFF] | (r[(ret + 3) & 0xFFFF] << 8); printf("\nMLI z48=%02X cmd=%02X params=%04X [%02X %02X %02X %02X] from %04X", r[0x48], r[(ret + 1) & 0xFFFF], p, r[p], r[p + 1], r[p + 2], r[p + 3], ret); if (recCmd >= 0 && (int)r[(ret + 1) & 0xFFFF] == recCmd) { recLeft = 6000000; recv.clear(); } mliCount++; mliRet = (ret + 4) & 0xFFFF; memcpy(zpSave, r, 256); }
		if (recLeft > 0) { static bool lm = true; bool cm = rom.isRamMode(); if (cm != lm) { lm = cm; static int nt = 0; if (nt++ < 40) printf("\n[MODE->%s at prevPC=%04X now=%04X]", cm ? "RAM" : "ROM", (unsigned)lastPc, (unsigned)cpu.getPC()); } lastPc = cpu.getPC(); }
		if (recLeft > 0) { recv.push_back(cpu.getPC()); if (--recLeft == 0) { printf("\nREC first-seen PCs:"); std::vector<char> seen(65536, 0); int cnt = 0; for (word p : recv) if (!seen[p]) { seen[p] = 1; printf(" %04X", p); if (++cnt >= 1500) break; } printf("\n"); } }
		if (mliLog && mliRet >= 0 && cpu.getPC() == mliRet) { printf(" -> A=%02X C=%d z48=%02X", cpu.getA(), cpu.getFlags() & 1, ram.data()[0x48]); if (mliRingOnce) { mliRingOnce = false; int sv = ringShow; ringShow = 70; dumpRing(); ringShow = sv; }
			if (zpDiff) { byte* r2 = ram.data(); printf(" ZPdiff:"); for (int q = 0; q < 256; q++) if (r2[q] != zpSave[q]) printf(" %02X:%02X>%02X", q, zpSave[q], r2[q]); } mliRet = -1; }
		total++;
		for (int la : logAt) if (cpu.getPC() == la) { byte* r = ram.data(); int sp = 0x100 + cpu.getS(); printf("\n[log %04X A=%02X X=%02X Y=%02X S=%02X stack: %02X %02X %02X %02X %02X %02X]", la, cpu.getA(), cpu.getX(), cpu.getY(), cpu.getS(), r[(sp+1)&0x1FF], r[(sp+2)&0x1FF], r[(sp+3)&0x1FF], r[(sp+4)&0x1FF], r[(sp+5)&0x1FF], r[(sp+6)&0x1FF]); }
		if (watchAddr >= 0) { int v = ram.data()[watchAddr & 0xFFFF]; if (watchVal >= 0 && v != watchVal && watchCount < 100000) { watchCount++; printf("\nwatch %04X: %02X -> %02X; last PC=%04X (ring prev=%04X) S=%02X mode=%s", watchAddr, watchVal, v, lastPC, prevPC, cpu.getS(), rom.isRamMode() ? "RAM" : "ROM"); } watchVal = v; prevPC = lastPC; lastPC = cpu.getPC(); }
		if (trace) { ring[ringPos++ & (RING_N - 1)] = cpu.getPC(); if (ringAt >= 0 && cpu.getPC() == ringAt) { ringAt = -1; printf("\nreached; A=%02X X=%02X Y=%02X P=%02X S=%02X mode=%s exp=%d", cpu.getA(), cpu.getX(), cpu.getY(), cpu.getFlags(), cpu.getS(), rom.isRamMode() ? "RAM" : "ROM", rom.expReadActive()); dumpRing(); } if (!brkSeen && bus.readByte(cpu.getPC(), 0) == 0x00) { brkSeen = true; printf("\nBRK at %04X A=%02X X=%02X Y=%02X S=%02X", cpu.getPC(), cpu.getA(), cpu.getX(), cpu.getY(), cpu.getS()); dumpRing(); } }
		cpu.executeOpcode();
		uint64_t now = cpu.getCumulativeCycles();
		if (!pending.empty() && now >= keyChangeAt) {
			if (!keyDown) {
				KeyPos k;
				if (keyFor(pending[0], k)) { kbd.press(k.row, k.col); kbd.setShift(k.shift); }
				keyDown = true;
			} else {
				kbd.releaseAll();
				pending.erase(0, 1);
				keyDown = false;
			}
			keyChangeAt = now + 90000;	// ~90 ms per key state
		}
	}
	void runCycles(uint64_t n) { uint64_t end = cpu.getCumulativeCycles() + n; while (cpu.getCumulativeCycles() < end) step(); }
};

static std::string unescape(const char* s) {
	std::string r;
	for (; *s; s++) {
		if (s[0] == '\\' && s[1] == 'r') { r += '\r'; s++; }
		else if (s[0] == '\\' && s[1] == 'n') { r += '\r'; s++; }
		else r += *s;
	}
	return r;
}

int main(int argc, char** argv) {
	Machine m;
	m.reset();
	for (int i = 1; i < argc; i++) {
		std::string a = argv[i];
		if (a == "--run-ms" && i + 1 < argc) {
			m.runCycles((uint64_t)(atof(argv[++i]) * 1022.727));
		} else if (a == "--run-until" && i + 2 < argc) {
			std::string want = argv[++i];
			uint64_t maxc = (uint64_t)(atof(argv[++i]) * 1022.727), start = m.cpu.getCumulativeCycles();
			while (m.out.find(want) == std::string::npos && m.cpu.getCumulativeCycles() - start < maxc) m.step();
			if (m.out.find(want) == std::string::npos) { fprintf(stderr, "\n[timeout waiting for '%s']\n", want.c_str()); return 2; }
		} else if (a == "--type" && i + 1 < argc) {
			m.runCycles(150000); m.keyChangeAt = m.cpu.getCumulativeCycles(); m.pending += unescape(argv[++i]);
			while (!m.pending.empty()) m.step();
			m.runCycles(300000);
		} else if (a == "--peek" && i + 2 < argc) {
			unsigned addr = strtoul(argv[++i], nullptr, 16), len = strtoul(argv[++i], nullptr, 16);
			for (unsigned k = 0; k < len; k++) {
				if (k % 16 == 0) printf("\n%04X:", (addr + k) & 0xFFFF);
				printf(" %02X", m.bus.readByte((addr + k) & 0xFFFF, 0));
			}
			printf("\n");
		} else if (a == "--poke" && i + 2 < argc) {
			unsigned addr = strtoul(argv[++i], nullptr, 16), val = strtoul(argv[++i], nullptr, 16);
			m.ram.data()[addr & 0xFFFF] = (byte)val;
		} else if (a == "--regs") {
			printf("\nPC=%04X A=%02X X=%02X Y=%02X S=%02X P=%02X cycles=%llu rom=%s\n", m.cpu.getPC(), m.cpu.getA(), m.cpu.getX(),
				m.cpu.getY(), m.cpu.getS(), m.cpu.getFlags(), (unsigned long long)m.cpu.getCumulativeCycles(), m.rom.isRamMode() ? "RAM" : "ROM");
		} else if (a == "--screen" && i + 1 < argc) {
			FILE* f = fopen(argv[++i], "wb");
			SRGB* fb = m.video.getFrameBuffer();
			fprintf(f, "P6\n%d %d\n255\n", VIDEOWIDTH, VIDEOHEIGHT);
			fwrite(fb, 3, VIDEOWIDTH * VIDEOHEIGHT, f);
			fclose(f);
		} else if (a == "--dump-ram" && i + 1 < argc) {
			FILE* f = fopen(argv[++i], "wb"); fwrite(m.ram.data(), 1, 65536, f); fclose(f);
		} else if (a == "--count-c1") {
			printf("\ninstructions: total=%llu in $C100-$C1FF=%llu\n", (unsigned long long)m.total, (unsigned long long)m.c1Count);
		} else if (a == "--disk-rom" && i + 1 < argc) {
			if (!m.disk.loadBootRom(argv[++i])) { fprintf(stderr, "cannot read P5 ROM (256 bytes)\n"); return 1; }
			m.rom.setPageC1(m.disk.bootRom());
			m.reset();
		} else if ((a == "--disk1" || a == "--disk2") && i + 1 < argc) {
			if (!m.disk.insert(a == "--disk2" ? 1 : 0, argv[++i])) { fprintf(stderr, "cannot read disk image (need 143360 bytes)\n"); return 1; }
		} else if (a == "--trace") {
			m.trace = true;
		} else if (a == "--watch" && i + 1 < argc) {
			m.watchAddr = (int)strtoul(argv[++i], nullptr, 16);
		} else if (a == "--log-at" && i + 1 < argc) {
			m.logAt.push_back((int)strtoul(argv[++i], nullptr, 16));
		} else if (a == "--mli-ring") {
			m.mliRingOnce = true;
		} else if (a == "--zp-diff") {
			m.zpDiff = true;
		} else if (a == "--cout-s") {
			m.coutS = true;
		} else if (a == "--rec-cmd" && i + 1 < argc) {
			m.recCmd = (int)strtoul(argv[++i], nullptr, 16);
		} else if (a == "--ring-at" && i + 1 < argc) {
			m.ringAt = (int)strtoul(argv[++i], nullptr, 16);
		} else if (a == "--mli-log") {
			m.mliLog = true;
		} else if (a == "--ring") {
			m.dumpRing();
		} else if (a == "--dump-exp" && i + 1 < argc) {
			FILE* f = fopen(argv[++i], "wb"); if (f && m.rom.expData()) fwrite(m.rom.expData(), 1, 8 * 16384, f); if (f) fclose(f);
		} else if (a == "--ram128") {
			m.rom.enableExpansion();
		} else if (a == "--disk-selftest") {
			printf("disk round trip: %s\n", m.disk.roundTrip(0) ? "PASS" : "FAIL");
		} else if (a == "--reset") {
			m.reset();
		} else {
			fprintf(stderr, "unknown or incomplete option: %s\n", a.c_str());
			return 1;
		}
	}
	printf("\n");
	m.disk.flush();
	return 0;
}
