/*
 * progress.h: a window for work that takes a while (opening a long post on
 * a 68000, or over AppleShare): what's happening, a bar, and Cancel. It
 * shows only once the work has gone on for a second, so a quick job never
 * flashes it; Cancel, Command-period and Escape stop the work.
 */
#ifndef TOPICA_PROGRESS_H
#define TOPICA_PROGRESS_H

#include <Quickdraw.h>

/* Work begins: msg is what it is ("Opening \322post.md\323\311") */
void ProgressBegin(const char *msg);

/* done of total: 0 when the writer asked to stop (keep going otherwise) */
Boolean ProgressStep(long done, long total);

/* The work is over: the window goes */
void ProgressEnd(void);

#endif
