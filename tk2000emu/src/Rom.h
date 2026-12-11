#pragma once
#include "Common.h"
#include "Device.h"
#include "Bus.h"

// ROM/RAM selector of the TK2000 II 64K.
//   $C05A (read or write): ROM + I/O visible in $C000-$FFFF (default after power-on/reset)
//   $C05B (read or write): RAM visible in $C100-$FFFF ($C000-$C0FF always stays I/O)
// Source: TK-2000 II technical manual, chapters V and VII (registers RO and RA).
class CRom final : public CDevice {
public:
	CRom(CBus& bus);
	byte read(const word addr, const uint64_t cycles) override;
	void write(const word addr, const byte data, const uint64_t cycles) override;
	void update(const uint64_t cycles) override {}
	void reset() override { mRamMode = false; mExpRead = mExpWrite = mPreWrite = false; mBlock = 0; }
	bool isRamMode() const { return mRamMode; }
	bool expReadActive() const { return mExpRead; }
	const byte* expData() const { return mExpRam; }
	// Boot ROM (P5) of the disk interface card: it answers in $C100-$C1FF in place of the
	// main ROM page (the card pulls /EXT MEM low). Only visible while the ROM is selected.
	void setPageC1(const byte* page) { mPageC1 = page; }
	// Optional 128K expansion of the TK2000 II (EXPERIMENTAL: built from the technical manual and the
	// Compactiboot hw.def only, not validated on real hardware). Language-card style, 8 blocks of 16K in
	// $D000-$FFFF (4K bank A/B in $D000 + 8K in $E000):
	//   $C080 RO  RAM read, no write      $C081 WO  ROM read, RAM write (two accesses)
	//   $C082 DIS ROM read, no write      $C083 RW  RAM read/write (two accesses)
	//   $C088..$C08B: same with the 4K bank B in $D000
	//   $C084-$C087: select block 0-3;  $C08C-$C08F: select block 4-7 (not changing the mode)
	// Only active while the ROM is selected ($C05A); RAM mode ($C05B) shows the main RAM.
	void enableExpansion();
private:
	CBus& mBus;
	bool mBankB{ false }, mExp{ false }, mExpRead{ false }, mExpWrite{ false }, mPreWrite{ false };
	int mBlock{ 0 };
	byte* mExpRam{ nullptr };
	void expAccess(word addr, bool isRead);
	byte* expPtr(word addr);
	bool mRamMode{ false };
	const byte* mPageC1{ nullptr };
	byte* mRam{ nullptr };
	byte* ram();
};
