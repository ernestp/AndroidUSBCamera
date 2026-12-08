// Host test of libuvc's descriptor parsing (device.c) under AddressSanitizer: every
// descriptor buffer is allocated to its exact length, so a read past it is caught.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libuvc/libuvc.h"
#include "libuvc/libuvc_internal.h"
uvc_error_t uvc_scan_control(uvc_device_t *dev, uvc_device_info_t *info);
static int fails = 0;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static unsigned char *exact(const unsigned char *b, size_t n) { unsigned char *p = malloc(n ? n : 1); memcpy(p, b, n); return p; }

// VideoControl: header (bInCollection = 1, baInterfaceNr = vs_number), camera input terminal
static unsigned char vc_ok[] = {
	13, 0x24, 0x01, 0x10, 0x01, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, /* baInterfaceNr */
	18, 0x24, 0x02, 0x01, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x0a, 0x00, 0x00,
	11, 0x24, 0x05, 0x02, 0x01, 0x00, 0x40, 0x02, 0x7f, 0x15, 0x00,
};
// VideoStreaming: input header (n=1 format, bControlSize=1), MJPEG format, one MJPEG frame with 1 interval
static unsigned char vs_ok[] = {
	14, 0x24, 0x01, 0x01, 0x00, 0x00, 0x81, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00,
	11, 0x24, 0x06, 0x01, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
	30, 0x24, 0x07, 0x01, 0x00, 0x80, 0x02, 0xe0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x60, 0x09, 0, 0x15, 0x16, 0x05, 0x00, 0x01, 0x15, 0x16, 0x05, 0x00,
};

static uvc_error_t scan(const unsigned char *vc, size_t vc_len, const unsigned char *vs, size_t vs_len, int vs_number, uvc_device_info_t **out) {
	struct libusb_interface_descriptor *alt = calloc(2, sizeof(*alt));
	alt[0].bInterfaceNumber = 0; alt[0].bInterfaceClass = 14; alt[0].bInterfaceSubClass = 1;
	alt[0].extra = exact(vc, vc_len); alt[0].extra_length = (int)vc_len;
	alt[1].bInterfaceNumber = (uint8_t)vs_number; alt[1].bInterfaceClass = 14; alt[1].bInterfaceSubClass = 2;
	alt[1].extra = exact(vs, vs_len); alt[1].extra_length = (int)vs_len;
	struct libusb_interface *ifs = calloc(2, sizeof(*ifs));
	ifs[0].altsetting = &alt[0]; ifs[0].num_altsetting = 1;
	ifs[1].altsetting = &alt[1]; ifs[1].num_altsetting = 1;
	struct libusb_config_descriptor *config = calloc(1, sizeof(*config));
	config->bNumInterfaces = 2; config->interface = ifs;
	uvc_device_info_t *info = calloc(1, sizeof(*info));
	info->config = config;
	uvc_device_t dev = { 0 };
	const uvc_error_t r = uvc_scan_control(&dev, info);
	if (out) *out = info;
	return r;
}

int main(void) {
	uvc_device_info_t *info;
	// a well-formed camera parses, with its format and frame
	CHECK(scan(vc_ok, sizeof vc_ok, vs_ok, sizeof vs_ok, 1, &info) == UVC_SUCCESS);
	CHECK(info->stream_ifs && info->stream_ifs->format_descs && info->stream_ifs->format_descs->frame_descs);
	CHECK(info->stream_ifs->format_descs->frame_descs->wWidth == 640);

	// the header names an interface the configuration lacks
	unsigned char vc[sizeof vc_ok]; memcpy(vc, vc_ok, sizeof vc);
	vc[12] = 7;
	CHECK(scan(vc, sizeof vc, vs_ok, sizeof vs_ok, 1, NULL) == UVC_ERROR_INVALID_DEVICE);
	// interface numbers are not indexes: the VS interface numbered 5 is found
	vc[12] = 5;
	CHECK(scan(vc, sizeof vc, vs_ok, sizeof vs_ok, 5, NULL) == UVC_SUCCESS);

	// an input terminal claiming 200 bytes of controls in an 18-byte block
	memcpy(vc, vc_ok, sizeof vc); vc[13 + 14] = 200;
	CHECK(scan(vc, sizeof vc, vs_ok, sizeof vs_ok, 1, NULL) != UVC_SUCCESS);
	// a processing unit claiming 200 bytes of controls
	memcpy(vc, vc_ok, sizeof vc); vc[13 + 18 + 7] = 200;
	CHECK(scan(vc, sizeof vc, vs_ok, sizeof vs_ok, 1, NULL) != UVC_SUCCESS);
	// a block longer than what is left
	memcpy(vc, vc_ok, sizeof vc); vc[13 + 18] = 60;
	CHECK(scan(vc, sizeof vc, vs_ok, sizeof vs_ok, 1, NULL) != UVC_SUCCESS);
	// a VideoControl block whose length is under its 3-byte header
	memcpy(vc, vc_ok, sizeof vc); vc[13 + 18] = 2;
	CHECK(scan(vc, sizeof vc, vs_ok, sizeof vs_ok, 1, NULL) != UVC_SUCCESS);

	unsigned char vs[sizeof vs_ok];
	// a VideoStreaming input header shorter than 13 bytes (block_size - 13 wrapped)
	unsigned char short_header[] = { 5, 0x24, 0x01, 0x01, 0x80 };
	CHECK(scan(vc_ok, sizeof vc_ok, short_header, sizeof short_header, 1, NULL) != UVC_SUCCESS);
	// a frame before any format
	CHECK(scan(vc_ok, sizeof vc_ok, vs_ok + 14 + 11, 30, 1, NULL) != UVC_SUCCESS);
	// a frame claiming 50 intervals in 30 bytes
	memcpy(vs, vs_ok, sizeof vs); vs[14 + 11 + 25] = 50;
	CHECK(scan(vc_ok, sizeof vc_ok, vs, sizeof vs, 1, NULL) != UVC_SUCCESS);
	// a zero interval is never kept (callers divide by it)
	memcpy(vs, vs_ok, sizeof vs); memset(vs + 14 + 11 + 21, 0, 4); memset(vs + 14 + 11 + 26, 0, 4);
	CHECK(scan(vc_ok, sizeof vc_ok, vs, sizeof vs, 1, &info) == UVC_SUCCESS);
	CHECK(info->stream_ifs->format_descs->frame_descs->intervals[0] != 0);
	CHECK(info->stream_ifs->format_descs->frame_descs->dwDefaultFrameInterval != 0);
	// a truncated MJPEG format
	unsigned char short_format[] = { 14, 0x24, 0x01, 0x01, 0x00, 0x00, 0x81, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 6, 0x24, 0x06, 0x01, 0x01, 0x00 };
	CHECK(scan(vc_ok, sizeof vc_ok, short_format, sizeof short_format, 1, NULL) != UVC_SUCCESS);

	printf("%s (%d failures)\n", fails ? "FAILED" : "ok", fails);
	return fails != 0;
}
