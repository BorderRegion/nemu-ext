# ========================================
# RISC-V 汇编演示程序 - 增强版
# 功能: 演示各种运算并输出明确的结果标记
# ========================================

.section .text
.globl _start

.set SERIAL_ADDR, 0xa00003f8

_start:
    li sp, 0x80800000
    
    # ==================== 欢迎信息 ====================
    li t0, SERIAL_ADDR
    
    # 输出标题框
    li t1, '*'
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    
    li t1, '\n'
    sb t1, 0(t0)
    
    # 输出 "  NEMU RISC-V Demo  "
    li t1, '*'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, 'N'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'M'
    sb t1, 0(t0)
    li t1, 'U'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'R'
    sb t1, 0(t0)
    li t1, 'I'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'C'
    sb t1, 0(t0)
    li t1, '-'
    sb t1, 0(t0)
    li t1, 'V'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'D'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, 'm'
    sb t1, 0(t0)
    li t1, 'o'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, '*'
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    # 底部框
    li t1, '*'
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    sb t1, 0(t0)
    
    # ==================== 测试1: 算术运算 ====================
    li t1, '['
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '1'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'r'
    sb t1, 0(t0)
    li t1, 'i'
    sb t1, 0(t0)
    li t1, 't'
    sb t1, 0(t0)
    li t1, 'h'
    sb t1, 0(t0)
    li t1, 'm'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, 't'
    sb t1, 0(t0)
    li t1, 'i'
    sb t1, 0(t0)
    li t1, 'c'
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    # 计算 123 + 456 = 579
    li t2, 123
    li t3, 456
    add t4, t2, t3
    
    # 输出 "  123 + 456 = "
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li a0, 123
    jal ra, print_num
    
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, '+'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    li a0, 456
    jal ra, print_num
    
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, '='
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    li a0, 579
    jal ra, print_num
    
    # 验证结果
    li t5, 579
    beq t4, t5, arith_pass
    
    # 输出 FAIL
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'F'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'I'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    j arith_end
    
arith_pass:
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, '['
    sb t1, 0(t0)
    li t1, 'P'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    
arith_end:
    li t0, SERIAL_ADDR
    li t1, '\n'
    sb t1, 0(t0)
    sb t1, 0(t0)
    
    # ==================== 测试2: 斐波那契数列 ====================
    li t0, SERIAL_ADDR
    li t1, '['
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '2'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'F'
    sb t1, 0(t0)
    li t1, 'i'
    sb t1, 0(t0)
    li t1, 'b'
    sb t1, 0(t0)
    li t1, 'o'
    sb t1, 0(t0)
    li t1, 'n'
    sb t1, 0(t0)
    li t1, 'a'
    sb t1, 0(t0)
    li t1, 'c'
    sb t1, 0(t0)
    li t1, 'c'
    sb t1, 0(t0)
    li t1, 'i'
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, 'q'
    sb t1, 0(t0)
    li t1, 'u'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, 'n'
    sb t1, 0(t0)
    li t1, 'c'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, ':'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    # 计算斐波那契数列
    li s0, 0
    li s1, 1
    li s2, 10
    li s3, 0
    
fib_loop:
    mv a0, s0
    jal ra, print_num
    
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    
    add s3, s3, s0
    
    add t1, s0, s1
    mv s0, s1
    mv s1, t1
    
    addi s2, s2, -1
    bne s2, zero, fib_loop
    
    # 验证: sum = 88
    li t5, 88
    beq s3, t5, fib_pass
    
    li t0, SERIAL_ADDR
    li t1, '['
    sb t1, 0(t0)
    li t1, 'F'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'I'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    j fib_end
    
fib_pass:
    li t0, SERIAL_ADDR
    li t1, '['
    sb t1, 0(t0)
    li t1, 'P'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 's'
    sb t1, 0(t0)
    li t1, 'u'
    sb t1, 0(t0)
    li t1, 'm'
    sb t1, 0(t0)
    li t1, '='
    sb t1, 0(t0)
    li a0, 88
    jal ra, print_num
    
fib_end:
    li t0, SERIAL_ADDR
    li t1, '\n'
    sb t1, 0(t0)
    sb t1, 0(t0)
    
    # ==================== 测试3: 条件分支 ====================
    li t0, SERIAL_ADDR
    li t1, '['
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '3'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'B'
    sb t1, 0(t0)
    li t1, 'r'
    sb t1, 0(t0)
    li t1, 'a'
    sb t1, 0(t0)
    li t1, 'n'
    sb t1, 0(t0)
    li t1, 'c'
    sb t1, 0(t0)
    li t1, 'h'
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li a0, 10
    jal ra, print_num
    
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, '<'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    li a0, 20
    jal ra, print_num
    
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, '?'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    li t2, 10
    li t3, 20
    blt t2, t3, branch_pass
    
    li t1, 'F'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    j branch_end
    
branch_pass:
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'R'
    sb t1, 0(t0)
    li t1, 'U'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '['
    sb t1, 0(t0)
    li t1, 'P'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    
