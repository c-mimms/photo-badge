#define P33(n) (*(volatile unsigned *)(0xF2C000 + (n) * 4))
#define RTC(n) (*(volatile unsigned *)(0xF2D000 + (n) * 4))

__attribute__((section(".text._start"))) void _start(void)
{
	volatile unsigned *out = (volatile unsigned *)0x130F00;
	out[1] = (P33(0x47) & 0xFF) | (P33(0x48) & 0xFF) << 8 | (P33(0x11) & 0xFF) << 16 | (P33(0x12) & 0xFF) << 24;
	P33(0x47) = 0;
	out[2] = (P33(0x47) & 0xFF) | (RTC(0xA9) & 0xFF) << 8;
	out[3] = 0x5A5A5A5A;
	out[0] = 0xA5A5A5A5;
}
