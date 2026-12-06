/*
 * print.c: Page Setup, Print and Export HTML (see print.h).
 */
#include <Quickdraw.h>
#include <Fonts.h>
#include <Memory.h>
#include <Multiverse.h>
#include <ToolUtils.h>
#include <string.h>
#include <stdio.h>

#include "../core/fmt.h"
#include "../core/imgpath.h"
#include "../core/mdhtml.h"
#include "../core/textconv.h"
#include "editor.h"
#include "fileio.h"
#include "images.h"
#include "page.h"
#include "print.h"
#include "util.h"

enum { kMargin = 36, kFooter = 18 };

static THPrint gPrint;

/* The print record, made once and kept for the session */
static Boolean PrintRecord(void)
{
	if (gPrint == NULL) {
		gPrint = (THPrint) NewHandleClear(sizeof(TPrint));
		if (gPrint == NULL)
			return false;
		PrintDefault(gPrint);
	}
	return true;
}

/* Opens the Printing Manager; an alert when it can't */
static Boolean OpenPrinting(void)
{
	PrOpen();
	if (PrError() != noErr) {
		PrClose();
		ShowNote("Topica can\xD5t print: choose a printer in the Chooser first.");
		return false;
	}
	if (!PrintRecord()) {
		PrClose();
		ErrorAlert("The post couldn\xD5t be printed.", memFullErr);
		return false;
	}
	return true;
}

void PrintPageSetup(void)
{
	if (!OpenPrinting())
		return;
	(void) PrStlDialog(gPrint);
	PrClose();
}

static void Footer(const Rect *r, short number)
{
	char s[16];
	short w;

	tp_sprintf(s, "%d", number);
	TextFont(kGeneva);
	TextSize(9);
	TextFace(0);
	w = TextWidth(s, 0, (short) strlen(s));
	MoveTo((short) ((r->left + r->right - w) / 2), (short) (r->bottom - 4));
	DrawText(s, 0, (short) strlen(s));
}

/* Printing "the post": its window's title, cut short */
static void PostName(Doc *d, char *out)
{
	Str255 title;
	char name[64];

	GetWTitle(DocWindow(d), title);
	CStr(name, title);
	if (strlen(name) > 40)
		strcpy(name + 37, "\xC9");
	tp_sprintf(out, "Printing \xD2%s\xD3. To stop, press Command-period.", name);
}

void PrintDoc(Doc *d)
{
	Editor *ed = DocEditor(d);
	TPPrPort port;
	TPrStatus status;
	Page *pg;
	GrafPtr save;
	Rect r, body, clip;
	const char *text;
	long n, top, bottom, height, shift;
	Boolean redraw;
	short number = 1;
	OSErr err;
	WindowPtr front;
	Str255 frontTitle, title;
	DialogPtr showing;
	char msg[120];

	/* the job is named after the front window when printing begins: the
	   post's, not the preview's */
	front = FrontWindow();
	GetWTitle(DocWindow(d), title);
	if (front != NULL && front != DocWindow(d)) {
		GetWTitle(front, frontTitle);
		SetWTitle(front, title);
	}
	showing = NULL;
	if (!OpenPrinting())
		goto done;
	(void) PrValidate(gPrint);
	if (!PrJobDialog(gPrint)) {
		PrClose();
		goto done;
	}
	pg = PageNew();
	if (pg == NULL) {
		PrClose();
		ErrorAlert("The post couldn\xD5t be printed.", memFullErr);
		goto done;
	}
	GetPort(&save);
	SetCursor(*GetCursor(watchCursor));
	{
		FileRef f;
		ImgSetBase(DocFile(d, &f) ? &f : NULL);
	}
	text = EdLockText(ed);
	n = EdLength(ed);
	port = PrOpenDoc(gPrint, NULL, NULL);
	if (PrError() == noErr) {
		/* what's happening, and how to stop it, while the pages go out */
		NoDialogHelp();
		showing = GetNewDialog(kPrintingDialog, NULL, (WindowPtr) -1);
		if (showing != NULL) {
			PostName(d, msg);
			SetItemText(showing, 1, msg);
			CenterWindow(showing);
			ShowWindow(showing);
			DrawDialog(showing);
		}
		SetPort(&port->gPort);
		r = (**gPrint).prInfo.rPage;
		InsetRect(&r, kMargin, kMargin / 2);
		body = r;
		body.bottom -= kFooter;
		if (PageLayout(pg, text, n, (short) (r.right - r.left), 0, n, 0)
				&& PageRefine(pg, text, n, 0, 0, -1, &shift, &redraw)) {
			height = PageHeight(pg);
			for (top = 0; top < height && PrError() == noErr; top = bottom, number++) {
				bottom = PageBreak(pg, text, n, top, top + (body.bottom - body.top));
				DLOG(("Print: page %d, %ld to %ld of %ld, loop %d", number, top, bottom, height,
					(int) (**gPrint).prJob.bJDocLoop));
				PrOpenPage(port, NULL);
				if (PrError() == noErr) {
					clip = body;
					clip.bottom = (short) (body.top + (bottom - top));
					ClipRect(&clip);
					PageDraw(pg, text, n, top, &clip, false);
					ClipRect(&r);
					Footer(&r, number);
				}
				PrClosePage(port);
				DLOG(("Print: page %d closed, error %d", number, PrError()));
			}
		} else {
			PrSetError(memFullErr);
		}
	}
	PrCloseDoc(port);
	if (PrError() == noErr && (**gPrint).prJob.bJDocLoop == bSpoolLoop)
		PrPicFile(gPrint, NULL, NULL, NULL, &status);
	err = PrError();
	PrClose();
	EdUnlockText(ed);
	PageDispose(pg);
	if (showing != NULL)
		DisposeDialog(showing);
	SetPort(save);
	InitCursor();
	if (err != noErr && err != iPrAbort)
		ErrorAlert("The post couldn\xD5t be printed.", err);
done:
	if (front != NULL && front != DocWindow(d))
		SetWTitle(front, frontTitle);
}

