#ifndef BOOK_LOADER_H
#define BOOK_LOADER_H

#include <String.h>
#include <map>
#include <cstdint>
#include <vector>

enum class BookFormat {
	kUnknown,
	kEpub,
	kMobi,
	kFb2,
	kText
};

struct BookAnchor {
	int32 chapter = 0;
	BString preview;
};

struct BookImage {
	std::vector<uint8_t> bytes;
};

struct BookChapter {
	BString title;
	BString plainText;
	std::vector<BookImage> images;
};

struct BookDocument {
	BookFormat format = BookFormat::kUnknown;
	BString title;
	BString author;
	std::vector<BookChapter> chapters;
	std::map<BString, BookAnchor> anchors;
};

class BookLoader {
public:
	static BookFormat DetectFormat(const char* path);
	static status_t Load(const char* path, BookDocument& outDoc, BString& outError);

private:
	static status_t LoadEpub(const char* path, BookDocument& outDoc, BString& outError);
	static status_t LoadMobi(const char* path, BookDocument& outDoc, BString& outError);
};

#endif
