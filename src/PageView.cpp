#include "PageView.h"
#include <DataIO.h>
#include <TranslationUtils.h>
#include <cstdio>
#include <cstdlib>

#include <Clipboard.h>
#include <Message.h>
#include <Window.h>
#include <cmath>
#include <cstring>

const uint32 kMsgPageChanged = 'pgch';


static BString
FoldUtf8Polish(const BString& src)
{
	BString out(src);
	out.ToLower();
	const char* pairs[][2] = {
		{"Ą", "ą"}, {"Ć", "ć"}, {"Ę", "ę"}, {"Ł", "ł"}, {"Ń", "ń"},
		{"Ó", "ó"}, {"Ś", "ś"}, {"Ź", "ź"}, {"Ż", "ż"}
	};
	for (const auto& p : pairs)
		out.ReplaceAll(p[0], p[1]);
	return out;
}

static BString
StripStyleBytes(const BString& s)
{
	BString out;
	for (int32 k = 0; k < s.Length(); ++k) {
		unsigned char c = static_cast<unsigned char>(s[k]);
		if (c >= 0x02 && c <= 0x07)
			continue;
		out.Append(s[k], 1);
	}
	return out;
}


static void
DrawHighlightRect(BView* v, const BFont& font, const BString& rawLine,
	const BString& term, float leftX, float y, const font_height& fh, bool night)
{
	if (term.Length() == 0)
		return;
	BString clean = StripStyleBytes(rawLine);
	int32 from = 0;
	while (from < clean.Length()) {
		int32 hit = FoldUtf8Polish(clean).FindFirst(FoldUtf8Polish(term), from);
		if (hit == B_ERROR)
			break;
		BString prefix, match;
		clean.CopyInto(prefix, 0, hit);
		clean.CopyInto(match, hit, term.Length());
		float x0 = leftX + font.StringWidth(prefix.String());
		float x1 = x0 + font.StringWidth(match.String());
		v->SetHighColor(night ? rgb_color{122, 96, 36, 255}
			: rgb_color{246, 220, 126, 255});
		v->FillRoundRect(BRect(x0 - 2.0f, y - fh.ascent - 1.0f,
			x1 + 2.0f, y + fh.descent + 1.0f), 2.0f, 2.0f);
		from = hit + term.Length();
	}
}

static float
DrawStyledRun(BView* v, const BString& s, float x, float y, const BFont& reg,
	const BFont& ita, const BFont& bld, const BFont& hdg, uint8& state)
{
	BString run;
	auto flush = [&]() {
		if (run.Length() == 0) return;
		const BFont& fn = (state & 4) ? hdg : ((state & 2) ? bld : ((state & 1) ? ita : reg));
		v->SetFont(&fn);
		v->DrawString(run.String(), BPoint(x, y));
		x += fn.StringWidth(run.String());
		run = "";
	};
	for (int32 k = 0; k < s.Length(); ++k) {
		unsigned char c = static_cast<unsigned char>(s[k]);
		if (c == 0x02) { flush(); state |= 1; }
		else if (c == 0x03) { flush(); state &= ~1; }
		else if (c == 0x04) { flush(); state |= 2; }
		else if (c == 0x05) { flush(); state &= ~2; }
		else if (c == 0x06) { flush(); state |= 4; }
		else if (c == 0x07) { flush(); state &= ~4; }
		else run.Append(s[k], 1);
	}
	flush();
	return x;
}


static bool
IsPolishVowel(const BString& ch)
{
	BString low(ch);
	low.ToLower();
	return low == "a" || low == "ą" || low == "e" || low == "ę"
		|| low == "i" || low == "o" || low == "ó" || low == "u" || low == "y";
}

static bool
SplitUtf8Word(const BFont& font, const BString& word, float availW,
	BString& outHead, BString& outTail)
{
	int32 count = word.CountChars();
	if (count < 6 || availW < 28.0f)
		return false;
	int32 best = -1;
	for (int32 c = 2; c <= count - 3; ++c) {
		BString ch;
		word.CopyCharsInto(ch, c - 1, 1);
		if (!IsPolishVowel(ch))
			continue;
		BString head;
		word.CopyCharsInto(head, 0, c);
		head << "-";
		if (font.StringWidth(head.String()) <= availW)
			best = c;
		else
			break;
	}
	if (best < 0)
		return false;
	word.CopyCharsInto(outHead, 0, best);
	outHead << "-";
	word.CopyCharsInto(outTail, best, count - best);
	return outTail.Length() > 0;
}


