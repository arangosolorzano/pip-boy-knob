// The prebuilt TinyUSB library enables every device class, and their static buffers take about 20 KB of
// internal memory. PC mode only needs HID. Defining the entry points of the other classes here keeps the
// linker from pulling them out of the library. open() returning 0 means "not my interface".
#include "usb_pc.h"

#if PIPBOY_PC_MODE
#include <tusb.h>
#include <device/usbd_pvt.h>

#define UNUSED_CLASS(name)                                                                              \
    void name##_init(void) {}                                                                           \
    bool name##_deinit(void) { return true; }                                                           \
    void name##_reset(uint8_t rhport) { (void)rhport; }                                                 \
    uint16_t name##_open(uint8_t rhport, tusb_desc_interface_t const* itf, uint16_t max_len) {          \
        (void)rhport, (void)itf, (void)max_len;                                                         \
        return 0;                                                                                       \
    }                                                                                                   \
    bool name##_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const* request) { \
        (void)rhport, (void)stage, (void)request;                                                       \
        return false;                                                                                   \
    }

#define UNUSED_CLASS_XFER(name)                                                                         \
    UNUSED_CLASS(name)                                                                                  \
    bool name##_xfer_cb(uint8_t rhport, uint8_t ep_addr, xfer_result_t result, uint32_t bytes) {        \
        (void)rhport, (void)ep_addr, (void)result, (void)bytes;                                         \
        return false;                                                                                   \
    }

UNUSED_CLASS_XFER(mscd)
UNUSED_CLASS_XFER(netd)
UNUSED_CLASS_XFER(videod)
UNUSED_CLASS_XFER(midid)
UNUSED_CLASS_XFER(vendord)
UNUSED_CLASS_XFER(audiod)
UNUSED_CLASS(dfu_moded)
UNUSED_CLASS(dfu_rtd)

bool audiod_xfer_isr(uint8_t rhport, uint8_t ep_addr, xfer_result_t result, uint32_t bytes) {
    (void)rhport, (void)ep_addr, (void)result, (void)bytes;
    return false;
}
void audiod_sof_isr(uint8_t rhport, uint32_t frame_count) { (void)rhport, (void)frame_count; }

#endif