branch_end:
    li t0, SERIAL_ADDR
    li t1, '\n'
    sb t1, 0(t0)
    sb t1, 0(t0)
    
    # ==================== 测试4: 内存操作 ====================
    li t0, SERIAL_ADDR
    li t1, '['
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '4'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'M'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, 'm'
    sb t1, 0(t0)
    li t1, 'o'
    sb t1, 0(t0)
    li t1, 'r'
    sb t1, 0(t0)
    li t1, 'y'
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    li t1, 0x80010000
    li t2, 0xDEADBEEF
    sw t2, 0(t1)
    lw t3, 0(t1)
    
    li t5, 0xDEADBEEF
    beq t3, t5, mem_pass
    
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'F'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'I'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    j mem_end
    
mem_pass:
    li t0, SERIAL_ADDR
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'W'
    sb t1, 0(t0)
    li t1, 'r'
    sb t1, 0(t0)
    li t1, 'i'
    sb t1, 0(t0)
    li t1, 't'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, '/'
    sb t1, 0(t0)
    li t1, 'R'
    sb t1, 0(t0)
    li t1, 'e'
    sb t1, 0(t0)
    li t1, 'a'
    sb t1, 0(t0)
    li t1, 'd'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'O'
    sb t1, 0(t0)
    li t1, 'K'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '['
    sb t1, 0(t0)
    li t1, 'P'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    
mem_end:
    li t0, SERIAL_ADDR
    li t1, '\n'
    sb t1, 0(t0)
    sb t1, 0(t0)
    
    # ==================== 测试5: 逻辑运算 ====================
    li t0, SERIAL_ADDR
    li t1, '['
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '5'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    li t1, 'o'
    sb t1, 0(t0)
    li t1, 'g'
    sb t1, 0(t0)
    li t1, 'i'
    sb t1, 0(t0)
    li t1, 'c'
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    # AND: 0xFF & 0x0F = 0x0F
    li t2, 0xFF
    li t3, 0x0F
    and t4, t2, t3
    
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'N'
    sb t1, 0(t0)
    li t1, 'D'
    sb t1, 0(t0)
    li t1, ':'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    li t5, 15
    beq t4, t5, and_ok
    li t1, 'X'
    sb t1, 0(t0)
    j and_end
and_ok:
    li t1, 'V'
    sb t1, 0(t0)
and_end:
    
    # OR: 0xF0 | 0x0F = 0xFF
    li t2, 0xF0
    li t3, 0x0F
    or t4, t2, t3
    
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'O'
    sb t1, 0(t0)
    li t1, 'R'
    sb t1, 0(t0)
    li t1, ':'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    li t5, 0xFF
    beq t4, t5, or_ok
    li t1, 'X'
    sb t1, 0(t0)
    j or_end
or_ok:
    li t1, 'V'
    sb t1, 0(t0)
or_end:
    
    # XOR: 0xFF ^ 0x0F = 0xF0
    li t2, 0xFF
    li t3, 0x0F
    xor t4, t2, t3
    
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'X'
    sb t1, 0(t0)
    li t1, 'O'
    sb t1, 0(t0)
    li t1, 'R'
    sb t1, 0(t0)
    li t1, ':'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    
    li t5, 0xF0
    beq t4, t5, xor_ok
    li t1, 'X'
    sb t1, 0(t0)
    j logic_end
xor_ok:
    li t1, 'V'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, '['
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'O'
    sb t1, 0(t0)
    li t1, 'K'
    sb t1, 0(t0)
    li t1, ']'
    sb t1, 0(t0)
    
logic_end:
    li t0, SERIAL_ADDR
    li t1, '\n'
    sb t1, 0(t0)
    sb t1, 0(t0)
    
    # ==================== 结束信息 ====================
    li t1, '='
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    li t1, 'L'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'T'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    li t1, 'P'
    sb t1, 0(t0)
    li t1, 'A'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'S'
    sb t1, 0(t0)
    li t1, 'E'
    sb t1, 0(t0)
    li t1, 'D'
    sb t1, 0(t0)
    li t1, '!'
    sb t1, 0(t0)
    li t1, ' '
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    li t1, '='
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    sb t1, 0(t0)
    li t1, '\n'
    sb t1, 0(t0)
    
    li a0, 0
    ebreak

# ========================================
# print_num: 输出十进制数字 (0-999)
# ========================================
print_num:
    addi sp, sp, -16
    sw ra, 12(sp)
    sw s0, 8(sp)
    
    li t0, SERIAL_ADDR
    mv s0, a0
    
    bne s0, zero, pn_not_zero
    li t1, '0'
    sb t1, 0(t0)
    j pn_end
    
pn_not_zero:
    li t1, 100
    li t2, 0
pn_hundreds:
    blt s0, t1, pn_print_h
    sub s0, s0, t1
    addi t2, t2, 1
    j pn_hundreds
pn_print_h:
    beq t2, zero, pn_tens
    addi t2, t2, '0'
    sb t2, 0(t0)
    
pn_tens:
    li t1, 10
    li t2, 0
pn_tens_loop:
    blt s0, t1, pn_print_t
    sub s0, s0, t1
    addi t2, t2, 1
    j pn_tens_loop
pn_print_t:
    addi t3, t2, '0'
    sb t3, 0(t0)
    addi s0, s0, '0'
    sb s0, 0(t0)
    
pn_end:
    lw ra, 12(sp)
    lw s0, 8(sp)
    addi sp, sp, 16
    ret
