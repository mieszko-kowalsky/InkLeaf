#include "IconWidgets.h"

#include <Menu.h>
#include <Window.h>

namespace {

void
DrawGlyph(BView* v, InkIcon icon, float s)
{
	float p = s * 0.22f;
	float q = s - p;
	float mid = s * 0.5f;
	v->SetPenSize(s >= 22.0f ? 1.7f : 1.3f);

	switch (icon) {
		case InkIcon::kOpen:
		{
			BPoint pts[5] = {
				BPoint(p, p + s * 0.14f),
				BPoint(p + s * 0.22f, p + s * 0.14f),
				BPoint(p + s * 0.30f, p + s * 0.24f),
				BPoint(q, p + s * 0.24f),
				BPoint(q, q - s * 0.06f)
			};
			v->StrokeLine(pts[0], pts[1]);
			v->StrokeLine(pts[1], pts[2]);
			v->StrokeLine(pts[2], pts[3]);
			v->StrokeLine(pts[3], pts[4]);
			v->StrokeLine(pts[4], BPoint(p, q - s * 0.06f));
			v->StrokeLine(BPoint(p, q - s * 0.06f), pts[0]);
			break;
		}

		case InkIcon::kToc:
			for (int i = 0; i < 3; ++i) {
				float y = p + s * (0.12f + i * 0.17f);
				v->FillEllipse(BPoint(p + 1.5f, y), 1.3f, 1.3f);
				v->StrokeLine(BPoint(p + s * 0.18f, y), BPoint(q, y));
			}
			break;

		case InkIcon::kSpread:
			v->StrokeRect(BRect(p, p + s * 0.08f, mid - 1.0f, q - s * 0.08f));
			v->StrokeRect(BRect(mid + 1.0f, p + s * 0.08f, q, q - s * 0.08f));
			break;

		case InkIcon::kFontSmaller:
			v->StrokeLine(BPoint(p + s * 0.06f, q - s * 0.08f),
				BPoint(mid - s * 0.08f, p + s * 0.12f));
			v->StrokeLine(BPoint(mid - s * 0.08f, p + s * 0.12f),
				BPoint(mid + s * 0.08f, q - s * 0.08f));
			v->StrokeLine(BPoint(p + s * 0.14f, mid + s * 0.08f),
				BPoint(mid + s * 0.02f, mid + s * 0.08f));
			v->StrokeLine(BPoint(mid + s * 0.14f, mid),
				BPoint(q, mid));
			break;

		case InkIcon::kFontLarger:
			v->StrokeLine(BPoint(p + s * 0.04f, q - s * 0.08f),
				BPoint(mid - s * 0.10f, p + s * 0.10f));
			v->StrokeLine(BPoint(mid - s * 0.10f, p + s * 0.10f),
				BPoint(mid + s * 0.06f, q - s * 0.08f));
			v->StrokeLine(BPoint(p + s * 0.11f, mid + s * 0.08f),
				BPoint(mid, mid + s * 0.08f));
			v->StrokeLine(BPoint(mid + s * 0.14f, mid), BPoint(q, mid));
			v->StrokeLine(BPoint(mid + s * 0.22f, mid - s * 0.08f),
				BPoint(mid + s * 0.22f, mid + s * 0.08f));
			break;

		case InkIcon::kTheme:
			v->StrokeEllipse(BPoint(mid, mid), s * 0.25f, s * 0.25f);
			v->FillArc(BPoint(mid, mid), s * 0.25f, s * 0.25f, 90.0f, 180.0f);
			break;

		case InkIcon::kPrev:
			v->StrokeLine(BPoint(mid + s * 0.10f, p + s * 0.08f),
				BPoint(mid - s * 0.12f, mid));
			v->StrokeLine(BPoint(mid - s * 0.12f, mid),
				BPoint(mid + s * 0.10f, q - s * 0.08f));
			break;

		case InkIcon::kNext:
			v->StrokeLine(BPoint(mid - s * 0.10f, p + s * 0.08f),
				BPoint(mid + s * 0.12f, mid));
			v->StrokeLine(BPoint(mid + s * 0.12f, mid),
				BPoint(mid - s * 0.10f, q - s * 0.08f));
			break;

		case InkIcon::kSearch:
			v->StrokeEllipse(BPoint(mid - s * 0.06f, mid - s * 0.06f),
				s * 0.19f, s * 0.19f);
			v->StrokeLine(BPoint(mid + s * 0.08f, mid + s * 0.08f),
				BPoint(q, q));
			break;

		case InkIcon::kBookmark:
			v->StrokeLine(BPoint(p + s * 0.08f, p), BPoint(q - s * 0.08f, p));
			v->StrokeLine(BPoint(q - s * 0.08f, p), BPoint(q - s * 0.08f, q));
			v->StrokeLine(BPoint(q - s * 0.08f, q), BPoint(mid, q - s * 0.16f));
			v->StrokeLine(BPoint(mid, q - s * 0.16f), BPoint(p + s * 0.08f, q));
			v->StrokeLine(BPoint(p + s * 0.08f, q), BPoint(p + s * 0.08f, p));
			break;

		case InkIcon::kBookmarkNext:
			v->StrokeLine(BPoint(p + s * 0.04f, p), BPoint(mid + s * 0.02f, p));
			v->StrokeLine(BPoint(mid + s * 0.02f, p), BPoint(mid + s * 0.02f, q));
			v->StrokeLine(BPoint(mid + s * 0.02f, q), BPoint(p + s * 0.04f, p));
			v->StrokeLine(BPoint(mid + s * 0.12f, mid - s * 0.10f), BPoint(q, mid));
			v->StrokeLine(BPoint(q, mid), BPoint(mid + s * 0.12f, mid + s * 0.10f));
			break;

		case InkIcon::kFocus:
			v->StrokeLine(BPoint(p, p + s * 0.16f), BPoint(p, p));
			v->StrokeLine(BPoint(p, p), BPoint(p + s * 0.16f, p));
			v->StrokeLine(BPoint(q - s * 0.16f, q), BPoint(q, q));
			v->StrokeLine(BPoint(q, q), BPoint(q, q - s * 0.16f));
			break;

		case InkIcon::kRecent:
			v->StrokeEllipse(BPoint(mid, mid), s * 0.25f, s * 0.25f);
			v->StrokeLine(BPoint(mid, mid), BPoint(mid, p + s * 0.12f));
			v->StrokeLine(BPoint(mid, mid), BPoint(mid + s * 0.14f, mid + s * 0.06f));
			break;

		case InkIcon::kInfo:
			v->StrokeEllipse(BPoint(mid, mid), s * 0.27f, s * 0.27f);
			v->FillEllipse(BPoint(mid, p + s * 0.14f), 1.0f, 1.0f);
			v->StrokeLine(BPoint(mid, mid - s * 0.02f),
				BPoint(mid, q - s * 0.11f));
			break;

		case InkIcon::kFontFamily:
			v->StrokeLine(BPoint(p + s * 0.12f, q - s * 0.06f), BPoint(mid, p + s * 0.08f));
			v->StrokeLine(BPoint(mid, p + s * 0.08f), BPoint(q - s * 0.12f, q - s * 0.06f));
			v->StrokeLine(BPoint(p + s * 0.22f, mid + s * 0.08f), BPoint(q - s * 0.22f, mid + s * 0.08f));
			break;

		case InkIcon::kLineSpacing:
			for (int i = 0; i < 3; ++i) {
				float y = p + s * (0.10f + i * 0.19f);
				v->StrokeLine(BPoint(p + s * 0.22f, y), BPoint(q, y));
			}
			v->StrokeLine(BPoint(p + s * 0.06f, p + s * 0.08f), BPoint(p + s * 0.06f, q - s * 0.08f));
			break;

		case InkIcon::kMargins:
			v->StrokeLine(BPoint(p, p), BPoint(p, q));
			v->StrokeLine(BPoint(q, p), BPoint(q, q));
			v->StrokeLine(BPoint(p + s * 0.16f, mid - s * 0.10f), BPoint(q - s * 0.16f, mid - s * 0.10f));
			v->StrokeLine(BPoint(p + s * 0.16f, mid + s * 0.10f), BPoint(q - s * 0.16f, mid + s * 0.10f));
			break;

		case InkIcon::kQuit:
			v->StrokeLine(BPoint(p + 1.0f, p + 1.0f), BPoint(q - 1.0f, q - 1.0f));
			v->StrokeLine(BPoint(q - 1.0f, p + 1.0f), BPoint(p + 1.0f, q - 1.0f));
			break;
	}
}

} // namespace

