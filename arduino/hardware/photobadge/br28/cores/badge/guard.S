    .section .text.sketch_guard, "ax"
    .globl sketch_guard
sketch_guard:
    [--sp] = {rets, r15-r4}
    r2 = sp
    [r0] = r2
    call r1
    {pc, r15-r4} = [sp++]

    .section .text.sketch_leave, "ax"
    .globl sketch_leave
sketch_leave:
    sp = r0
    {pc, r15-r4} = [sp++]
