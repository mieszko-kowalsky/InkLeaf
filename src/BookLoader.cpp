#include "BookLoader.h"
#include "AppLocale.h"
#include "MobiReader.h"
#include "TextBookReader.h"

#include <Path.h>
#include <libxml/HTMLparser.h>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <zip.h>

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

const char*
InlineStyleOpen(const std::string& tag)
{
	if (tag == "em" || tag == "i") return "\x02";
	if (tag == "strong" || tag == "b") return "\x04";
	if (tag == "h1" || tag == "h2" || tag == "h3") return "\x06";
	return "";
}

const char*
InlineStyleClose(const std::string& tag)
{
	if (tag == "em" || tag == "i") return "\x03";
	if (tag == "strong" || tag == "b") return "\x05";
	if (tag == "h1" || tag == "h2" || tag == "h3") return "\x07";
	return "";
}


bool
ReadZipEntry(zip_t* archive, const std::string& entryPath, std::string& out)
{
	zip_stat_t st;
	zip_stat_init(&st);
	if (zip_stat(archive, entryPath.c_str(), 0, &st) != 0)
		return false;
	zip_file_t* zf = zip_fopen(archive, entryPath.c_str(), 0);
	if (zf == NULL)
		return false;
	out.clear();
	char buf[8192];
	zip_int64_t n = 0;
	while ((n = zip_fread(zf, buf, sizeof(buf))) > 0)
		out.append(buf, static_cast<size_t>(n));
	zip_fclose(zf);
	return n >= 0;
}

std::string
GetXmlAttr(xmlNode* node, const char* name)
{
	xmlChar* val = xmlGetProp(node, reinterpret_cast<const xmlChar*>(name));
	if (val == NULL)
		return "";
	std::string res(reinterpret_cast<const char*>(val));
	xmlFree(val);
	return res;
}

std::string
GetNodeText(xmlNode* node)
{
	xmlChar* txt = xmlNodeGetContent(node);
	if (txt == NULL)
		return "";
	std::string res(reinterpret_cast<const char*>(txt));
	xmlFree(txt);
	return res;
}


std::string
Trim(const std::string& s)
{
	size_t a = 0;
	while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a])))
		++a;
	size_t b = s.size();
	while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
		--b;
	return s.substr(a, b - a);
}


std::string
CleanTocTitle(const std::string& raw)
{
	std::string out;
	for (unsigned char c : raw) {
		if (c >= 0x20)
			out.push_back(static_cast<char>(c));
	}
	std::string cleaned = Trim(out);
	if (cleaned.rfind("IMG:", 0) == 0 || cleaned.rfind("DRAW:", 0) == 0
		|| cleaned.rfind("TBLROW:", 0) == 0) {
		return "";
	}
	return cleaned;
}

std::string
StripFragment(const std::string& href)
{
	size_t h = href.find('#');
	return h == std::string::npos ? href : href.substr(0, h);
}

std::string
NormalizePath(const std::string& baseDir, const std::string& rel)
{
	std::string full = baseDir.empty() ? rel : (baseDir + "/" + rel);
	std::vector<std::string> parts;
	size_t pos = 0;
	while (pos < full.size()) {
		size_t slash = full.find('/', pos);
		std::string p = (slash == std::string::npos)
			? full.substr(pos) : full.substr(pos, slash - pos);
		pos = (slash == std::string::npos) ? full.size() : slash + 1;
		if (p.empty() || p == ".")
			continue;
		if (p == ".." && !parts.empty())
			parts.pop_back();
		else if (p != "..")
			parts.push_back(p);
	}
	std::string out;
	for (size_t i = 0; i < parts.size(); ++i)
		out += (i > 0 ? "/" : "") + parts[i];
	return out;
}

std::string
DirName(const std::string& path)
{
	size_t s = path.rfind('/');
	return s == std::string::npos ? "" : path.substr(0, s);
}

bool
IsBlockTag(const std::string& t)
{
	return t == "p" || t == "div" || t == "h1" || t == "h2" || t == "h3"
		|| t == "h4" || t == "li" || t == "blockquote" || t == "section";
}

void
FindOpf(xmlNode* node, std::string& outOpf)
{
	for (xmlNode* c = node; c != NULL && outOpf.empty(); c = c->next) {
		if (c->type == XML_ELEMENT_NODE && c->name != NULL
			&& strcmp(reinterpret_cast<const char*>(c->name), "rootfile") == 0) {
			outOpf = GetXmlAttr(c, "full-path");
			return;
		}
		FindOpf(c->children, outOpf);
	}
}