PageView::PageView(const char* name)
	:
	BView(name, B_WILL_DRAW | B_FRAME_EVENTS | B_FULL_UPDATE_ON_RESIZE
		| B_NAVIGABLE),
	fFontSize(15.0f),
	fFontFamilyIdx(0),
	fExtraLeading(6.0f),
	fMarginX(38.0f),
	fSpreadEnabled(true),
	fShowExitCorner(false),
	fFocusLocked(false),
	fBookmarkedLeft(false),
	fBookmarkedRight(false),
	fTheme(PaperTheme::kCream),
	fTotalPages(1),
	fCurrentPage(0),
	fAnchorOffset(0),
	fDraggingSel(false),
	fSelStartLine(-1),
	fSelEndLine(-1),
	fLastWidth(0),
	fLastHeight(0)
{
	fBodyFont = *be_plain_font;
	_SyncFonts();
	fMetaFont = *be_plain_font;
	fMetaFont.SetSize(11.0f);
}

PageView::~PageView()
{
	for (BBitmap* bm : fBitmaps) delete bm;
}


void
PageView::_SyncFonts()
{
	const char* families[3] = { "Noto Serif", "Noto Sans", "Noto Sans Mono" };
	int32 idx = (fFontFamilyIdx >= 0 && fFontFamilyIdx < 3) ? fFontFamilyIdx : 0;
	fBodyFont.SetFamilyAndStyle(families[idx], "Regular");
	fBodyFont.SetSize(fFontSize);
	fItalicFont = fBodyFont;
	fItalicFont.SetFace(B_ITALIC_FACE);
	fBoldFont = fBodyFont;
	fBoldFont.SetFace(B_BOLD_FACE);
	fHeadingFont = fBoldFont;
	fHeadingFont.SetSize(fFontSize + 3.0f);
}

void
PageView::AttachedToWindow()
{
	BView::AttachedToWindow();
	SetViewColor(B_TRANSPARENT_COLOR);
	_Paginate();
}

void
PageView::FrameResized(float newWidth, float newHeight)
{
	BView::FrameResized(newWidth, newHeight);
	if (!fFocusLocked && (std::fabs(newWidth - fLastWidth) > 2.0f
		|| std::fabs(newHeight - fLastHeight) > 2.0f)) {
		_Paginate();
		Invalidate();
		_NotifyPageChanged();
	}
}

bool
PageView::_UseTwoPages() const
{
	return fSpreadEnabled && Bounds().Width() >= 760.0f;
}

void
PageView::_ComputeSheets(BRect& leftSheet, BRect& rightSheet) const
{
	BRect bounds = Bounds();
	float padY = 20.0f;
	float availW = bounds.Width() - 48.0f;
	if (_UseTwoPages()) {
		float spreadW = availW < 360.0f ? 360.0f : availW;
		float pageW = spreadW * 0.5f;
		float left = (bounds.Width() - spreadW) * 0.5f;
		leftSheet = BRect(left, padY, left + pageW, bounds.Height() - padY);
		rightSheet = BRect(left + pageW, padY, left + spreadW,
			bounds.Height() - padY);
	} else {
		float pageW = availW;
		if (pageW < 220.0f)
			pageW = bounds.Width() - 12.0f;
		float left = (bounds.Width() - pageW) * 0.5f;
		leftSheet = BRect(left, padY, left + pageW, bounds.Height() - padY);
		rightSheet = BRect(0, 0, -1, -1);
	}
}

BRect
PageView::_TextRect(const BRect& sheet) const
{
	return BRect(sheet.left + fMarginX, sheet.top + 48.0f,
		sheet.right - fMarginX, sheet.bottom - 44.0f);
}

