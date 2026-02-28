#ifndef UCK_SHIFTS_H
#define UCK_SHIFTS_H
/******************************************************************************
 * File Name: uck_shifts.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   1/8/2005
 * Modified:  $Id: uck_shifts.h 4087 2005-08-02 20:34:51Z njones $
 *
 * Description: defines for all of those nice power2 values that we use in CS.
 *
 ******************************************************************************
 */
/* For some reason AMD64 only shifts < 40 bits */ 

#define K1	(0x1 << 10)
#define K1_SHFT	(10)

#define K2	(0x1 << 11)
#define K2_SHFT	(11)

#define K4	(0x1 << 12)
#define K4_SHFT	(12)

#define K8	(0x1 << 13)
#define K8_SHFT	(13)

#define K16	(0x1 << 14)
#define K16_SHFT	(14)

#define K32	(0x1 << 15)
#define K32_SHFT	(15)

#define K64	(0x1 << 16)
#define K64_SHFT	(16)

#define K128	(0x1 << 17)
#define K128_SHFT	(17)

#define K256	(0x1 << 18)
#define K256_SHFT	(18)

#define K512	(0x1 << 19)
#define K512_SHFT	(19)

#define M1	(0x1 << 20)
#define M1_SHFT	(20)

#define M2	(0x1 << 21)
#define M2_SHFT	(21)

#define M4	(0x1 << 22)
#define M4_SHFT	(22)

#define M8	(0x1 << 23)
#define M8_SHFT	(23)

#define M16	(0x1 << 24)
#define M16_SHFT	(24)

#define M32	(0x1 << 25)
#define M32_SHFT	(25)

#define M64	(0x1 << 26)
#define M64_SHFT	(26)

#define M128	(0x1 << 27)
#define M128_SHFT	(27)

#define M256	(0x1 << 28)
#define M256_SHFT	(28)

#define M512	(0x1 << 29)
#define M512_SHFT	(29)

#define G1	(0x1 << 30)
#define G1_SHFT	(30)

#define G2	(0x1 << 31)
#define G2_SHFT	(31)

#define G4	(0x1 << 32)
#define G4_SHFT	(32)

#define G8	(0x1 << 33)
#define G8_SHFT	(33)

#define G16	(0x1 << 34)
#define G16_SHFT	(34)

#define G32	(0x1 << 35)
#define G32_SHFT	(35)

#define G64	(0x1 << 36)
#define G64_SHFT	(36)

#define G128	(0x1 << 37)
#define G128_SHFT	(37)

#define G256	(0x1 << 38)
#define G256_SHFT	(38)

#define G512	(0x1 << 39)
#define G512_SHFT	(39)

#endif /* UCK_SHIFTS_H */