void
ParseNcx(xmlNode* node, const std::string& dir,
	std::map<std::string, std::string>& titles)
{
	for (xmlNode* c = node; c != NULL; c = c->next) {
		if (c->type == XML_ELEMENT_NODE && c->name != NULL
			&& strcmp(reinterpret_cast<const char*>(c->name), "navPoint") == 0) {
			std::string label, src;
			for (xmlNode* k = c->children; k != NULL; k = k->next) {
				if (k->type != XML_ELEMENT_NODE || k->name == NULL)
					continue;
				const char* n = reinterpret_cast<const char*>(k->name);
				if (strcmp(n, "navLabel") == 0)
					label = Trim(GetNodeText(k));
				else if (strcmp(n, "content") == 0)
					src = StripFragment(GetXmlAttr(k, "src"));
			}
			if (!label.empty() && !src.empty()) {
				std::string full = NormalizePath(dir, src);
				if (titles.find(full) == titles.end())
					titles[full] = label;
			}
		}
		ParseNcx(c->children, dir, titles);
	}
}


void
ParseNavHtml(xmlNode* node, const std::string& dir,
	std::map<std::string, std::string>& titles)
{
	for (xmlNode* c = node; c != NULL; c = c->next) {
		if (c->type == XML_ELEMENT_NODE && c->name != NULL
			&& strcmp(reinterpret_cast<const char*>(c->name), "a") == 0) {
			std::string href = StripFragment(GetXmlAttr(c, "href"));
			std::string label = Trim(GetNodeText(c));
			if (!href.empty() && !label.empty()) {
				std::string full = NormalizePath(dir, href);
				if (titles.find(full) == titles.end())
					titles[full] = label;
			}
		}
		ParseNavHtml(c->children, dir, titles);
	}
}


void
ExtractMedia(xmlNode* node, zip_t* z, const std::string& baseDir,
	std::string& out, std::vector<BookImage>& outImages, bool inBody)
{
	for (xmlNode* c = node; c != NULL; c = c->next) {
		if (c->type == XML_ELEMENT_NODE && c->name != NULL) {
			std::string tag(reinterpret_cast<const char*>(c->name));
			for (char& ch : tag)
				ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
			if (tag == "script" || tag == "style" || tag == "head")
				continue;
			bool body = inBody || (tag == "body");
			if (body && (tag == "img" || tag == "image")) {
				std::string src = GetXmlAttr(c, "src");
				if (src.empty()) src = GetXmlAttr(c, "href");
				if (src.empty()) src = GetXmlAttr(c, "xlink:href");
				std::string raw;
				if (!src.empty() && ReadZipEntry(z, NormalizePath(baseDir, StripFragment(src)), raw)
					&& !raw.empty()) {
					BookImage img;
					img.bytes.assign(raw.begin(), raw.end());
					size_t idx = outImages.size();
					outImages.push_back(img);
					out += "\n\n\x01IMG:" + std::to_string(idx) + "\n\n";
				}
				continue;
			}
			if (tag == "br") { if (body) out += "\n"; continue; }
			if (body) out += InlineStyleOpen(tag);
			ExtractMedia(c->children, z, baseDir, out, outImages, body);
			if (body) out += InlineStyleClose(tag);
						if (body && (tag == "td" || tag == "th")) {
				while (!out.empty() && out.back() == ' ') out.pop_back();
				out += "\t";
			}
			if (body && tag == "tr") {
				while (!out.empty() && (out.back() == ' ' || out.back() == '\t')) out.pop_back();
				size_t ls = out.rfind('\n');
				size_t start = (ls == std::string::npos) ? 0 : ls + 1;
				if (start < out.size() && out.find('\t', start) != std::string::npos)
					out.insert(start, "TBLROW:");
				if (out.empty() || out.back() != '\n') out += "\n";
			}
			if (body && tag == "table") {
				if (out.empty() || out.back() != '\n') out += "\n";
			}
			if (body && IsBlockTag(tag)) {
				while (!out.empty() && out.back() == ' ') out.pop_back();
				if (out.size() < 2 || out.substr(out.size() - 2) != "\n\n")
					out += "\n\n";
			}
		} else if ((c->type == XML_TEXT_NODE || c->type == XML_CDATA_SECTION_NODE)
			&& inBody && c->content != NULL) {
			for (const char* p = reinterpret_cast<const char*>(c->content); *p; ++p) {
				if (*p == '\r' || *p == '\n' || *p == ' ') {
					if (!out.empty() && out.back() != ' ' && out.back() != '\n')
						out.push_back(' ');
				} else {
					out.push_back(*p);
				}
			}
		}
	}
}

