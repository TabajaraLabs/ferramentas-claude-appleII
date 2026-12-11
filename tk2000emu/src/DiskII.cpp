#include "pch.h"
#include "DiskII.h"
#include <cstdio>
#include <cstring>

static const byte tbl6[64] = {
	0x96,0x97,0x9A,0x9B,0x9D,0x9E,0x9F,0xA6,0xA7,0xAB,0xAC,0xAD,0xAE,0xAF,0xB2,0xB3,
	0xB4,0xB5,0xB6,0xB7,0xB9,0xBA,0xBB,0xBC,0xBD,0xBE,0xBF,0xCB,0xCD,0xCE,0xCF,0xD3,
	0xD6,0xD7,0xD9,0xDA,0xDB,0xDC,0xDD,0xDE,0xDF,0xE5,0xE6,0xE7,0xE9,0xEA,0xEB,0xEC,
	0xED,0xEE,0xEF,0xF2,0xF3,0xF4,0xF5,0xF6,0xF7,0xF9,0xFA,0xFB,0xFC,0xFD,0xFE,0xFF };
// physical sector -> sector position inside the image track
static const int skewDos[16] = { 0,7,14,6,13,5,12,4,11,3,10,2,9,1,8,15 };
static const int skewPro[16] = { 0,8,1,9,2,10,3,11,4,12,5,13,6,14,7,15 };

/*************************************************************************************************/
CDiskII::CDiskII(CBus& bus, int slot) {
	// The P5 boot ROM addresses the card relative to the slot it sits in: ROM at $Cn00, I/O at $C080+n*16
	bus.addDevice(EDevices::DISKII, this);
	word base = (word)(0xC080 + slot * 16);
	bus.registerAddr(EDevices::DISKII, base, base + 0x0F);
}

/*************************************************************************************************/
void CDiskII::reset() {
	mMotor = mQ6 = mQ7 = false;
	mCurDrive = 0;
}

/*************************************************************************************************/
bool CDiskII::loadBootRom(const char* fileName) {
	FILE* f = fopen(fileName, "rb");
	if (!f) return false;
	size_t n = fread(mBootRom, 1, 256, f);
	fclose(f);
	return n == 256;
}

/*************************************************************************************************/
bool CDiskII::insert(int drive, const char* fileName) {
	FILE* f = fopen(fileName, "rb");
	if (!f) return false;
	SDrive& d = mDrive[drive & 1];
	d.image.resize(35 * 16 * 256);
	size_t n = fread(d.image.data(), 1, d.image.size(), f);
	fclose(f);
	if (n != d.image.size()) { d.image.clear(); return false; }
	std::string name = fileName;
	d.prodosOrder = name.size() > 3 && (name.substr(name.size() - 3) == ".po" || name.substr(name.size() - 3) == ".PO");
	d.trackNo = -1;
	d.path = name;
	return true;
}

/*************************************************************************************************/
static void put44(std::vector<byte>& v, byte b) {
	v.push_back((b >> 1) | 0xAA);
	v.push_back(b | 0xAA);
}

void CDiskII::buildTrack(SDrive& d, int track) {
	std::vector<byte>& t = d.track;
	t.clear();
	for (int i = 0; i < 48; i++) t.push_back(0xFF);
	for (int ps = 0; ps < 16; ps++) {
		// address field
		t.push_back(0xD5); t.push_back(0xAA); t.push_back(0x96);
		put44(t, 254); put44(t, (byte)track); put44(t, (byte)ps); put44(t, (byte)(254 ^ track ^ ps));
		t.push_back(0xDE); t.push_back(0xAA); t.push_back(0xEB);
		for (int i = 0; i < 6; i++) t.push_back(0xFF);
		// data field: 6&2 encoding
		const byte* data = &d.image[(track * 16 + (d.prodosOrder ? skewPro[ps] : skewDos[ps])) * 256];
		byte v[342];
		for (int i = 0; i < 86; i++) {
			auto sw = [](byte b) { return (byte)(((b & 1) << 1) | ((b & 2) >> 1)); };
			byte a = sw(data[i]);
			a |= sw(data[i + 86]) << 2;
			if (i + 172 < 256) a |= sw(data[i + 172]) << 4;
			v[i] = a;				// auxiliary bits are sent from the last to the first
		}
		for (int i = 0; i < 256; i++) v[86 + i] = data[i] >> 2;
		t.push_back(0xD5); t.push_back(0xAA); t.push_back(0xAD);
		byte prev = 0;
		for (int i = 0; i < 342; i++) { t.push_back(tbl6[v[i] ^ prev]); prev = v[i]; }
		t.push_back(tbl6[prev]);
		t.push_back(0xDE); t.push_back(0xAA); t.push_back(0xEB);
		for (int i = 0; i < 27; i++) t.push_back(0xFF);
	}
	while ((int)t.size() < TRACKLEN) t.push_back(0xFF);
	d.trackNo = track;
}

/*************************************************************************************************/
void CDiskII::phase(int p, bool on) {
	if (!on) return;
	SDrive& d = mDrive[mCurDrive];
	int delta = (p - (d.halfTrack & 3)) & 3;
	if (delta == 1 && d.halfTrack < 68) d.halfTrack++;
	else if (delta == 3 && d.halfTrack > 0) d.halfTrack--;
}

