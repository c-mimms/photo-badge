import ctypes as C, queue, threading
from rwusb import UsbBadge

VID, PID, INTERFACE, OUT, IN = 0x4C4A, 0x4A55, 0, 0x01, 0x81
TIMEOUT, IO_ERROR = -7, -1

L = C.CDLL("/opt/homebrew/lib/libusb-1.0.dylib")
L.libusb_open_device_with_vid_pid.restype = C.c_void_p
L.libusb_open_device_with_vid_pid.argtypes = [C.c_void_p, C.c_uint16, C.c_uint16]
L.libusb_claim_interface.argtypes = [C.c_void_p, C.c_int]
L.libusb_bulk_transfer.argtypes = [C.c_void_p, C.c_ubyte, C.c_char_p, C.c_int, C.POINTER(C.c_int), C.c_uint]
L.libusb_clear_halt.argtypes = [C.c_void_p, C.c_ubyte]
L.libusb_error_name.restype = C.c_char_p


def check(r, what):
    if r < 0:
        raise OSError(f"{what}: {L.libusb_error_name(r).decode()}")


class BulkBadge(UsbBadge):
    def __init__(self):
        self.ctx = C.c_void_p()
        check(L.libusb_init(C.byref(self.ctx)), "init")
        self.h = L.libusb_open_device_with_vid_pid(self.ctx, VID, PID)
        if not self.h:
            raise OSError("badge not found")
        check(L.libusb_claim_interface(self.h, INTERFACE), "claim")
        self.buf = b""
        self.events = []
        self.recovered = 0
        self.received = queue.Queue()
        threading.Thread(target=self.reader, daemon=True).start()

    def reader(self):
        """Reads all the time: the badge drops a reply when the Mac does not take it within 300 ms."""
        b, n, failures = C.create_string_buffer(4096), C.c_int(), 0
        while True:
            r = L.libusb_bulk_transfer(self.h, IN, b, 4096, C.byref(n), 1000)
            if n.value:
                self.received.put(b.raw[:n.value])
            failures = failures + 1 if r == IO_ERROR else 0
            if 0 < failures <= 3 and L.libusb_clear_halt(self.h, IN) == 0:
                self.recovered += 1
                continue
            if r < 0 and r != TIMEOUT:
                self.received.put(OSError(f"read: {L.libusb_error_name(r).decode()}"))
                return

    def write(self, data):
        self.sent += len(data)
        data = bytes(data)
        while data:
            n = C.c_int()
            check(L.libusb_bulk_transfer(self.h, OUT, data, len(data), C.byref(n), 5000), "write")
            data = data[n.value:]

    def read(self, timeout):
        try:
            b = self.received.get(timeout=max(0.001, timeout))
        except queue.Empty:
            return b""
        if isinstance(b, OSError):
            raise b
        return b
