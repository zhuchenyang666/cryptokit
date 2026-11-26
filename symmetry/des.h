#pragma once
#include <cstdint>

/*
 * DES / 3DES 底层 C 接口
 * 不提供任何异常检查（空指针、长度、重叠等），由调用者控制输入。
 * pigzhu  2026.10.20
 */
static constexpr uint32_t DES_BLOCK_SIZE = 8;
static constexpr uint32_t DES_MK_SIZE = 8;
static constexpr uint32_t DES_RK_NUM = 16;
static constexpr uint32_t DES_RK_SIZE = 6;
static constexpr uint32_t TripeDES_RK_NUM = 48;
/*
 * 由 8 字节主密钥生成 16 个 48 bit 轮密钥。
 * RK  : 输出，[16][6]
 * MK  : 主密钥，8 字节
 */
void DES_GenRK(uint8_t RK[DES_RK_NUM][DES_RK_SIZE], const uint8_t MK[DES_MK_SIZE]);

/*
 * 使用轮密钥对单个 8 字节分组加/解密。允许 outData 与 inData 为同一缓冲区。
 * outData : 输出分组，8 字节
 * type    : 0x00 加密（正向使用 RK），0x01 解密（逆向使用 RK）
 * inData  : 输入分组，8 字节
 * RK      : DES_GenRK 生成的轮密钥
 */
void DES_RKBlockCrypt(uint8_t outData[DES_BLOCK_SIZE], uint8_t type, const uint8_t inData[DES_BLOCK_SIZE],
                      const uint8_t RK[DES_RK_NUM][DES_RK_SIZE]);

/*
 * 使用主密钥对单个 8 字节分组加/解密。内部先扩展轮密钥再调用 DES_RKBlockCrypt。
 * 允许 outData 与 inData 为同一缓冲区。
 * outData : 输出分组，8 字节
 * type    : 0x00 加密，0x01 解密
 * inData  : 输入分组，8 字节
 * MK      : 主密钥，8 字节
 */
void DES_MKBlockCrypt(uint8_t outData[DES_BLOCK_SIZE], uint8_t type, const uint8_t inData[DES_BLOCK_SIZE],
                      const uint8_t MK[DES_MK_SIZE]);

/*
 * 由主密钥生成 3 组 DES 轮密钥（EDE）。
 * RK     : 输出，[3][16][6]
 * MK     : 主密钥，长度由 mkSize 指定
 * mkSize : 8  → K0=K1=K2
 *          16 → K2=K0，K1 取 MK[8..15]
 *          24 → 三把独立密钥
 */
void TripeDES_GenRK(uint8_t RK[3][DES_RK_NUM][DES_RK_SIZE], const uint8_t *MK, uint32_t mkSize);

/*
 * 使用 3 组轮密钥对单个 8 字节分组做 3DES-EDE。
 * 加密：K0 加密 → K1 解密 → K2 加密；解密顺序相反。
 * 允许 outData 与 inData 为同一缓冲区。
 * outData : 输出分组，8 字节
 * type    : 0x00 加密，0x01 解密
 * inData  : 输入分组，8 字节
 * RK      : TripeDES_GenRK 生成的三组轮密钥
 */
void TripeDES_RKBlockCrypt(uint8_t outData[DES_BLOCK_SIZE], uint8_t type, const uint8_t inData[DES_BLOCK_SIZE],
                           const uint8_t RK[TripeDES_RK_NUM / DES_RK_NUM][DES_RK_NUM][DES_RK_SIZE]);

/*
 * 使用主密钥对单个 8 字节分组做 3DES-EDE。
 * 内部先扩展三组轮密钥再调用 TripeDES_RKBlockCrypt。
 * 允许 outData 与 inData 为同一缓冲区。
 * outData : 输出分组，8 字节
 * type    : 0x00 加密，0x01 解密
 * inData  : 输入分组，8 字节
 * MK      : 主密钥
 * mkSize  : 8 / 16 / 24
 */
void TripeDES_MKBlockCrypt(uint8_t outData[DES_BLOCK_SIZE], uint8_t type, const uint8_t inData[DES_BLOCK_SIZE],
                           const uint8_t *MK, uint32_t mkSize);
