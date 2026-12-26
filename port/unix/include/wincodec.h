/* Linux and Mac: the calls hdart.c and prompts.c make to Windows' picture decoder, on top of stb_image (win_image.c).
 * One object plays all the parts: a picture from memory or a file, then its pixels in the asked format. */
#ifndef UNIX_WINCODEC_H
#define UNIX_WINCODEC_H
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct UnixPicture IWICImagingFactory, IWICStream, IStream, IWICBitmapDecoder, IWICBitmapFrameDecode, IWICFormatConverter, IWICBitmapSource;
extern const GUID CLSID_WICImagingFactory, IID_IWICImagingFactory, GUID_WICPixelFormat8bppGray, GUID_WICPixelFormat32bppRGBA;
enum { WICDecodeMetadataCacheOnDemand, WICBitmapDitherTypeNone = 0, WICBitmapPaletteTypeCustom = 0 };
HRESULT unix_pic_new(IWICImagingFactory** out);
HRESULT unix_pic_memory(IWICStream* s, const unsigned char* data, unsigned size);
HRESULT unix_pic_decode(IWICStream* s, IWICBitmapDecoder** out);
HRESULT unix_pic_file(const wchar_t* path, IWICBitmapDecoder** out);
HRESULT unix_pic_same(IWICBitmapDecoder* d, IWICBitmapFrameDecode** out);
HRESULT unix_pic_convert(IWICFormatConverter* c, IWICBitmapSource* from, const GUID* fmt);
HRESULT unix_pic_size(IWICBitmapSource* s, UINT* w, UINT* h);
HRESULT unix_pic_pixels(IWICBitmapSource* s, UINT stride, UINT size, unsigned char* out);
void unix_pic_release(IWICImagingFactory* p);
#define IWICImagingFactory_CreateStream(f, out) unix_pic_new(out)
#define IWICStream_InitializeFromMemory(s, data, size) unix_pic_memory(s, data, size)
#define IWICImagingFactory_CreateDecoderFromStream(f, s, vendor, opt, out) unix_pic_decode(s, out)
#define IWICImagingFactory_CreateDecoderFromFilename(f, path, vendor, access, opt, out) unix_pic_file(path, out)
#define IWICBitmapDecoder_GetFrame(d, n, out) unix_pic_same(d, out)
#define IWICImagingFactory_CreateFormatConverter(f, out) unix_pic_new(out)
#define IWICFormatConverter_Initialize(c, src, fmt, dither, pal, thr, type) unix_pic_convert(c, src, fmt)
#define IWICBitmapSource_GetSize(s, w, h) unix_pic_size(s, w, h)
#define IWICBitmapSource_CopyPixels(s, rect, stride, size, out) unix_pic_pixels(s, stride, size, out)
#define IWICImagingFactory_Release(p) unix_pic_release(p)
#define IWICStream_Release(p) unix_pic_release(p)
#define IWICBitmapDecoder_Release(p) unix_pic_release(p)
#define IWICBitmapFrameDecode_Release(p) unix_pic_release(p)
#define IWICFormatConverter_Release(p) unix_pic_release(p)
#ifdef __cplusplus
}
#endif
#endif
