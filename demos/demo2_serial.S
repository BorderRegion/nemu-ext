# ========================================
# 演示2: 串口输出
# 功能: 通过串口输出字符串 "Hello NEMU!"
# ========================================
.section .text
.globl _start

.set SERIAL_ADDR, 0xa00003f8

_start:
    li sp, 0x80800000
    li t0, SERIAL_ADDR      # 串口地址
    
    # 输出 'H'
    li t1, 'H'
    sb t1, 0(t0)
    
    # 输出 'e'
    li t1, 'e'
    sb t1, 0(t0)
    
    # 输出 'l'
    li t1, 'l'
    sb t1, 0(t0)
    
    # 输出 'l'
    li t1, 'l'
    sb t1, 0(t0)
    
    # 输出 'o'
    li t1, 'o'
    sb t1, 0(t0)
    
    # 输出 ' '
    li t1, ' '
    sb t1, 0(t0)
    
    # 输出 'N'
    li t1, 'N'
    sb t1, 0(t0)
    
    # 输出 'E'
    li t1, 'E'
    sb t1, 0(t0)
    
    # 输出 'M'
    li t1, 'M'
    sb t1, 0(t0)
    
    # 输出 'U'
    li t1, 'U'
    sb t1, 0(t0)
    
    # 输出 '!'
    li t1, '!'
    sb t1, 0(t0)
    
    # 输出换行
    li t1, '\n'
    sb t1, 0(t0)
    
    li a0, 0
    ebreak
