#pragma once
#include "Common.h"
#include "Device.h"
#include "Bus.h"
#include <vector>
#include <string>

// Apple Disk II compatible interface of the TK2000 (boot ROM P5 in $C100-$C1FF = slot 1, I/O at $C090-$C09F).
// Software emulation at nibble level: the track is a stream of 6656 nibbles, one every 32 cycles.
// Images: .dsk / .do (DOS 3.3 sector order) and .po (ProDOS order), 143360 bytes. Read/write: modified tracks are decoded and saved back to the image.
class CDiskII final : public CDevice {
public:
	CDiskII(CBus& bus, int slot = 1);
	byte read(const word addr, const uint64_t cycles) override;
	void write(const word addr, const byte data, const uint64_t cycles) override;
	void update(const uint64_t cycles) override {}
	void reset() override;
	bool loadBootRom(const char* fileName);	// 256-byte P5 ROM (not distributed with this project)
	const byte* bootRom() const { return mBootRom; }
	bool insert(int drive, const char* fileName);
	void flush();
	bool roundTrip(int drive);		// self test: encode every track, decode it back and compare with the image					// decodes modified tracks and saves the images
	bool writeProtect{ false };
private:
	struct SDrive {
		std::vector<byte> image;
		bool prodosOrder{ false };
		int halfTrack{ 0 };
		std::vector<byte> track;
		int trackNo{ -1 };
		bool dirty{ false };
		std::string path;
	};
	SDrive mDrive[2];
	byte mBootRom[256]{ 0 };
	int mCurDrive{ 0 };
	bool mMotor{ false }, mQ6{ false }, mQ7{ false };
	uint64_t mLastPos{ ~0ull };
	uint64_t mWrPos{ 0 };
	uint64_t mWrCycle{ 0 };
	void access(const word addr);
	void phase(int p, bool on);
	byte nextNibble(const uint64_t cycles);
	void buildTrack(SDrive& d, int track);
	void decodeTrack(SDrive& d);
	void saveImage(SDrive& d);
	static constexpr int TRACKLEN = 6656;
};
