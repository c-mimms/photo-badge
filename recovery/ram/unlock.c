typedef void (*fn1)(int);
typedef int (*fn0)(void);
#define CS ((fn1)0xada4)
#define WB ((fn1)0xadfa)
#define RB ((fn0)0xae0c)

static int cmd1(int c)
{
	CS(0);
	WB(c);
	int v = RB();
	CS(1);
	return v;
}

__attribute__((section(".text._start"))) void _start(void)
{
	volatile unsigned char *out = (volatile unsigned char *)0x130F00;
	out[0] = 0xA5;
	out[1] = cmd1(0x05);
	out[2] = cmd1(0x35);
	CS(0);
	WB(0x50);
	CS(1);
	CS(0);
	WB(0x01);
	WB(0x00);
	WB(out[2]);
	CS(1);
	int n = 0;
	while ((cmd1(0x05) & 1) && n < 100000)
		n++;
	out[3] = cmd1(0x05);
	out[4] = cmd1(0x35);
	out[5] = cmd1(0x15);
	out[7] = 0x5A;
}
