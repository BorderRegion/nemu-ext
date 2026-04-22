# ========================================
# 演示3: 执行运算
# 功能: 演示算术运算、逻辑运算、比较运算
#       计算结果存储在寄存器中，可通过调试器查看
# ========================================
.section .text
.globl _start

_start:
    li sp, 0x80800000
    
    # ===== 算术运算 =====
    # 加法: 123 + 456 = 579
    li t0, 123
    li t1, 456
    add t2, t0, t1          # t2 = 579 (0x243)
    
    # 减法: 1000 - 400 = 600
    li t0, 1000
    li t1, 400
    sub t3, t0, t1          # t3 = 600 (0x258)
    
    # ===== 逻辑运算 =====
    # AND: 0xFF & 0x0F = 0x0F
    li t0, 0xFF
    li t1, 0x0F
    and t4, t0, t1          # t4 = 15 (0xF)
    
    # OR: 0xF0 | 0x0F = 0xFF
    li t0, 0xF0
    li t1, 0x0F
    or t5, t0, t1           # t5 = 255 (0xFF)
    
    # XOR: 0xFF ^ 0x0F = 0xF0
    li t0, 0xFF
    li t1, 0x0F
    xor t6, t0, t1          # t6 = 240 (0xF0)
    
    # ===== 移位运算 =====
    # 左移: 1 << 4 = 16
    li t0, 1
    slli s0, t0, 4          # s0 = 16 (0x10)
    
    # 右移: 256 >> 4 = 16
    li t0, 256
    srli s1, t0, 4          # s1 = 16 (0x10)
    
    # ===== 比较运算 =====
    # SLT: 5 < 10 = 1
    li t0, 5
    li t1, 10
    slt s2, t0, t1          # s2 = 1
    
    # SLTU: 无符号比较
    li t0, -1               # 0xFFFFFFFF (无符号最大值)
    li t1, 1
    sltu s3, t1, t0         # s3 = 1 (1 < 0xFFFFFFFF)
    
    # ===== 内存操作 =====
    # 存储并读取
    li t0, 0x80010000       # 内存地址
    li t1, 0xDEADBEEF       # 测试数据
    sw t1, 0(t0)            # 存储到内存
    lw s4, 0(t0)            # 从内存读取, s4 = 0xDEADBEEF
    
    li a0, 0
    ebreak