/* ---- Export HTML ---- */

/* The window's name with .html for .md: "post.md" is "post.html" */
static void HtmlName(Doc *d, char *out)
{
	Str255 title;
	char *dot;

	GetWTitle(DocWindow(d), title);
	CStr(out, title);
	dot = strrchr(out, '.');
	if (dot != NULL && (strcmp(dot, ".md") == 0 || strcmp(dot, ".markdown") == 0 || strcmp(dot, ".txt") == 0))
		*dot = '\0';
	out[26] = '\0';
	strcat(out, ".html");
}

/* The page's folder while it's written, for its pictures' addresses */
static short gPageVRef;
static long gPageDir;

enum { kMaxDepth = 32 };

/* dir and the folders above it to the disk's top: ids[0] is dir. The count,
   or -1 when it can't be read */
static short Chain(short vRef, long dir, long *ids)
{
	short k = 0;
	long id, parent;

	while (k < kMaxDepth) {
		if (FileFolder(vRef, dir, &id, &parent, NULL) != noErr)
			return -1;
		ids[k++] = id;
		if (parent <= 1)
			return k;
		dir = parent;
	}
	return -1;
}

/* A name, URL-encoded, then sep, onto out at *o */
static Boolean AddName(const unsigned char *name, const char *sep, char *out, int *o, int cap)
{
	int len = ip_url_name((const char *) name + 1, name[0], out + *o, cap - *o);
	int s = (int) strlen(sep);

	if (len < 0 || *o + len + s >= cap)
		return false;
	*o += len;
	memcpy(out + *o, sep, (size_t) s + 1);
	*o += s;
	return true;
}

/* A picture the preview finds on the Mac gets an address from the page's
   folder ("../assets/x.jpg"), or from its disk's top on another disk
   ("file:///Disk/x.jpg"), so the page opened from the disk shows it; any
   other keeps the post's (mdhtml.h) */
static int PageImage(void *ctx, const char *url, char *out, int cap)
{
	static long pic[kMaxDepth], page[kMaxDepth];
	FileRef f;
	Str63 name;
	long id, parent;
	short np, ne, i, j, up = 0, down = -1;
	int o = 0;

	(void) ctx;
	if (!ImgFile(url, (long) strlen(url), &f))
		return 0;
	if ((np = Chain(f.vRefNum, f.dirID, pic)) < 0)
		return 0;
	if (f.vRefNum == gPageVRef && (ne = Chain(gPageVRef, gPageDir, page)) > 0) {
		/* the nearest folder both are in */
		for (i = 0; i < np && down < 0; i++)
			for (j = 0; j < ne; j++)
				if (pic[i] == page[j]) {
					down = i;
					up = j;
					break;
				}
	}
	if (down < 0) {
		if (cap < 9)
			return 0;
		strcpy(out, "file:///");
		o = 8;
		down = np;                      /* from the disk, named as its top folder is */
	}
	for (j = 0; j < up; j++) {
		if (o + 3 >= cap)
			return 0;
		memcpy(out + o, "../", 4);
		o += 3;
	}
	for (i = (short) (down - 1); i >= 0; i--)
		if (FileFolder(f.vRefNum, pic[i], &id, &parent, name) != noErr || !AddName(name, "/", out, &o, cap))
			return 0;
	return AddName(f.name, "", out, &o, cap) ? 1 : 0;
}

void ExportHTML(Doc *d)
{
	Editor *ed = DocEditor(d);
	FileRef f;
	char name[64];
	const char *text;
	unsigned char *cls;
	Ptr html = NULL, out = NULL;
	long n = EdLength(ed), len, size = 0;
	OSErr err = memFullErr;

	HtmlName(d, name);
	if (!FileAskSave("Export the post as HTML:", name, &f))
		return;
	SetCursor(*GetCursor(watchCursor));
	{
		FileRef post;
		ImgSetBase(DocFile(d, &post) ? &post : NULL);
	}
	gPageVRef = f.vRefNum;
	gPageDir = f.dirID;
	if (FileRealFolder(&gPageVRef, &gPageDir) != noErr)
		gPageVRef = 0;                  /* no folder: pictures on another disk's terms */
	cls = (unsigned char *) NewPtr(n > 0 ? n : 1);
	if (cls != NULL) {
		text = EdLockText(ed);
		len = mh_page_images(text, n, cls, NULL, 0, PageImage, NULL);
		html = NewPtr(len);
		if (html != NULL)
			(void) mh_page_images(text, n, cls, html, len, PageImage, NULL);
		EdUnlockText(ed);
		DisposePtr((Ptr) cls);
	}
	if (html != NULL) {
		/* already ASCII (mdhtml.h): only the line ends change. Not UTF-8,
		   which would turn the post's entities into bytes old browsers
		   can't read */
		size = tc_to_disk(html, len, NULL, 0, 0, 1);
		out = NewPtr(size > 0 ? size : 1);
		if (out != NULL)
			(void) tc_to_disk(html, len, out, size, 0, 1);
		DisposePtr(html);
	}
	if (out != NULL) {
		err = FileWrite(&f, out, size, 'TEXT', 'ttxt');
		DisposePtr(out);
	}
	InitCursor();
	if (err != noErr) {
		char what[128];
		CStr(name, f.name);
		tp_sprintf(what, "\xD2%s\xD3 couldn\xD5t be saved.", name);
		ErrorAlert(what, err);
	}
}
