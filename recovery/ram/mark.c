#define CON (*(volatile unsigned *)0xF2A800)
#define KEY (*(volatile unsigned *)0xF2A804)
#define PWR (*(volatile unsigned *)0xF2C280)

__attribute__((section(".text._start"))) void _start(void)
{
	volatile unsigned *a = (volatile unsigned *)0x19FB80;
	__asm__ volatile("cli");
	for (int i = 0; i < 32; i++) {
		a[i] = 0xC0DE0000 + i;
	}
#ifdef DOG
	KEY = 0x048C159D;
	KEY = 0x26AE37BF;
	CON = (CON & ~0x1Fu) | 0x20 | 0x0B;
	KEY = 0x048C159D;
	KEY = 0x26AE37BF;
	CON |= 0x10000;
#else
	PWR |= 0x10;
#endif
	while (1);
}