BBitmap*
CreateInkIcon(InkIcon icon, float size, rgb_color color)
{
	BRect rect(0, 0, size - 1.0f, size - 1.0f);
	BBitmap* bitmap = new BBitmap(rect, B_RGBA32, true);
	BView* canvas = new BView(rect, "iconCanvas", B_FOLLOW_ALL, 0);
	bitmap->Lock();
	bitmap->AddChild(canvas);
	canvas->SetHighColor(0, 0, 0, 0);
	canvas->FillRect(rect);
	canvas->SetDrawingMode(B_OP_ALPHA);
	canvas->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
	canvas->SetHighColor(color);
	DrawGlyph(canvas, icon, size);
	canvas->Sync();
	bitmap->RemoveChild(canvas);
	delete canvas;
	bitmap->Unlock();
	return bitmap;
}

IconButton::IconButton(const char* name, InkIcon icon, const char* tooltip,
	BMessage* message, float size)
	:
	BControl(name, "", message, B_WILL_DRAW),
	fIcon(icon),
	fSize(size),
	fHover(false),
	fPressed(false),
	fActive(false),
	fBitmap(NULL)
{
	SetToolTip(tooltip);
	_RebuildBitmap();
}

IconButton::~IconButton()
{
	delete fBitmap;
}

void
IconButton::_RebuildBitmap()
{
	delete fBitmap;
	rgb_color fg = ui_color(B_CONTROL_TEXT_COLOR);
	if (fActive)
		fg = {251, 246, 234, 255};
	fBitmap = CreateInkIcon(fIcon, fSize, fg);
}

