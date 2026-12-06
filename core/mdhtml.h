/*
 * mdhtml.h: Export HTML. A post as a web page of its own: the head from
 * the front matter, then the Markdown as HTML, the way mdpage reads it.
 * HTML in the post stays HTML; Liquid can't run here and shows as text.
 * The output is ASCII with LF line ends: a Mac Roman character past ASCII
 * is a decimal reference, by its Windows-1252 number where it has one
 * ("&#149;" for the bullet: Netscape 2 knows no reference past 255, and
 * browsers today read 128-159 the same way), else Latin-1 or Unicode. The
 * post's own entities stay as they are.
 */
#ifndef TOPICA_MDHTML_H
#define TOPICA_MDHTML_H

/* The page into out, up to cap bytes (out NULL measures). cls is scratch,
   n bytes. Returns the length, or -1 when it doesn't fit. */
long mh_page(const char *text, long n, unsigned char *cls, char *out, long cap);

#endif
