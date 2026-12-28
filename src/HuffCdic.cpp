#include "HuffCdic.h"
#include <cstring>

static uint16_t
BE16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }

static uint32_t
BE32(const uint8_t* p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
		| ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t
Peek32(const uint8_t* data, size_t totalBits, size_t bitPos)
{
	uint32_t val = 0;
	for (int i = 0; i < 32; ++i) {
		val <<= 1;
		size_t p = bitPos + i;
		if (p < totalBits && ((data[p >> 3] >> (7 - (p & 7))) & 1))
			val |= 1;
	}
	return val;
}

bool
HuffCdicDecoder::Init(const std::vector<uint8_t>& buf,
	const std::vector<uint32_t>& offsets, uint32_t huffIndex, uint32_t huffCount)
{
	if (huffCount < 2 || huffIndex + huffCount > offsets.size() - 1)
		return false;
	uint32_t ha = offsets[huffIndex], hb = offsets[huffIndex + 1];
	if (hb - ha < 24 || std::memcmp(&buf[ha], "HUFF", 4) != 0)
		return false;
	uint32_t off1 = BE32(&buf[ha + 16]), off2 = BE32(&buf[ha + 20]);
	if (ha + off1 + 256 * 4 > hb || ha + off2 + 64 * 4 > hb)
		return false;
	for (int i = 0; i < 256; ++i)
		fDict1[i] = BE32(&buf[ha + off1 + i * 4]);
	fMinCode[0] = 0;
	fMaxCode[0] = 0xFFFFFFFFu;
	for (int bits = 1; bits <= 32; ++bits) {
		uint32_t mn = BE32(&buf[ha + off2 + (bits - 1) * 8]);
		uint32_t mx = BE32(&buf[ha + off2 + (bits - 1) * 8 + 4]);
		fMinCode[bits] = (bits == 32) ? mn : (mn << (32 - bits));
		fMaxCode[bits] = (bits == 32) ? mx : (((mx + 1u) << (32 - bits)) - 1u);
	}
	fEntries.clear();
	for (uint32_t r = 1; r < huffCount; ++r) {
		uint32_t ca = offsets[huffIndex + r], cb = offsets[huffIndex + r + 1];
		if (cb - ca < 16 || std::memcmp(&buf[ca], "CDIC", 4) != 0)
			continue;
		uint32_t phrases = BE32(&buf[ca + 8]);
		uint32_t codeBits = BE32(&buf[ca + 12]);
		if (codeBits > 20)
			continue;
		uint32_t limit = 1u << codeBits;
		for (uint32_t i = 0; i < limit && fEntries.size() < phrases; ++i) {
			if (ca + 16 + i * 2 + 2 > cb)
				break;
			uint32_t pos = ca + 16 + BE16(&buf[ca + 16 + i * 2]);
			if (pos + 2 > cb)
				break;
			uint16_t raw = BE16(&buf[pos]);
			size_t len = raw & 0x7FFF;
			bool done = (raw & 0x8000) != 0;
			if (pos + 2 + len <= cb)
				fEntries.emplace_back(std::string((const char*)&buf[pos + 2], len), done);
		}
	}
	return !fEntries.empty();
}

void
HuffCdicDecoder::_DecodeBits(const uint8_t* data, size_t bitLen,
	size_t& bitPos, std::string& out, int depth) const
{
	if (depth > 32)
		return;
	while (bitPos < bitLen) {
		uint32_t dw = Peek32(data, bitLen, bitPos);
		uint32_t v = fDict1[dw >> 24];
		uint32_t codeLen = v & 0x1F;
		if (codeLen == 0)
			return;
		if (codeLen > 32)
			return;
		uint32_t maxCode = (codeLen == 32) ? (v >> 8) : ((((v >> 8) + 1u) << (32 - codeLen)) - 1u);
		if ((v & 0x80) == 0) {
			while (dw >= maxCode && codeLen < 32) {
				++codeLen;
				maxCode = fMaxCode[codeLen];
			}
		}
		uint32_t idx = (codeLen == 32) ? (maxCode - dw) : ((maxCode - dw) >> (32 - codeLen));
		bitPos += codeLen;
		if (idx >= fEntries.size())
			continue;
		const auto& e = fEntries[idx];
		if (e.second)
			out.append(e.first);
		else {
			size_t subPos = 0;
			_DecodeBits((const uint8_t*)e.first.data(),
				e.first.size() * 8, subPos, out, depth + 1);
		}
	}
}

void
HuffCdicDecoder::Decode(const uint8_t* data, size_t size, std::string& out) const
{
	size_t pos = 0;
	_DecodeBits(data, size * 8, pos, out, 0);
}
