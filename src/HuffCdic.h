#ifndef HUFF_CDIC_H
#define HUFF_CDIC_H

#include <cstdint>
#include <string>
#include <vector>

class HuffCdicDecoder {
public:
	bool Init(const std::vector<uint8_t>& buf,
		const std::vector<uint32_t>& offsets,
		uint32_t huffIndex, uint32_t huffCount);
	void Decode(const uint8_t* data, size_t size, std::string& out) const;

private:
	void _DecodeBits(const uint8_t* data, size_t bitLen,
		size_t& bitPos, std::string& out, int depth) const;

	uint32_t fDict1[256];
	uint32_t fMinCode[33];
	uint32_t fMaxCode[33];
	std::vector<std::pair<std::string, bool>> fEntries;
};

#endif