void
PageView::_Paginate()
{
	fLastWidth = Bounds().Width();
	fLastHeight = Bounds().Height();
	fLines.clear();
	fLinePage.clear();
	fLineOffset.clear();
	fLineEndPara.clear();

	BRect leftSheet, rightSheet;
	_ComputeSheets(leftSheet, rightSheet);
	BRect textRect = _TextRect(leftSheet);
	float maxW = textRect.Width() < 80.0f ? 80.0f : textRect.Width();

	font_height fh;
	fBodyFont.GetHeight(&fh);
	float lineStep = std::ceil(fh.ascent + fh.descent + fh.leading) + fExtraLeading;
	int32 linesPerPage = static_cast<int32>(textRect.Height() / lineStep);
	if (linesPerPage < 1)
		linesPerPage = 1;

	int32 lineOnPage = 0, pageIndex = 0;
	int32 curOffset = 0;
	auto pushLine = [&](const BString& line, bool endPara) {
		fLines.push_back(line);
		fLinePage.push_back(pageIndex);
		fLineOffset.push_back(curOffset);
		fLineEndPara.push_back(endPara);
		if (++lineOnPage >= linesPerPage) {
			lineOnPage = 0;
			++pageIndex;
		}
	};

	const char* src = fText.String();
	const char* end = src + fText.Length();
	while (src <= end) {
		int32 paraBase = static_cast<int32>(src - fText.String());
		curOffset = paraBase;
		const char* nl = std::strchr(src, '\n');
		const char* paraEnd = (nl != NULL) ? nl : end;
		BString para;
		para.SetTo(src, static_cast<int32>(paraEnd - src));
		if (para.StartsWith("TBLROW:")) {
			pushLine(para, true);
		} else if (para.FindFirst("IMG:") == 1 || para.StartsWith("IMG:")) {
			int32 colon = para.FindFirst(':');
			int idx = colon != B_ERROR ? std::atoi(para.String() + colon + 1) : -1;
			if (idx >= 0 && (size_t)idx < fBitmaps.size() && fBitmaps[idx] != NULL) {
				BRect b = fBitmaps[idx]->Bounds();
				float sc = b.Width() > maxW ? (maxW / b.Width()) : 1.0f;
				float maxH = textRect.Height() > 120.0f ? textRect.Height() * 0.85f : 320.0f;
				if (b.Height() * sc > maxH) sc = maxH / b.Height();
				int32 slots = static_cast<int32>(std::ceil((b.Height() * sc) / lineStep));
				if (slots < 4) slots = 4;
				if (slots > linesPerPage) slots = linesPerPage;
				if (lineOnPage > 0 && lineOnPage + slots > linesPerPage) {
					lineOnPage = 0; ++pageIndex;
				}
				BString tag;
				tag.SetToFormat("DRAW:%d:%d", idx, (int)slots);
				pushLine(tag, true);
				for (int32 s = 1; s < slots; ++s) pushLine(BString(""), true);
			}
		} else if (para.Length() == 0) {
			if (lineOnPage > 0)
				pushLine(BString(""), true);
		} else {
			BString current;
			int32 pos = 0;
			while (pos < para.Length()) {
				int32 wordStart = paraBase + pos;
				int32 sp = para.FindFirst(' ', pos);
				BString word;
				int32 len = (sp == B_ERROR ? para.Length() : sp) - pos;
				para.CopyInto(word, pos, len);
				pos = (sp == B_ERROR) ? para.Length() : sp + 1;
				if (word.Length() == 0)
					continue;
				if (current.Length() == 0)
					curOffset = wordStart;
				BString cand = current;
				if (cand.Length() > 0)
					cand << " ";
				cand << word;
				if (current.Length() > 0 && fBodyFont.StringWidth(StripStyleBytes(cand).String()) > maxW) {
					float used = fBodyFont.StringWidth(current.String())
						+ fBodyFont.StringWidth(" ");
					BString head, tail;
					if (SplitUtf8Word(fBodyFont, word, maxW - used, head, tail)) {
						current << " " << head;
						pushLine(current, false);
						curOffset = wordStart + (word.Length() - tail.Length());
						current = tail;
					} else {
						pushLine(current, false);
						curOffset = wordStart;
						current = word;
					}
				} else {
					current = cand;
				}
			}
			if (current.Length() > 0)
				pushLine(current, true);
		}
		if (nl == NULL)
			break;
		src = nl + 1;
	}

	fTotalPages = fLines.empty() ? 1 : (fLinePage.back() + 1);
	if (!fLineOffset.empty() && fAnchorOffset > 0) {
		fCurrentPage = 0;
		for (size_t i = 0; i < fLineOffset.size(); ++i) {
			if (fLineOffset[i] >= fAnchorOffset) {
				fCurrentPage = fLinePage[i];
				break;
			}
			fCurrentPage = fLinePage[i];
		}
	}
	if (fCurrentPage >= fTotalPages)
		fCurrentPage = fTotalPages - 1;
	if (fCurrentPage < 0)
		fCurrentPage = 0;
	if (_UseTwoPages() && (fCurrentPage % 2) != 0)
		--fCurrentPage;
}

void
PageView::SetChapterText(const char* bookTitle, const char* chapterTitle,
	const char* text, int32 initialPage, const std::vector<BookImage>* images)
{
	for (BBitmap* bm : fBitmaps) delete bm;
	fBitmaps.clear();
	if (images != NULL) {
		for (const BookImage& im : *images) {
			BMemoryIO io(im.bytes.data(), im.bytes.size());
			fBitmaps.push_back(BTranslationUtils::GetBitmap(&io));
		}
	}
	fBookTitle = bookTitle != NULL ? bookTitle : "";
	fChapterTitle = chapterTitle != NULL ? chapterTitle : "";
	fText = text != NULL ? text : "";
	fDraggingSel = false;
	fSelStartLine = -1;
	fSelEndLine = -1;
	fAnchorOffset = 0;
	fCurrentPage = initialPage >= 0 ? initialPage : 0;
	_Paginate();
	_SyncAnchorFromPage();
	Invalidate();
	_NotifyPageChanged();
}

