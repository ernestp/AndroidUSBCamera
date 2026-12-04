// Host test of libuvc frame.c under AddressSanitizer: sizes that are not multiples of 4.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libuvc/libuvc.h"
#include <jpeglib.h>
static int fails = 0;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static uvc_frame_t *yuyv(int w, int h) {
	uvc_frame_t *f = uvc_allocate_frame(w * h * 2);
	f->width = w; f->height = h; f->step = w * 2; f->frame_format = UVC_FRAME_FORMAT_YUYV;
	f->actual_bytes = f->data_bytes = w * h * 2;
	for (int i = 0; i < w * h * 2; i++) ((uint8_t *)f->data)[i] = (uint8_t)(i * 7);
	return f;
}
// An MJPEG frame of jw x jh labelled as the mode w x h.
static uvc_frame_t *mjpeg(int w, int h, int jw, int jh) {
	struct jpeg_compress_struct c; struct jpeg_error_mgr e;
	unsigned char *buf = NULL; unsigned long len = 0;
	c.err = jpeg_std_error(&e); jpeg_create_compress(&c); jpeg_mem_dest(&c, &buf, &len);
	c.image_width = jw; c.image_height = jh; c.input_components = 3; c.in_color_space = JCS_RGB;
	jpeg_set_defaults(&c); jpeg_start_compress(&c, TRUE);
	unsigned char *row = calloc(jw, 3);
	for (int y = 0; y < jh; y++) { for (int x = 0; x < jw * 3; x++) row[x] = (unsigned char)(x + y); jpeg_write_scanlines(&c, &row, 1); }
	jpeg_finish_compress(&c); jpeg_destroy_compress(&c); free(row);
	uvc_frame_t *f = uvc_allocate_frame(len);
	memcpy(f->data, buf, len); free(buf);
	f->width = w; f->height = h; f->step = 0; f->frame_format = UVC_FRAME_FORMAT_MJPEG;
	f->actual_bytes = len;
	return f;
}

static void mjpeg_cases(void) {
	// (mode, JPEG, expect decoded): a JPEG of its mode decodes; any other size is refused
	struct { int w, h, jw, jh, ok; } m[] = {
		{ 640, 480, 640, 480, 1 }, { 854, 480, 854, 480, 1 }, { 1366, 768, 1366, 768, 1 },
		{ 960, 540, 960, 540, 1 }, { 640, 480, 4000, 480, 0 }, { 640, 480, 640, 960, 0 },
		{ 641, 480, 641, 480, 0 },	// odd width: no YUYV picture
	};
	uvc_error_t (*dec[])(uvc_frame_t *, uvc_frame_t *) = { uvc_mjpeg2yuyv, uvc_mjpeg2rgb, uvc_mjpeg2bgr, uvc_mjpeg2rgb565, uvc_mjpeg2rgbx };
	const char *names[] = { "yuyv", "rgb", "bgr", "rgb565", "rgbx" };
	for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) {
		for (unsigned d = 0; d < 5; d++) {
			uvc_frame_t *in = mjpeg(m[i].w, m[i].h, m[i].jw, m[i].jh);
			uvc_frame_t *out = uvc_allocate_frame(1);	// library-owned: resized to the mode's size, exactly
			const uvc_error_t r = dec[d](in, out);
			const int expect_ok = m[i].ok || (d != 0 && m[i].w == m[i].jw && m[i].h == m[i].jh);
			if ((r == UVC_SUCCESS) != expect_ok) {
				fprintf(stderr, "FAIL mjpeg2%s mode %dx%d jpeg %dx%d -> %d\n", names[d], m[i].w, m[i].h, m[i].jw, m[i].jh, r);
				fails++;
			}
			uvc_free_frame(in); uvc_free_frame(out);
		}
	}
	// a mode too large to size in 32 bits is refused before any allocation
	uvc_frame_t *big = mjpeg(65500, 32792, 16, 16);
	uvc_frame_t *out = uvc_allocate_frame(1);
	CHECK(uvc_mjpeg2yuyv(big, out) != UVC_SUCCESS);
	uvc_free_frame(big); uvc_free_frame(out);
}

int main(void) {
	mjpeg_cases();
	int sizes[][2] = { {160, 90}, {320, 180}, {854, 480}, {1366, 768}, {642, 482}, {640, 480}, {2, 2} };
	for (unsigned s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
		const int w = sizes[s][0], h = sizes[s][1];
		uvc_frame_t *in = yuyv(w, h);
		// duplicate into an exactly sized, library-owned frame
		uvc_frame_t *dup = uvc_allocate_frame(w * h * 2);
		CHECK(uvc_duplicate_frame(in, dup) == UVC_SUCCESS);
		CHECK(memcmp(in->data, dup->data, w * h * 2) == 0);
		// both 420SP converters into an exactly sized buffer
		uvc_frame_t *sp = uvc_allocate_frame((w * h * 3) / 2);
		CHECK(uvc_yuyv2yuv420SP(in, sp) == UVC_SUCCESS);
		if (w >= 2 && h >= 2) {
			const uint8_t *src = in->data, *uv = (uint8_t *)sp->data + w * h;
			CHECK(((uint8_t *)sp->data)[0] == src[0] && ((uint8_t *)sp->data)[1] == src[2]);
			CHECK(uv[0] == src[1] && uv[1] == src[3]);	// u then v
		}
		CHECK(uvc_yuyv2iyuv420SP(in, sp) == UVC_SUCCESS);
		if (w >= 2 && h >= 2) {
			const uint8_t *src = in->data, *uv = (uint8_t *)sp->data + w * h;
			CHECK(uv[0] == src[3] && uv[1] == src[1]);	// v then u
		}
		uvc_free_frame(in); uvc_free_frame(dup); uvc_free_frame(sp);
	}
	printf("%s (%d failures)\n", fails ? "FAILED" : "ok", fails);
	return fails != 0;
}
