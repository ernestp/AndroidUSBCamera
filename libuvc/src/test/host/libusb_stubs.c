// Host stubs: device.c's parsing needs none of these; each fails if reached.
#include <stddef.h>
#define STUB(name) int name() { return -99; }
STUB(libusb_cancel_transfer) STUB(libusb_claim_interface) STUB(libusb_find_device)
STUB(libusb_get_bus_number) STUB(libusb_get_config_descriptor) STUB(libusb_get_device_address)
STUB(libusb_get_device_descriptor) STUB(libusb_get_device_list) STUB(libusb_get_device_with_fd)
STUB(libusb_get_string_descriptor_ascii) STUB(libusb_open) STUB(libusb_release_interface)
STUB(libusb_set_auto_detach_kernel_driver) STUB(libusb_set_device_fd) STUB(libusb_set_interface_alt_setting)
STUB(libusb_submit_transfer)
void *libusb_alloc_transfer() { return NULL; }
void *libusb_ref_device(void *d) { return d; }
void libusb_close() {} void libusb_free_config_descriptor() {} void libusb_free_device_list() {}
void libusb_free_transfer() {} void libusb_unref_device() {}
void uvc_start_handler_thread() {} void uvc_stop_streaming() {}