/*************************************************************************************************/
void CDiskII::access(const word addr) {
	int off = addr & 0x0F;
	switch (off) {
	case 0x0: case 0x1: case 0x2: case 0x3: case 0x4: case 0x5: case 0x6: case 0x7:
		phase(off >> 1, off & 1); break;
	case 0x8: if (mMotor) flush(); mMotor = false; break;
	case 0x9: mMotor = true; break;
	case 0xA: mCurDrive = 0; break;
	case 0xB: mCurDrive = 1; break;
	case 0xC: mQ6 = false; break;
	case 0xD: mQ6 = true; break;
	case 0xE: mQ7 = false; break;
	case 0xF: mQ7 = true; break;
	}
}

/*************************************************************************************************/
byte CDiskII::nextNibble(const uint64_t cycles) {
	SDrive& d = mDrive[mCurDrive];
	if (d.image.empty()) return 0;
	int tr = d.halfTrack / 2;
	if (tr != d.trackNo) { if (d.dirty) { decodeTrack(d); } buildTrack(d, tr); }
	uint64_t pos = (cycles / 32) % TRACKLEN;
	byte b = d.track[pos];
	if (pos != mLastPos) { mLastPos = pos; return b; }
	return b & 0x7F;		// the same nibble was already read: data register not ready
}

/*************************************************************************************************/
byte CDiskII::read(const word addr, const uint64_t cycles) {
	access(addr);
	if (addr & 1) return 0;						// odd addresses: no data (write protect sensed as 0)
	if (!mQ6 && !mQ7 && mMotor) return nextNibble(cycles);
	return 0;
}

/*************************************************************************************************/
void CDiskII::write(const word addr, const byte data, const uint64_t cycles) {
	access(addr);
	// write mode: Q7=1 and Q6=1 loads the data latch; each loaded nibble lands on the current position of the track
	if (mQ7 && mQ6 && mMotor && !writeProtect && (data & 0x80)) {
		SDrive& d = mDrive[mCurDrive];
		if (d.image.empty()) return;
		int tr = d.halfTrack / 2;
		if (tr != d.trackNo) { if (d.dirty) decodeTrack(d); buildTrack(d, tr); }
		// Os nibbles de uma gravacao continua saem a cada 32 ciclos exatos no hardware; o programa garante a cadencia, entao
		// aqui os posicionamos em sequencia (sem depender do jitter de ciclos da CPU emulada).
		uint64_t pos;
		if (mWrCycle != 0 && cycles >= mWrCycle && cycles - mWrCycle < 64) pos = (mWrPos + 1) % TRACKLEN;
		else pos = (cycles / 32) % TRACKLEN;
		mWrPos = pos; mWrCycle = cycles;
		d.track[pos] = data;
		d.dirty = true;
	}
}

/*************************************************************************************************/
void CDiskII::decodeTrack(SDrive& d) {
	d.dirty = false;
	static byte inv[256];
	static bool init = false;
	if (!init) { memset(inv, 0xFF, sizeof inv); for (int i = 0; i < 64; i++) inv[tbl6[i]] = (byte)i; init = true; }
	const std::vector<byte>& t = d.track;
	const int N = TRACKLEN;
	auto at = [&](int i) { return t[i % N]; };
	auto un44 = [&](int i) { return (byte)(((at(i) << 1) | 1) & at(i + 1)); };
	for (int i = 0; i < N; i++) {
		if (at(i) != 0xD5 || at(i + 1) != 0xAA || at(i + 2) != 0x96) continue;
		int ps = un44(i + 7);
		if (ps > 15) continue;
		// search the data field header right after the address field
		int j = i + 14;
		int lim = j + 40, k = j;
		for (; k < lim; k++) if (at(k) == 0xD5 && at(k + 1) == 0xAA && at(k + 2) == 0xAD) break;
		if (k == lim) continue;
		k += 3;
		byte v[342], prev = 0;
		bool ok = true;
		for (int n = 0; n < 342; n++) {
			byte x = inv[at(k + n)];
			if (x == 0xFF) { ok = false; break; }
			prev ^= x; v[n] = prev;
		}
		if (!ok) continue;
		byte* dst = &d.image[(d.trackNo * 16 + (d.prodosOrder ? skewPro[ps] : skewDos[ps])) * 256];
		for (int n = 0; n < 256; n++) {
			byte a = (v[n % 86] >> (2 * (n / 86))) & 3;
			byte lo = (byte)(((a & 1) << 1) | ((a & 2) >> 1));
			dst[n] = (byte)((v[86 + n] << 2) | lo);
		}
	}
	saveImage(d);
}

/*************************************************************************************************/
void CDiskII::saveImage(SDrive& d) {
	if (d.path.empty()) return;
	FILE* f = fopen(d.path.c_str(), "wb");
	if (!f) return;
	fwrite(d.image.data(), 1, d.image.size(), f);
	fclose(f);
}

/*************************************************************************************************/
void CDiskII::flush() {
	for (auto& d : mDrive) if (d.dirty) decodeTrack(d);
}

/*************************************************************************************************/
bool CDiskII::roundTrip(int drive) {
	SDrive& d = mDrive[drive & 1];
	if (d.image.empty()) return false;
	std::vector<byte> orig = d.image;
	std::string keep = d.path; d.path.clear();		// do not touch the file
	for (int t = 0; t < 35; t++) { buildTrack(d, t); decodeTrack(d); }
	d.path = keep; d.trackNo = -1;
	bool same = (orig == d.image);
	return same;
}
