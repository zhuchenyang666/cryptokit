#pragma once
#include <cstdint>

/*
 * SM4 底层 C 接口
 * 不提供任何异常检查（空指针、长度、重叠等），由调用者控制输入。
 * pigzhu  2026.10.20
 */
static constexpr uint32_t SM4_BLOCK_SIZE = 16;
static constexpr uint32_t SM4_MK_SIZE = 16;
static constexpr uint32_t SM4_RK_SIZE = 32;

/*
 * 由 16 字节主密钥生成 32 个 32 bit 轮密钥。
 * RK : 输出，32 个字
 * MK : 主密钥，16 字节
 */
void SM4_GenRK(uint32_t RK[SM4_RK_SIZE], const uint8_t MK[SM4_MK_SIZE]);

/*
 * 使用轮密钥对单个 16 字节分组加/解密。允许 outData 与 inData 为同一缓冲区。
 * outData : 输出分组，16 字节
 * type    : 0x00 加密（正向使用 RK），0x01 解密（逆向使用 RK）
 * inData  : 输入分组，16 字节
 * RK      : SM4_GenRK 生成的轮密钥
 */
void SM4_RKBlockCrypt(uint8_t outData[SM4_BLOCK_SIZE], uint8_t type, const uint8_t inData[SM4_BLOCK_SIZE],
                      const uint32_t RK[SM4_RK_SIZE]);

/*
 * 使用主密钥对单个 16 字节分组加/解密。内部先扩展轮密钥再调用 SM4_RKBlockCrypt。
 * 允许 outData 与 inData 为同一缓冲区。
 * outData : 输出分组，16 字节
 * type    : 0x00 加密，0x01 解密
 * inData  : 输入分组，16 字节
 * MK      : 主密钥，16 字节
 */
void SM4_MKBlockCrypt(uint8_t outData[SM4_BLOCK_SIZE], uint8_t type, const uint8_t inData[SM4_BLOCK_SIZE],
                      const uint8_t MK[SM4_MK_SIZE]);