bool
PageView::NextPage()
{
	int32 step = _UseTwoPages() ? 2 : 1;
	if (fCurrentPage + step >= fTotalPages)
		return false;
	fDraggingSel = false;
	fSelStartLine = -1;
	fSelEndLine = -1;
	fCurrentPage += step;
	_SyncAnchorFromPage();
	Invalidate();
	_NotifyPageChanged();
	return true;
}

bool
PageView::PreviousPage()
{
	int32 step = _UseTwoPages() ? 2 : 1;
	if (fCurrentPage <= 0)
		return false;
	fDraggingSel = false;
	fSelStartLine = -1;
	fSelEndLine = -1;
	fCurrentPage = fCurrentPage > step ? fCurrentPage - step : 0;
	_SyncAnchorFromPage();
	Invalidate();
	_NotifyPageChanged();
	return true;
}

void
PageView::SetSpreadEnabled(bool enabled)
{
	fSpreadEnabled = enabled;
	_Paginate();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::AdjustFontSize(float delta)
{
	float next = fFontSize + delta;
	if (next < 11.0f || next > 24.0f)
		return;
	fFontSize = next;
	_SyncFonts();
	_Paginate();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::CycleTheme()
{
	fTheme = (fTheme == PaperTheme::kCream) ? PaperTheme::kSepia
		: (fTheme == PaperTheme::kSepia ? PaperTheme::kNight : PaperTheme::kCream);
	Invalidate();
}

void
PageView::_NotifyPageChanged()
{
	if (Window() != NULL)
		Window()->PostMessage(kMsgPageChanged);
}

void
PageView::KeyDown(const char* bytes, int32 numBytes)
{
	if (numBytes == 1) {
		if (bytes[0] == B_RIGHT_ARROW || bytes[0] == B_PAGE_DOWN || bytes[0] == ' ') {
			if (!NextPage() && Window() != NULL)
				Window()->PostMessage('next');
			return;
		}
		if (bytes[0] == B_LEFT_ARROW || bytes[0] == B_PAGE_UP) {
			if (!PreviousPage() && Window() != NULL)
				Window()->PostMessage('prev');
			return;
		}
	}
	BView::KeyDown(bytes, numBytes);
}

void
PageView::_DrawSheet(const BRect& sheet, int32 pageIndex, bool isLeft,
	bool isSpread)
{
	rgb_color paper = {251, 246, 234, 255};
	rgb_color edge = {202, 193, 176, 255};
	rgb_color gutter = {232, 224, 207, 255};
	rgb_color ink = {38, 33, 27, 255};
	rgb_color meta = {125, 114, 98, 255};
	if (fTheme == PaperTheme::kSepia) {
		paper = {241, 226, 198, 255};
		edge = {184, 165, 134, 255};
		gutter = {221, 204, 173, 255};
		ink = {56, 41, 24, 255};
		meta = {122, 98, 68, 255};
	} else if (fTheme == PaperTheme::kNight) {
		paper = {34, 35, 38, 255};
		edge = {64, 66, 70, 255};
		gutter = {22, 23, 25, 255};
		ink = {220, 214, 202, 255};
		meta = {142, 136, 126, 255};
	}
	SetHighColor(paper);
	FillRect(sheet);
	SetHighColor(edge);
	StrokeRect(sheet);
	SetHighColor(gutter);
	if (!isSpread || isLeft)
		FillRect(BRect(sheet.right - 9, sheet.top + 1, sheet.right - 1, sheet.bottom - 1));
	else
		FillRect(BRect(sheet.left + 1, sheet.top + 1, sheet.left + 9, sheet.bottom - 1));
	if (pageIndex >= fTotalPages)
		return;
	bool marked = isLeft ? fBookmarkedLeft : fBookmarkedRight;
	if (marked) {
		float rx = sheet.right - 28.0f;
		BPoint pts[5] = {
			BPoint(rx, sheet.top + 1.0f),
			BPoint(rx + 14.0f, sheet.top + 1.0f),
			BPoint(rx + 14.0f, sheet.top + 30.0f),
			BPoint(rx + 7.0f, sheet.top + 23.0f),
			BPoint(rx, sheet.top + 30.0f)
		};
		SetHighColor(156, 61, 46);
		FillPolygon(pts, 5);
	}
	SetLowColor(paper);
	SetFont(&fMetaFont);
	SetHighColor(meta);
	const char* hdr = (isSpread && !isLeft && fChapterTitle.Length() > 0)
		? fChapterTitle.String() : fBookTitle.String();
	DrawString(hdr, BPoint(sheet.left + 38.0f, sheet.top + 26.0f));
	BRect textRect = _TextRect(sheet);
	float scale = 1.0f;
	if (fFocusLocked && fLastHeight > 120.0f) {
		float sy = (Bounds().Height() - 40.0f) / (fLastHeight - 40.0f);
		float sx = fLastWidth > 120.0f ? (Bounds().Width() / fLastWidth) : sy;
		scale = sx < sy ? sx : sy;
		if (scale < 1.0f) scale = 1.0f;
		if (scale > 1.65f) scale = 1.65f;
	}
	BFont bodyFont(fBodyFont);
	BFont italicFont(fItalicFont);
	BFont boldFont(fBoldFont);
	BFont headingFont(fHeadingFont);
	if (scale > 1.01f) {
		bodyFont.SetSize(fFontSize * scale);
		italicFont.SetSize(fFontSize * scale);
		boldFont.SetSize(fFontSize * scale);
		headingFont.SetSize((fFontSize + 3.0f) * scale);
	}
	SetFont(&bodyFont);
	SetHighColor(ink);
	font_height fh;
	bodyFont.GetHeight(&fh);
	float lineStep = std::ceil(fh.ascent + fh.descent + fh.leading) + fExtraLeading * scale;
	float y = textRect.top + fh.ascent;
	for (size_t i = 0; i < fLines.size(); ++i) {
		if (fLinePage[i] != pageIndex)
			continue;
		if (fSelStartLine >= 0 && fSelEndLine >= 0) {
			int32 lo = fSelStartLine < fSelEndLine ? fSelStartLine : fSelEndLine;
			int32 hi = fSelStartLine > fSelEndLine ? fSelStartLine : fSelEndLine;
			if (static_cast<int32>(i) >= lo && static_cast<int32>(i) <= hi) {
				SetHighColor(fTheme == PaperTheme::kNight
					? rgb_color{66, 86, 114, 255} : rgb_color{206, 224, 245, 255});
				FillRect(BRect(textRect.left - 2.0f, y - fh.ascent - 1.0f,
					textRect.right + 2.0f, y + fh.descent + 2.0f));
				SetHighColor(ink);
			}
		}
		if (fLines[i].StartsWith("TBLROW:")) {
			BString row(fLines[i].String() + 7);
			BRect cell(textRect.left, y - fh.ascent - 2.0f,
				textRect.right, y + fh.descent + 3.0f);
			SetHighColor(edge);
			StrokeRect(cell);
			int32 tab = row.FindFirst('\t');
			SetHighColor(ink);
			if (tab != B_ERROR) {
				BString c1, c2;
				row.CopyInto(c1, 0, tab);
				row.CopyInto(c2, tab + 1, row.Length() - tab - 1);
				float split = textRect.left + textRect.Width() * 0.28f;
				SetHighColor(edge);
				StrokeLine(BPoint(split, cell.top), BPoint(split, cell.bottom));
				SetHighColor(ink);
				DrawString(c1.String(), BPoint(textRect.left + 6.0f, y));
				DrawString(c2.String(), BPoint(split + 8.0f, y));
			} else {
				DrawString(row.String(), BPoint(textRect.left + 6.0f, y));
			}
		} else if (fLines[i].FindFirst("DRAW:") != B_ERROR) {
			int idx = 0, slots = 1;
			if (std::sscanf(fLines[i].String() + fLines[i].FindFirst("DRAW:") + 5, "%d:%d", &idx, &slots) == 2
				&& idx >= 0 && (size_t)idx < fBitmaps.size() && fBitmaps[idx] != NULL) {
				BRect sb = fBitmaps[idx]->Bounds();
				float boxH = slots * lineStep - 6.0f;
				float sc = sb.Width() > textRect.Width() ? (textRect.Width() / sb.Width()) : 1.0f;
				if (sb.Height() * sc > boxH) sc = boxH / sb.Height();
				float dw = sb.Width() * sc, dh = sb.Height() * sc;
				float dx = textRect.left + (textRect.Width() - dw) * 0.5f;
				float dy = y - fh.ascent;
				SetDrawingMode(B_OP_COPY);
				DrawBitmap(fBitmaps[idx], sb, BRect(dx, dy, dx + dw, dy + dh));
			}
		} else if (fLines[i].Length() > 0) {
			bool justify = !fLineEndPara[i];
			std::vector<BString> words;
			int32 p = 0;
			while (justify && p < fLines[i].Length()) {
				int32 sp = fLines[i].FindFirst(' ', p);
				BString w;
				int32 ln = (sp == B_ERROR ? fLines[i].Length() : sp) - p;
				fLines[i].CopyInto(w, p, ln);
				if (w.Length() > 0)
					words.push_back(w);
				p = (sp == B_ERROR) ? fLines[i].Length() : sp + 1;
			}
			float wordsW = 0.0f;
			for (const BString& w : words)
				wordsW += bodyFont.StringWidth(StripStyleBytes(w).String());
			float extra = textRect.Width() - wordsW;
			if (justify && words.size() > 1 && extra > 0.0f
				&& extra < textRect.Width() * 0.35f) {
				float gap = extra / static_cast<float>(words.size() - 1);
				float x = textRect.left;
				uint8 st = 0;
				for (const BString& w : words) {
					DrawHighlightRect(this, bodyFont, w, fHighlightTerm,
						x, y, fh, fTheme == PaperTheme::kNight);
					SetHighColor(ink);
					x = DrawStyledRun(this, w, x, y, bodyFont, italicFont, boldFont, headingFont, st) + gap;
				}
			} else {
				DrawHighlightRect(this, bodyFont, fLines[i], fHighlightTerm,
					textRect.left, y, fh, fTheme == PaperTheme::kNight);
				SetHighColor(ink);
				uint8 st = 0;
				DrawStyledRun(this, fLines[i], textRect.left, y, bodyFont, italicFont, boldFont, headingFont, st);
			}
		}
		y += lineStep;
	}
	SetFont(&fMetaFont);
	SetHighColor(meta);
	BString footer;
	footer.SetToFormat("— %d / %d —", (int)(pageIndex + 1), (int)fTotalPages);
	float fw = fMetaFont.StringWidth(footer.String());
	DrawString(footer.String(),
		BPoint(sheet.left + (sheet.Width() - fw) * 0.5f, sheet.bottom - 18.0f));
}

void
PageView::Draw(BRect updateRect)
{
	(void)updateRect;
	bool night = (fTheme == PaperTheme::kNight);
	SetHighColor(night ? rgb_color{20, 20, 22, 255} : rgb_color{214, 208, 196, 255});
	FillRect(Bounds());
	BRect leftSheet, rightSheet;
	_ComputeSheets(leftSheet, rightSheet);
	bool isSpread = rightSheet.IsValid();
	BRect book = isSpread
		? BRect(leftSheet.left, leftSheet.top, rightSheet.right, rightSheet.bottom)
		: leftSheet;
	SetHighColor(night ? rgb_color{10, 10, 12, 255} : rgb_color{178, 171, 158, 255});
	FillRect(BRect(book.left + 5, book.top + 6, book.right + 5, book.bottom + 6));
	_DrawSheet(leftSheet, fCurrentPage, true, isSpread);
	if (isSpread)
		_DrawSheet(rightSheet, fCurrentPage + 1, false, true);
	if (fShowExitCorner) {
		BRect b = Bounds();
		BRect btn(b.right - 34.0f, b.top + 8.0f, b.right - 10.0f, b.top + 32.0f);
		SetHighColor(night ? rgb_color{60, 62, 68, 255} : rgb_color{185, 176, 160, 255});
		FillRoundRect(btn, 4.0f, 4.0f);
		SetHighColor(night ? rgb_color{230, 224, 212, 255} : rgb_color{45, 38, 30, 255});
		StrokeLine(BPoint(btn.left + 7, btn.top + 7), BPoint(btn.right - 7, btn.bottom - 7));
		StrokeLine(BPoint(btn.right - 7, btn.top + 7), BPoint(btn.left + 7, btn.bottom - 7));
	}
}

void
PageView::SetFontSize(float size)
{
	if (size < 11.0f || size > 24.0f)
		return;
	fFontSize = size;
	_SyncFonts();
	_Paginate();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::SetTheme(PaperTheme theme)
{
	fTheme = theme;
	Invalidate();
}

int32
PageView::FindTextOnPage(const char* needle, int32 startPage) const
{
	if (needle == NULL || needle[0] == '\0')
		return -1;
	BString q = FoldUtf8Polish(BString(needle));
	for (size_t i = 0; i < fLines.size(); ++i) {
		if (fLinePage[i] < startPage)
			continue;
		BString line = StripStyleBytes(fLines[i]);
		if (line.EndsWith("-") && i + 1 < fLines.size()) {
			line.Truncate(line.Length() - 1);
			line << StripStyleBytes(fLines[i + 1]);
		}
		if (FoldUtf8Polish(line).FindFirst(q) != B_ERROR)
			return fLinePage[i];
	}
	return -1;
}

void
PageView::GoToPage(int32 page)
{
	if (page < 0)
		page = 0;
	if (page >= fTotalPages)
		page = fTotalPages - 1;
	if (_UseTwoPages() && (page % 2) != 0)
		--page;
	fDraggingSel = false;
	fSelStartLine = -1;
	fSelEndLine = -1;
	fCurrentPage = page;
	_SyncAnchorFromPage();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::MessageReceived(BMessage* message)
{
	if (message->what == B_MOUSE_WHEEL_CHANGED && Window() != NULL) {
		float dy = 0.0f;
		if (message->FindFloat("be:wheel_delta_y", &dy) == B_OK && dy != 0.0f) {
			Window()->PostMessage(dy > 0.0f ? 'next' : 'prev');
			return;
		}
	}
	BView::MessageReceived(message);
}

void
PageView::MouseDown(BPoint where)
{
	MakeFocus(true);
	BView::MouseDown(where);
	fSelStartLine = _LineIndexAt(where);
	fSelEndLine = fSelStartLine;
	fDraggingSel = (fSelStartLine >= 0);
	if (Window() == NULL)
		return;
	if (fShowExitCorner) {
		BRect b = Bounds();
		BRect btn(b.right - 36.0f, b.top + 6.0f, b.right - 8.0f, b.top + 34.0f);
		if (btn.Contains(where)) {
			Window()->PostMessage('tfoc');
			return;
		}
	}
	BRect lSheet, rSheet;
	_ComputeSheets(lSheet, rSheet);
	BRect lCorner(lSheet.right - 44.0f, lSheet.top, lSheet.right, lSheet.top + 44.0f);
	if (lCorner.Contains(where)) {
		BMessage bm('tbmk');
		bm.AddInt32("offset", 0);
		Window()->PostMessage(&bm);
		return;
	}
	if (rSheet.IsValid() && fCurrentPage + 1 < fTotalPages) {
		BRect rCorner(rSheet.right - 44.0f, rSheet.top, rSheet.right, rSheet.top + 44.0f);
		if (rCorner.Contains(where)) {
			BMessage bm('tbmk');
			bm.AddInt32("offset", 1);
			Window()->PostMessage(&bm);
			return;
		}
	}
	float mid = Bounds().Width() * 0.5f;
	BRect leftSheet, rightSheet;
	_ComputeSheets(leftSheet, rightSheet);
	int32 page = fCurrentPage;
	BRect sheet = leftSheet;
	if (rightSheet.IsValid() && rightSheet.Contains(where)) {
		sheet = rightSheet;
		page = fCurrentPage + 1;
	}
	BRect tr = _TextRect(sheet);
	font_height fh;
	fBodyFont.GetHeight(&fh);
	float step = std::ceil(fh.ascent + fh.descent + fh.leading) + fExtraLeading;
	float lineY = tr.top;
	for (size_t i = 0; i < fLines.size(); ++i) {
		if (fLinePage[i] != page) continue;
		float top = lineY - 2.0f;
		float bot = lineY + step - 2.0f;
		lineY += step;
		if (where.y >= top && where.y < bot) {
			BString clean = StripStyleBytes(fLines[i]);
			int32 lb = clean.FindFirst('[');
			int32 rb = lb != B_ERROR ? clean.FindFirst(']', lb + 1) : B_ERROR;
			if (lb != B_ERROR && rb != B_ERROR && rb - lb <= 10) {
				BString ref;
				clean.CopyInto(ref, lb + 1, rb - lb - 1);
				BMessage jump('link');
				jump.AddString("ref", ref.String());
				Window()->PostMessage(&jump);
				return;
			}
			BString trimmed(clean);
			trimmed.Trim();
			if (trimmed.Length() >= 3 && trimmed.Length() <= 64) {
				BMessage tocJump('tocj');
				tocJump.AddString("title", trimmed.String());
				Window()->PostMessage(&tocJump);
				return;
			}
			break;
		}
	}
	if (fSelStartLine != fSelEndLine) return;
	if (where.x < mid * 0.85f)
		Window()->PostMessage('prev');
	else if (where.x > mid * 1.15f)
		Window()->PostMessage('next');
}

void
PageView::CycleFontFamily()
{
	fFontFamilyIdx = (fFontFamilyIdx + 1) % 3;
	_SyncFonts();
	_Paginate();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::CycleLineSpacing()
{
	fExtraLeading = (fExtraLeading < 5.0f) ? 6.0f : ((fExtraLeading < 9.0f) ? 10.0f : 3.0f);
	_Paginate();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::CycleMargins()
{
	fMarginX = (fMarginX < 30.0f) ? 38.0f : ((fMarginX < 50.0f) ? 58.0f : 22.0f);
	_Paginate();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::SetTypography(int32 familyIdx, float extraLeading, float marginX)
{
	fFontFamilyIdx = (familyIdx >= 0 && familyIdx < 3) ? familyIdx : 0;
	fExtraLeading = (extraLeading >= 2.0f && extraLeading <= 16.0f) ? extraLeading : 6.0f;
	fMarginX = (marginX >= 16.0f && marginX <= 90.0f) ? marginX : 38.0f;
	_SyncFonts();
	_Paginate();
	Invalidate();
	_NotifyPageChanged();
}

void
PageView::SetHighlight(const char* needle)
{
	BString next(needle != NULL ? needle : "");
	if (fHighlightTerm == next)
		return;
	fHighlightTerm = next;
	Invalidate();
}

void
PageView::SetShowExitCorner(bool show)
{
	fShowExitCorner = show;
	Invalidate();
}

void
PageView::SetBookmarked(bool leftPage, bool rightPage)
{
	if (fBookmarkedLeft == leftPage && fBookmarkedRight == rightPage)
		return;
	fBookmarkedLeft = leftPage;
	fBookmarkedRight = rightPage;
	Invalidate();
}

BString
PageView::PageSnippet(int32 page, int32 maxChars) const
{
	BString out;
	for (size_t i = 0; i < fLines.size() && out.CountChars() < maxChars; ++i) {
		if (fLinePage[i] != page)
			continue;
		BString clean = StripStyleBytes(fLines[i]);
		clean.Trim();
		if (clean.Length() == 0 || clean.StartsWith("DRAW:")
			|| clean.StartsWith("TBLROW:"))
			continue;
		if (out.Length() > 0)
			out << " ";
		out << clean;
	}
	if (out.CountChars() > maxChars) {
		BString cut;
		out.CopyCharsInto(cut, 0, maxChars);
		return cut;
	}
	return out;
}

void
PageView::_SyncAnchorFromPage()
{
	for (size_t i = 0; i < fLinePage.size(); ++i) {
		if (fLinePage[i] == fCurrentPage) {
			fAnchorOffset = fLineOffset[i];
			return;
		}
	}
	fAnchorOffset = 0;
}

void
PageView::SetFocusLocked(bool locked)
{
	fFocusLocked = locked;
	Invalidate();
}

int32
PageView::_LineIndexAt(BPoint where) const
{
	BRect leftSheet, rightSheet;
	_ComputeSheets(leftSheet, rightSheet);
	int32 page = fCurrentPage;
	BRect sheet = leftSheet;
	if (rightSheet.IsValid() && rightSheet.Contains(where)) {
		sheet = rightSheet;
		page = fCurrentPage + 1;
	}
	BRect tr = _TextRect(sheet);
	font_height fh;
	fBodyFont.GetHeight(&fh);
	float step = std::ceil(fh.ascent + fh.descent + fh.leading) + fExtraLeading;
	float lineY = tr.top;
	for (size_t i = 0; i < fLines.size(); ++i) {
		if (fLinePage[i] != page) continue;
		if (where.y >= lineY - 2.0f && where.y < lineY + step - 2.0f)
			return static_cast<int32>(i);
		lineY += step;
	}
	return -1;
}

void
PageView::MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
{
	(void)transit;
	(void)drag;
	if (!fDraggingSel) return;
	int32 idx = _LineIndexAt(where);
	if (idx >= 0 && idx != fSelEndLine) {
		fSelEndLine = idx;
		Invalidate();
	}
}

void
PageView::MouseUp(BPoint where)
{
	(void)where;
	fDraggingSel = false;
}

BString
PageView::SelectedText() const
{
	if (fSelStartLine < 0 || fSelEndLine < 0 || fSelStartLine == fSelEndLine)
		return BString();
	int32 lo = fSelStartLine < fSelEndLine ? fSelStartLine : fSelEndLine;
	int32 hi = fSelStartLine > fSelEndLine ? fSelStartLine : fSelEndLine;
	BString out;
	bool prevEndedPara = false;
	for (int32 i = lo; i <= hi && static_cast<size_t>(i) < fLines.size(); ++i) {
		BString clean = StripStyleBytes(fLines[i]);
		clean.Trim();
		if (clean.Length() == 0 || clean.StartsWith("DRAW:") || clean.StartsWith("TBLROW:")) {
			prevEndedPara = true;
			continue;
		}
		if (out.Length() > 1 && out.EndsWith("-")
			&& out[out.Length() - 2] != ' ') {
			out.Truncate(out.Length() - 1);
		} else if (out.Length() > 0) {
			out << (prevEndedPara ? "\n\n" : " ");
		}
		out << clean;
		prevEndedPara = fLineEndPara[i];
	}
	return out;
}

void
PageView::CopySelection() const
{
	BString txt = SelectedText();
	if (txt.Length() == 0 || !be_clipboard->Lock()) return;
	be_clipboard->Clear();
	BMessage* clip = be_clipboard->Data();
	if (clip != NULL) {
		clip->AddData("text/plain", B_MIME_TYPE, txt.String(), txt.Length());
		be_clipboard->Commit();
	}
	be_clipboard->Unlock();
}