std::string
ExtractChapterContent(zip_t* z, const std::string& xhtmlPath,
	const std::string& html, std::vector<BookImage>& outImages)
{
	htmlDocPtr doc = htmlReadMemory(html.data(), static_cast<int>(html.size()),
		NULL, "UTF-8", HTML_PARSE_RECOVER | HTML_PARSE_NOERROR | HTML_PARSE_NOWARNING);
	if (doc == NULL)
		return html;
	std::string out;
	xmlNode* root = xmlDocGetRootElement(doc);
	if (root != NULL)
		ExtractMedia(root, z, DirName(xhtmlPath), out, outImages, false);
	xmlFreeDoc(doc);
	return Trim(out);
}


void
ExtractMobiMedia(xmlNode* node, const std::vector<BookImage>& allImages,
	std::string& out, std::vector<BookImage>& outImages, bool inBody)
{
	for (xmlNode* c = node; c != NULL; c = c->next) {
		if (c->type == XML_ELEMENT_NODE && c->name != NULL) {
			std::string tag(reinterpret_cast<const char*>(c->name));
			for (char& ch : tag)
				ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
			if (tag == "script" || tag == "style" || tag == "head")
				continue;
			bool body = inBody || (tag == "body");
			if (body && tag == "img") {
				std::string rec = GetXmlAttr(c, "recindex");
				if (!rec.empty()) {
					int recIdx = std::atoi(rec.c_str()) - 1;
					if (recIdx >= 0 && static_cast<size_t>(recIdx) < allImages.size()) {
						size_t idx = outImages.size();
						outImages.push_back(allImages[recIdx]);
						out += "\n\n\x01IMG:" + std::to_string(idx) + "\n\n";
					}
				}
				continue;
			}
			if (tag == "br") { if (body) out += "\n"; continue; }
			if (body) out += InlineStyleOpen(tag);
			ExtractMobiMedia(c->children, allImages, out, outImages, body);
			if (body) out += InlineStyleClose(tag);
						if (body && (tag == "td" || tag == "th")) {
				while (!out.empty() && out.back() == ' ') out.pop_back();
				out += "\t";
			}
			if (body && tag == "tr") {
				while (!out.empty() && (out.back() == ' ' || out.back() == '\t')) out.pop_back();
				size_t ls = out.rfind('\n');
				size_t start = (ls == std::string::npos) ? 0 : ls + 1;
				if (start < out.size() && out.find('\t', start) != std::string::npos)
					out.insert(start, "TBLROW:");
				if (out.empty() || out.back() != '\n') out += "\n";
			}
			if (body && tag == "table") {
				if (out.empty() || out.back() != '\n') out += "\n";
			}
			if (body && IsBlockTag(tag)) {
				while (!out.empty() && out.back() == ' ') out.pop_back();
				if (out.size() < 2 || out.substr(out.size() - 2) != "\n\n")
					out += "\n\n";
			}
		} else if ((c->type == XML_TEXT_NODE || c->type == XML_CDATA_SECTION_NODE)
			&& inBody && c->content != NULL) {
			for (const char* p = reinterpret_cast<const char*>(c->content); *p; ++p) {
				if (*p == '\r' || *p == '\n' || *p == ' ') {
					if (!out.empty() && out.back() != ' ' && out.back() != '\n')
						out.push_back(' ');
				} else {
					out.push_back(*p);
				}
			}
		}
	}
}

std::string
ExtractMobiContent(const std::string& html,
	const std::vector<BookImage>& allImages, std::vector<BookImage>& outImages)
{
	htmlDocPtr doc = htmlReadMemory(html.data(), static_cast<int>(html.size()),
		NULL, "UTF-8", HTML_PARSE_RECOVER | HTML_PARSE_NOERROR | HTML_PARSE_NOWARNING);
	if (doc == NULL)
		return html;
	std::string out;
	xmlNode* root = xmlDocGetRootElement(doc);
	if (root != NULL)
		ExtractMobiMedia(root, allImages, out, outImages, false);
	xmlFreeDoc(doc);
	return Trim(out);
}



