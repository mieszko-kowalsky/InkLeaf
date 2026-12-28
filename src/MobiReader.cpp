#include "MobiReader.h"
#include "HuffCdic.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>

namespace {

uint16_t
ReadBE16(const uint8_t* p)
{
	return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

uint32_t
ReadBE32(const uint8_t* p)
{
	return (static_cast<uint32_t>(p[0]) << 24)
		| (static_cast<uint32_t>(p[1]) << 16)
		| (static_cast<uint32_t>(p[2]) << 8)
		| static_cast<uint32_t>(p[3]);
}

void
DecompressPalmDoc(const uint8_t* data, size_t size, std::string& out)
{
	size_t i = 0;
	while (i < size) {
		uint8_t c = data[i++];
		if (c == 0x00 || (c >= 0x09 && c <= 0x7F)) {
			out.push_back(static_cast<char>(c));
		} else if (c >= 0x01 && c <= 0x08) {
			for (uint8_t k = 0; k < c && i < size; ++k)
				out.push_back(static_cast<char>(data[i++]));
		} else if (c >= 0xC0) {
			out.push_back(' ');
			out.push_back(static_cast<char>(c ^ 0x80));
		} else if (i < size) {
			uint16_t pair = static_cast<uint16_t>((c << 8) | data[i++]);
			size_t dist = (pair >> 3) & 0x07FF;
			size_t len = (pair & 0x07) + 3;
			if (dist == 0 || dist > out.size())
				continue;
			for (size_t k = 0; k < len; ++k)
				out.push_back(out[out.size() - dist]);
		}
	}
}


void
Cp1252ToUtf8(const std::string& in, std::string& out)
{
	out.clear();
	out.reserve(in.size() + in.size() / 8);
	for (unsigned char c : in) {
		if (c < 0x80) {
			out.push_back(static_cast<char>(c));
		} else {
			out.push_back(static_cast<char>(0xC0 | (c >> 6)));
			out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
		}
	}
}


size_t
TrimTrailingBytes(const uint8_t* data, size_t len, uint16_t extraFlags)
{
	size_t num = 0;
	for (int bit = 15; bit >= 1; --bit) {
		if ((extraFlags & (1u << bit)) != 0) {
			size_t val = 0;
			size_t pos = len;
			while (pos > num) {
				uint8_t b = data[--pos];
				val = (val << 7) | (b & 0x7F);
				if ((b & 0x80) != 0)
					break;
			}
			num += val;
		}
	}
	if ((extraFlags & 1u) != 0 && len > num) {
		size_t overlap = data[len - num - 1] & 0x03;
		if (len > num + overlap + 1)
			num += overlap + 1;
	}
	return num < len ? (len - num) : len;
}


void
RepairUtf8Boundaries(std::string& s)
{
	std::string out;
	out.reserve(s.size());
	size_t i = 0, n = s.size();
	while (i < n) {
		unsigned char c = static_cast<unsigned char>(s[i]);
		if (c < 0x80) {
			out.push_back(static_cast<char>(c));
			++i;
		} else if ((c & 0xE0) == 0xC0 && i + 1 < n
			&& (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80) {
			out.append(s, i, 2);
			i += 2;
		} else if ((c & 0xF0) == 0xE0 && i + 2 < n
			&& (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80
			&& (static_cast<unsigned char>(s[i + 2]) & 0xC0) == 0x80) {
			out.append(s, i, 3);
			i += 3;
		} else if ((c & 0xF8) == 0xF0 && i + 3 < n
			&& (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80
			&& (static_cast<unsigned char>(s[i + 2]) & 0xC0) == 0x80
			&& (static_cast<unsigned char>(s[i + 3]) & 0xC0) == 0x80) {
			out.append(s, i, 4);
			i += 4;
		} else {
			++i;
		}
	}
	s.swap(out);
}

} // namespace

bool
ReadMobiHtml(const char* path, std::string& outTitle,
	std::string& outHtml, std::vector<BookImage>& outImages, BString& outError)
{
	std::ifstream file(path, std::ios::binary);
	if (!file) {
		outError = "Nie udało się otworzyć pliku MOBI.";
		return false;
	}
	std::vector<uint8_t> buf((std::istreambuf_iterator<char>(file)),
		std::istreambuf_iterator<char>());
	if (buf.size() < 78) {
		outError = "Plik MOBI jest uszkodzony lub za krótki.";
		return false;
	}

	outTitle.assign(reinterpret_cast<const char*>(buf.data()), 32);
	size_t nul = outTitle.find('\0');
	if (nul != std::string::npos)
		outTitle.resize(nul);

	uint16_t numRecords = ReadBE16(&buf[76]);
	if (numRecords < 2 || buf.size() < 78u + numRecords * 8u) {
		outError = "Nieprawidłowa tablica rekordów PalmDB.";
		return false;
	}

	std::vector<uint32_t> offsets(numRecords + 1);
	for (uint16_t r = 0; r < numRecords; ++r)
		offsets[r] = ReadBE32(&buf[78 + r * 8]);
	offsets[numRecords] = static_cast<uint32_t>(buf.size());

	uint32_t rec0Idx = 0;
	if (offsets[0] + 10 <= buf.size() && ReadBE16(&buf[offsets[0] + 8]) == 0) {
		for (uint16_t r = 1; r < numRecords; ++r) {
			uint32_t a = offsets[r], b = offsets[r + 1];
			if (b - a >= 8 && std::memcmp(&buf[a], "BOUNDARY", 8) == 0 && r + 1 < numRecords) {
				rec0Idx = r + 1;
				break;
			}
		}
	}
	uint32_t rec0 = offsets[rec0Idx];
	if (rec0 + 16 > buf.size()) {
		outError = "Brak nagłówka PalmDOC w rekordzie 0.";
		return false;
	}
	uint16_t compression = ReadBE16(&buf[rec0]);
	uint16_t textRecords = ReadBE16(&buf[rec0 + 8]);
	uint16_t encryption = ReadBE16(&buf[rec0 + 12]);
	if (encryption != 0) {
		outError = "Plik MOBI jest zabezpieczony DRM.";
		return false;
	}
	if (compression != 1 && compression != 2 && compression != 17480) {
		outError = "Nieobsługiwana kompresja MOBI (wymagany PalmDOC/brak).";
		return false;
	}

	outHtml.clear();
	HuffCdicDecoder huff;
	bool huffReady = false;
	if (compression == 17480 && rec0 + 120 <= buf.size()) {
		uint32_t hIdx = rec0Idx + ReadBE32(&buf[rec0 + 112]);
		uint32_t hCnt = ReadBE32(&buf[rec0 + 116]);
		huffReady = huff.Init(buf, offsets, hIdx, hCnt);
	}
	uint32_t firstText = rec0Idx + 1;
	uint32_t endText = rec0Idx + textRecords;
	if (endText >= numRecords)
		endText = numRecords - 1;
	uint16_t extraFlags = 0;
	if (rec0 + 244 <= buf.size()
		&& std::memcmp(&buf[rec0 + 16], "MOBI", 4) == 0
		&& ReadBE32(&buf[rec0 + 20]) >= 228) {
		extraFlags = ReadBE16(&buf[rec0 + 242]);
	}
	for (uint32_t r = firstText; r <= endText; ++r) {
		uint32_t a = offsets[r];
		uint32_t b = offsets[r + 1];
		if (a >= b || b > buf.size())
			continue;
		size_t len = TrimTrailingBytes(&buf[a], b - a, extraFlags);
		if (compression == 1)
			outHtml.append(reinterpret_cast<const char*>(&buf[a]), len);
		else if (compression == 2)
			DecompressPalmDoc(&buf[a], len, outHtml);
		else if (huffReady)
			huff.Decode(&buf[a], len, outHtml);
	}
	uint32_t textEncoding = 65001;
	if (rec0 + 32 <= buf.size()
		&& memcmp(&buf[rec0 + 16], "MOBI", 4) == 0) {
		textEncoding = ReadBE32(&buf[rec0 + 28]);
	}
	if (textEncoding == 65001)
		RepairUtf8Boundaries(outHtml);
	if (textEncoding == 1252 || textEncoding == 1250) {
		std::string utf8;
		Cp1252ToUtf8(outHtml, utf8);
		outHtml.swap(utf8);
	}
	outImages.clear();
	uint32_t firstImg = 0;
	if (rec0 + 112 <= buf.size()
		&& memcmp(&buf[rec0 + 16], "MOBI", 4) == 0) {
		firstImg = ReadBE32(&buf[rec0 + 108]);
	}
	firstImg += rec0Idx;
	if (firstImg > rec0Idx && firstImg < numRecords) {
		for (uint32_t r = firstImg; r < numRecords; ++r) {
			uint32_t a = offsets[r];
			uint32_t b = offsets[r + 1];
			if (a >= b || b > buf.size())
				break;
			size_t len = b - a;
			bool isImg = (len >= 3 && buf[a] == 0xFF && buf[a + 1] == 0xD8)
				|| (len >= 4 && memcmp(&buf[a], "\x89PNG", 4) == 0)
				|| (len >= 3 && memcmp(&buf[a], "GIF", 3) == 0);
			if (!isImg)
				break;
			BookImage img;
			img.bytes.assign(buf.begin() + a, buf.begin() + b);
			outImages.push_back(img);
		}
	}
	if (outHtml.empty()) {
		outError = "Brak danych tekstowych w pliku MOBI/AZW3.";
		return false;
	}
	return true;
}
