#define CON (*(volatile unsigned *)0xF2A800)
#define KEY (*(volatile unsigned *)0xF2A804)

__attribute__((section(".text._start"))) void _start(void)
{
	volatile unsigned *out = (volatile unsigned *)0x130F00;
	out[1] = CON;
	KEY = 0x048C159D;
	KEY = 0x26AE37BF;
	CON &= ~0x20u;
	out[2] = CON;
	out[3] = 0x5A5A5A5A;
	out[0] = 0xA5A5A5A5;
}