void
CollectAnchors(xmlNode* node, const std::string& fileBase, int32 chapterIdx,
	std::map<BString, BookAnchor>& outAnchors)
{
	for (xmlNode* c = node; c != NULL; c = c->next) {
		if (c->type == XML_ELEMENT_NODE && c->name != NULL) {
			std::string id = GetXmlAttr(c, "id");
			if (id.empty())
				id = GetXmlAttr(c, "name");
			if (!id.empty()) {
				std::string text = Trim(GetNodeText(c));
				if (text.empty() && c->parent != NULL)
					text = Trim(GetNodeText(c->parent));
				if (text.size() > 360)
					text = text.substr(0, 360) + "…";
				BookAnchor anc;
				anc.chapter = chapterIdx;
				anc.preview = text.c_str();
				outAnchors[BString(("#" + id).c_str())] = anc;
				if (!fileBase.empty())
					outAnchors[BString((fileBase + "#" + id).c_str())] = anc;
			}
		}
		CollectAnchors(c->children, fileBase, chapterIdx, outAnchors);
	}
}

} // namespace

BookFormat
BookLoader::DetectFormat(const char* path)
{
	BPath fp(path);
	BString leaf(fp.Leaf());
	leaf.ToLower();
	if (leaf.EndsWith(".epub"))
		return BookFormat::kEpub;
	if (leaf.EndsWith(".mobi") || leaf.EndsWith(".prc") || leaf.EndsWith(".azw3"))
		return BookFormat::kMobi;
	if (leaf.EndsWith(".fb2"))
		return BookFormat::kFb2;
	if (leaf.EndsWith(".txt") || leaf.EndsWith(".md") || leaf.EndsWith(".markdown"))
		return BookFormat::kText;
	return BookFormat::kUnknown;
}

status_t
BookLoader::Load(const char* path, BookDocument& outDoc, BString& outError)
{
	outDoc = BookDocument();
	outDoc.format = DetectFormat(path);
	if (outDoc.format == BookFormat::kEpub)
		return LoadEpub(path, outDoc, outError);
	if (outDoc.format == BookFormat::kMobi)
		return LoadMobi(path, outDoc, outError);
	if (outDoc.format == BookFormat::kFb2)
		return LoadFb2Book(path, outDoc, outError);
	if (outDoc.format == BookFormat::kText)
		return LoadPlainOrMarkdownBook(path, outDoc, outError);
	outError = "Nieobsługiwany format (obsługiwane: .epub, .mobi).";
	return B_UNSUPPORTED;
}

