/* progress.c: see progress.h. */
#include <Quickdraw.h>
#include <Windows.h>
#include <Dialogs.h>
#include <Events.h>
#include <Multiverse.h>
#include <ToolUtils.h>
#include <string.h>

#include "progress.h"
#include "util.h"

enum { kText = 1, kBar = 2, kStop = 3 };      /* the Cancel button */
enum { kShowAfter = 60, kLookEvery = 6 };   /* ticks */

static Boolean gActive, gStopped;
static DialogPtr gDlg;
static unsigned long gStart, gLooked;
static char gMsg[200];
static long gDone, gTotal;

static void DrawBar(void)
{
	short type;
	Handle h;
	Rect r, fill;

	GetDialogItem(gDlg, kBar, &type, &h, &r);
	PenNormal();
	FrameRect(&r);
	InsetRect(&r, 1, 1);
	fill = r;
	if (gTotal > 0)
		fill.right = (short) (r.left + (long) (r.right - r.left) * (gDone > gTotal ? gTotal : gDone) / gTotal);
	else
		fill.right = r.left;
	PaintRect(&fill);
	r.left = fill.right;
	EraseRect(&r);
}

static void Show(void)
{
	GrafPtr save;

	NoDialogHelp();
	gDlg = GetNewDialog(kProgressDialog, NULL, (WindowPtr) -1L);
	if (gDlg == NULL)
		return;
	SetItemText(gDlg, kText, gMsg);
	CenterWindow(gDlg);
	ShowWindow(gDlg);
	GetPort(&save);
	SetPort(gDlg);
	DrawDialog(gDlg);
	DrawBar();
	SetPort(save);
}

/* Cancel, Command-period or Escape since we last looked */
static Boolean AskedToStop(void)
{
	EventRecord e;
	GrafPtr save;

	while (GetNextEvent(keyDownMask | mDownMask, &e)) {
		if (e.what == keyDown) {
			char c = (char) (e.message & charCodeMask);
			if (c == 0x1B || ((e.modifiers & cmdKey) && c == '.')) {
				if (gDlg != NULL)
					FlashButton(gDlg, kStop);
				return true;
			}
		} else if (gDlg != NULL) {
			WindowPtr w;
			if (FindWindow(e.where, &w) == inContent && w == (WindowPtr) gDlg) {
				short type;
				Handle h;
				Rect r;
				Point p = e.where;
				Boolean hit = false;
				GetPort(&save);
				SetPort(gDlg);
				GlobalToLocal(&p);
				GetDialogItem(gDlg, kStop, &type, &h, &r);
				if (PtInRect(p, &r))
					hit = TrackControl((ControlHandle) h, p, NULL) != 0;
				SetPort(save);
				if (hit)
					return true;
			}
		}
	}
	return false;
}

void ProgressBegin(const char *msg)
{
	strncpy(gMsg, msg, sizeof(gMsg) - 1);
	gMsg[sizeof(gMsg) - 1] = '\0';
	gActive = true;
	gStopped = false;
	gDlg = NULL;
	gStart = gLooked = TickCount();
	gDone = gTotal = 0;
}

Boolean ProgressStep(long done, long total)
{
	unsigned long now = TickCount();
	GrafPtr save;

	if (!gActive)
		return true;
	gDone = done;
	gTotal = total;
	if (gDlg == NULL && now - gStart >= kShowAfter && done < total)
		Show();
	if (gDlg != NULL) {
		GetPort(&save);
		SetPort(gDlg);
		DrawBar();
		SetPort(save);
	}
	if (now - gLooked >= kLookEvery) {
		gLooked = now;
		if (AskedToStop())
			gStopped = true;
		SetCursor(*GetCursor(watchCursor));     /* the dialog or a click may have changed it */
	}
	return !gStopped;
}

void ProgressEnd(void)
{
	if (gDlg != NULL)
		DisposeDialog(gDlg);
	gDlg = NULL;
	gActive = false;
}
