/* High-resolution copies of the interface's fonts, symbols and pictures (hdart.c). */
#ifndef HDART_H
#define HDART_H
/* the copy of a decoded texture (RGBA, w x h), or -1; the size check comes first, so other textures cost nothing */
int hdart_find(const unsigned char* rgba, int w, int h);
int hdart_is_text(int index);          /* 1: letters (shape only), 0: a picture */
/* reads and decodes one copy; call from one thread only. *channels: 1 (shape) or 4 (RGBA). Free the result. */
unsigned char* hdart_load(int index, int* w, int* h, int* channels);
#endif