status_t
BookLoader::LoadEpub(const char* path, BookDocument& outDoc, BString& outError)
{
	int err = 0;
	zip_t* z = zip_open(path, ZIP_RDONLY, &err);
	if (z == NULL) {
		outError = "Nie udało się otworzyć archiwum EPUB.";
		return B_ERROR;
	}
	std::string cXml, opfPath, opfXml;
	if (!ReadZipEntry(z, "META-INF/container.xml", cXml)) {
		zip_close(z);
		outError = "Brak META-INF/container.xml.";
		return B_ERROR;
	}
	xmlDocPtr cDoc = xmlReadMemory(cXml.data(), (int)cXml.size(), NULL, NULL,
		XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
	if (cDoc != NULL) {
		FindOpf(xmlDocGetRootElement(cDoc), opfPath);
		xmlFreeDoc(cDoc);
	}
	if (opfPath.empty() || !ReadZipEntry(z, opfPath, opfXml)) {
		zip_close(z);
		outError = "Nie udało się odczytać pliku OPF.";
		return B_ERROR;
	}
	xmlDocPtr oDoc = xmlReadMemory(opfXml.data(), (int)opfXml.size(), NULL, NULL,
		XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
	std::string opfDir = DirName(opfPath), title, author, ncxPath, navPath;
	std::map<std::string, std::string> manifest, titles;
	std::vector<std::string> spine;
	xmlNode* root = oDoc ? xmlDocGetRootElement(oDoc) : NULL;
	for (xmlNode* s = root ? root->children : NULL; s != NULL; s = s->next) {
		if (s->type != XML_ELEMENT_NODE || s->name == NULL) continue;
		const char* sn = reinterpret_cast<const char*>(s->name);
		for (xmlNode* k = s->children; k != NULL; k = k->next) {
			if (k->type != XML_ELEMENT_NODE || k->name == NULL) continue;
			const char* kn = reinterpret_cast<const char*>(k->name);
			if (strcmp(sn, "metadata") == 0) {
				if (strcmp(kn, "title") == 0 && title.empty()) title = Trim(GetNodeText(k));
				if (strcmp(kn, "creator") == 0 && author.empty()) author = Trim(GetNodeText(k));
			} else if (strcmp(sn, "manifest") == 0 && strcmp(kn, "item") == 0) {
				std::string id = GetXmlAttr(k, "id");
				std::string hr = NormalizePath(opfDir, StripFragment(GetXmlAttr(k, "href")));
				if (!id.empty()) manifest[id] = hr;
				if (GetXmlAttr(k, "media-type") == "application/x-dtbncx+xml") ncxPath = hr;
				if (GetXmlAttr(k, "properties").find("nav") != std::string::npos) navPath = hr;
			} else if (strcmp(sn, "spine") == 0 && strcmp(kn, "itemref") == 0) {
				std::string ref = GetXmlAttr(k, "idref");
				if (!ref.empty()) spine.push_back(ref);
			}
		}
	}
	if (oDoc) xmlFreeDoc(oDoc);
	std::string navHtml;
	if (!navPath.empty() && ReadZipEntry(z, navPath, navHtml)) {
		htmlDocPtr navDoc = htmlReadMemory(navHtml.data(), (int)navHtml.size(), NULL,
			"UTF-8", HTML_PARSE_RECOVER | HTML_PARSE_NOERROR | HTML_PARSE_NOWARNING);
		if (navDoc) {
			ParseNavHtml(xmlDocGetRootElement(navDoc), DirName(navPath), titles);
			xmlFreeDoc(navDoc);
		}
	}
	std::string ncxXml;
	if (!ncxPath.empty() && ReadZipEntry(z, ncxPath, ncxXml)) {
		xmlDocPtr nDoc = xmlReadMemory(ncxXml.data(), (int)ncxXml.size(), NULL, NULL,
			XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
		if (nDoc) { ParseNcx(xmlDocGetRootElement(nDoc), DirName(ncxPath), titles); xmlFreeDoc(nDoc); }
	}
	BPath fp(path);
	outDoc.title = title.empty() ? BString(fp.Leaf()) : BString(title.c_str());
	outDoc.author = author.empty() ? BString(Tr("Nieznany autor", "Unknown author")) : BString(author.c_str());
	bool hasToc = titles.size() >= 3;
	int num = 1;
	for (const std::string& id : spine) {
		auto it = manifest.find(id);
		std::string html;
		if (it == manifest.end() || !ReadZipEntry(z, it->second, html)) continue;
		std::vector<BookImage> chImages;
		std::string txt = ExtractChapterContent(z, it->second, html, chImages);
		if (txt.empty()) continue;
		auto ti = titles.find(it->second);
		bool named = (ti != titles.end() && !ti->second.empty()
			&& ti->second != "ków1.");
		if (hasToc && !named && !outDoc.chapters.empty()) {
			size_t base = outDoc.chapters.back().images.size();
			for (size_t k = 0; k < chImages.size(); ++k) {
				std::string o = "\x01IMG:" + std::to_string(k);
				std::string n = "\x01IMG:" + std::to_string(base + k);
				size_t fp = txt.find(o);
				if (fp != std::string::npos) txt.replace(fp, o.size(), n);
				outDoc.chapters.back().images.push_back(chImages[k]);
			}
			outDoc.chapters.back().plainText << "\n\n" << txt.c_str();
			continue;
		}
		BookChapter ch;
		if (named) {
			ch.title = ti->second.c_str();
		} else {
			std::string first;
			size_t scan = 0;
			while (scan < txt.size()) {
				size_t nl = txt.find("\n", scan);
				std::string ln = CleanTocTitle(nl == std::string::npos ? txt.substr(scan) : txt.substr(scan, nl - scan));
				scan = (nl == std::string::npos) ? txt.size() : nl + 1;
				if (!ln.empty() && ln[0] != '\x01') { first = ln; break; }
			}
			if (!first.empty() && first.size() <= 36) {
				ch.title = first.c_str();
				++num;
			} else if (outDoc.chapters.empty() && !chImages.empty()) {
				ch.title = Tr("Okładka", "Cover");
			} else {
				ch.title.SetToFormat(Tr("Część %d", "Part %d"), num);
				++num;
			}
		}
		ch.plainText = txt.c_str();
		ch.images = chImages;
		int32 chIdx = static_cast<int32>(outDoc.chapters.size());
		outDoc.chapters.push_back(ch);
		htmlDocPtr adoc = htmlReadMemory(html.data(), (int)html.size(), NULL,
			"UTF-8", HTML_PARSE_RECOVER | HTML_PARSE_NOERROR | HTML_PARSE_NOWARNING);
		if (adoc != NULL) {
			CollectAnchors(xmlDocGetRootElement(adoc), it->second, chIdx, outDoc.anchors);
			xmlFreeDoc(adoc);
		}
	}
	zip_close(z);
	if (outDoc.chapters.empty()) { outError = Tr("Brak czytelnych rozdziałów w EPUB.", "No readable chapters found in EPUB."); return B_ERROR; }
	return B_OK;
}


static void
AppendMobiSlice(const std::string& title, std::string slice,
	const std::vector<BookImage>& usedImages, BookDocument& outDoc)
{
	BookChapter ch;
	ch.title = title.c_str();
	size_t search = 0;
	while ((search = slice.find("\x01IMG:", search)) != std::string::npos) {
		size_t numStart = search + 5;
		size_t numEnd = slice.find_first_not_of("0123456789", numStart);
		if (numEnd == std::string::npos)
			numEnd = slice.size();
		int oldIdx = std::atoi(slice.substr(numStart, numEnd - numStart).c_str());
		if (oldIdx >= 0 && static_cast<size_t>(oldIdx) < usedImages.size()) {
			std::string rep = std::to_string(ch.images.size());
			ch.images.push_back(usedImages[oldIdx]);
			slice.replace(numStart, numEnd - numStart, rep);
			search = numStart + rep.size();
		} else {
			search = numEnd;
		}
	}
	ch.plainText = slice.c_str();
	outDoc.chapters.push_back(ch);
}

status_t
BookLoader::LoadMobi(const char* path, BookDocument& outDoc, BString& outError)
{
	std::string rawTitle, html;
	std::vector<BookImage> rawImages, usedImages;
	if (!ReadMobiHtml(path, rawTitle, html, rawImages, outError))
		return B_ERROR;
	BPath fp(path);
	outDoc.title = rawTitle.empty() ? BString(fp.Leaf()) : BString(rawTitle.c_str());
	outDoc.author = "MOBI";
	if (html.find("<body") == std::string::npos && html.find("<BODY") == std::string::npos)
		html = "<html><body>" + html + "</body></html>";
	std::string text = ExtractMobiContent(html, rawImages, usedImages);
	if (text.empty()) {
		outError = Tr("Brak czytelnego tekstu w pliku MOBI.",
			"No readable text found in MOBI.");
		return B_ERROR;
	}
	std::vector<std::pair<size_t, std::string>> headings;
	size_t scan = 0;
	while ((scan = text.find('\x06', scan)) != std::string::npos) {
		size_t close = text.find('\x07', scan + 1);
		if (close == std::string::npos)
			break;
		std::string h = CleanTocTitle(text.substr(scan + 1, close - scan - 1));
		if (!h.empty() && h.size() <= 80)
			headings.emplace_back(scan, h);
		scan = close + 1;
	}
	if (!headings.empty()) {
		if (headings[0].first > 0) {
			std::string lead = Trim(text.substr(0, headings[0].first));
			if (!lead.empty())
				AppendMobiSlice(Tr("Początek", "Front"), lead, usedImages, outDoc);
		}
		for (size_t i = 0; i < headings.size(); ++i) {
			size_t a = headings[i].first;
			size_t b = (i + 1 < headings.size()) ? headings[i + 1].first : text.size();
			std::string part = Trim(text.substr(a, b - a));
			if (!part.empty())
				AppendMobiSlice(headings[i].second, part, usedImages, outDoc);
		}
		return B_OK;
	}
	const size_t chunk = 18000;
	size_t pos = 0;
	int num = 1;
	while (pos < text.size()) {
		size_t end = (pos + chunk < text.size()) ? pos + chunk : text.size();
		if (end < text.size()) {
			size_t brk = text.find("\n\n", end);
			end = (brk != std::string::npos && brk - end < 2000) ? brk : text.size();
		}
		BString label;
		label.SetToFormat(Tr("Część %d", "Part %d"), num++);
		AppendMobiSlice(label.String(), text.substr(pos, end - pos), usedImages, outDoc);
		pos = end;
	}
	return B_OK;
}