void
IconButton::SetActive(bool active)
{
	if (fActive == active)
		return;
	fActive = active;
	_RebuildBitmap();
	Invalidate();
}

void
IconButton::SetIcon(InkIcon icon)
{
	fIcon = icon;
	_RebuildBitmap();
	Invalidate();
}

BSize
IconButton::MinSize()
{
	return BSize(fSize, fSize);
}

BSize
IconButton::MaxSize()
{
	return BSize(fSize, fSize);
}

BSize
IconButton::PreferredSize()
{
	return BSize(fSize, fSize);
}

void
IconButton::Draw(BRect updateRect)
{
	(void)updateRect;
	BRect b = Bounds();
	rgb_color bg = ui_color(B_PANEL_BACKGROUND_COLOR);
	if (fActive)
		bg = {104, 88, 66, 255};
	else if (fPressed)
		bg = tint_color(bg, B_DARKEN_2_TINT);
	else if (fHover)
		bg = tint_color(bg, B_LIGHTEN_1_TINT);

	SetHighColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	FillRect(b);
	SetHighColor(bg);
	FillRoundRect(b.InsetByCopy(1, 1), 5, 5);

	if (fBitmap != NULL) {
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
		DrawBitmap(fBitmap, BPoint(0, 0));
		SetDrawingMode(B_OP_COPY);
	}
}

void
IconButton::MouseDown(BPoint where)
{
	(void)where;
	if (!IsEnabled())
		return;
	fPressed = true;
	SetMouseEventMask(B_POINTER_EVENTS, B_NO_POINTER_HISTORY);
	Invalidate();
}

void
IconButton::MouseUp(BPoint where)
{
	if (!fPressed)
		return;
	fPressed = false;
	if (Bounds().Contains(where) && IsEnabled())
		Invoke();
	Invalidate();
}

void
IconButton::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	(void)where;
	(void)dragMessage;
	fHover = (transit == B_ENTERED_VIEW || transit == B_INSIDE_VIEW);
	Invalidate();
}

IconMenuItem::IconMenuItem(const char* label, InkIcon icon, BMessage* message,
	char shortcut, uint32 modifiers)
	:
	BMenuItem(label, message, shortcut, modifiers),
	fIconBitmap(CreateInkIcon(icon, 16.0f, ui_color(B_MENU_ITEM_TEXT_COLOR)))
{
}

IconMenuItem::IconMenuItem(BMenu* submenu, InkIcon icon)
	:
	BMenuItem(submenu),
	fIconBitmap(CreateInkIcon(icon, 16.0f, ui_color(B_MENU_ITEM_TEXT_COLOR)))
{
}

IconMenuItem::~IconMenuItem()
{
	delete fIconBitmap;
}

void
IconMenuItem::GetContentSize(float* width, float* height)
{
	BMenuItem::GetContentSize(width, height);
	if (width != NULL)
		*width += 22.0f;
	if (height != NULL && *height < 18.0f)
		*height = 18.0f;
}

void
IconMenuItem::DrawContent()
{
	BMenu* menu = Menu();
	BPoint loc = ContentLocation();
	if (menu != NULL && fIconBitmap != NULL) {
		menu->SetDrawingMode(B_OP_ALPHA);
		menu->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
		menu->DrawBitmap(fIconBitmap, BPoint(loc.x, loc.y - 1.0f));
		menu->SetDrawingMode(B_OP_COPY);
		menu->MovePenTo(loc.x + 22.0f, loc.y);
	}
	BMenuItem::DrawContent();
}
