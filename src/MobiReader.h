#ifndef MOBI_READER_H
#define MOBI_READER_H

#include <String.h>
#include <string>
#include <vector>
#include "BookLoader.h"

bool ReadMobiHtml(const char* path, std::string& outTitle,
	std::string& outHtml, std::vector<BookImage>& outImages, BString& outError);

#endif
