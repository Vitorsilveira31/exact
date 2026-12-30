// Elementary functions with the bits of libm 0.2.16 (rust-lang/libm, MIT licence), in
// the generic code that libm uses on arm64 (its architecture module provides only
// fma, rint and sqrt there). The algorithms come from FreeBSD msun (Sun Microsystems;
// permission notice in the FreeBSD sources): s_sin, s_cos, k_sin, k_cos, e_rem_pio2,
// k_rem_pio2, e_exp, e_log, e_pow, e_atan2, s_atan, s_expm1, e_hypot. Argument
// reduction is Bruce D. Evans's. cbrt is core-math's binary64 cbrt by Alexei Sibidanov
// (MIT licence). Where libm calls fma, the error of the product is computed by
// Dekker's method, which gives the same value.

#include "real.h"
#include <stdint.h>

static int real_rem_pio2_large(const double *x, int nx, double *y, int e0);

static const double S1 = -0x1.5555555555549p-3;
static const double S2 = 0x1.111111110f8a6p-7;
static const double S3 = -0x1.a01a019c161d5p-13;
static const double S4 = 0x1.71de357b1fe7dp-19;
static const double S5 = -0x1.ae5e68a2b9cebp-26;
static const double S6 = 0x1.5d93a5acfd57cp-33;
static const double C1 = 0x1.555555555554cp-5;
static const double C2 = -0x1.6c16c16c15177p-10;
static const double C3 = 0x1.a01a019cb1590p-16;
static const double C4 = -0x1.27e4f809c52adp-22;
static const double C5 = 0x1.1ee9ebdb4b1c4p-29;
static const double C6 = -0x1.8fae9be8838d4p-37;
static const double TO_INT = 0x1.8p+52;
static const double INV_PIO2 = 0x1.45f306dc9c883p-1;
static const double PIO2_1 = 0x1.921fb54400000p+0;
static const double PIO2_1T = 0x1.0b4611a626331p-34;
static const double PIO2_2 = 0x1.0b4611a600000p-34;
static const double PIO2_2T = 0x1.3198a2e037073p-69;
static const double PIO2_3 = 0x1.3198a2e000000p-69;
static const double PIO2_3T = 0x1.b839a252049c1p-104;
static const double PIO2[8] = {0x1.921fb40000000p+0,   0x1.4442d00000000p-24, 0x1.8469880000000p-48,
                               0x1.8cc5160000000p-72,  0x1.01b8380000000p-96, 0x1.a252040000000p-120,
                               0x1.3822280000000p-145, 0x1.9f31d00000000p-169};
static const double LN2HI = 0x1.62e42fee00000p-1;
static const double LN2LO = 0x1.a39ef35793c76p-33;
static const double INVLN2 = 0x1.71547652b82fep+0;
static const double P1 = 0x1.555555555553ep-3;
static const double P2 = -0x1.6c16c16bebd93p-9;
static const double P3 = 0x1.1566aaf25de2cp-14;
static const double P4 = -0x1.bbd41c5d26bf1p-20;
static const double P5 = 0x1.6376972bea4d0p-25;
static const double HALF[2] = {0x1.0000000000000p-1, -0x1.0000000000000p-1};
static const double LN2_HI = 0x1.62e42fee00000p-1;
static const double LN2_LO = 0x1.a39ef35793c76p-33;
static const double LG1 = 0x1.5555555555593p-1;
static const double LG2 = 0x1.999999997fa04p-2;
static const double LG3 = 0x1.2492494229359p-2;
static const double LG4 = 0x1.c71c51d8e78afp-3;
static const double LG5 = 0x1.7466496cb03dep-3;
static const double LG6 = 0x1.39a09d078c69fp-3;
static const double LG7 = 0x1.2f112df3e5244p-3;
static const double TWO53 = 0x1.0000000000000p+53;
static const double HUGE = 0x1.7e43c8800759cp+996;
static const double TINY = 0x1.56e1fc2f8f359p-997;
static const double L1 = 0x1.3333333333303p-1;
static const double L2 = 0x1.b6db6db6fabffp-2;
static const double L3 = 0x1.55555518f264dp-2;
static const double L4 = 0x1.17460a91d4101p-2;
static const double L5 = 0x1.d864a93c9db65p-3;
static const double L6 = 0x1.a7e284a454eefp-3;
static const double POW_LG2 = 0x1.62e42fefa39efp-1;
static const double LG2_H = 0x1.62e4300000000p-1;
static const double LG2_L = -0x1.05c610ca86c39p-29;
static const double OVT = 0x1.71547652b82fep-54;
static const double CP = 0x1.ec709dc3a03fdp-1;
static const double CP_H = 0x1.ec709e0000000p-1;
static const double CP_L = -0x1.e2fe0145b01f5p-28;
static const double IVLN2 = 0x1.71547652b82fep+0;
static const double IVLN2_H = 0x1.7154760000000p+0;
static const double IVLN2_L = 0x1.4ae0bf85ddf44p-26;
static const double BP[2] = {0x1.0000000000000p+0, 0x1.8000000000000p+0};
static const double DP_H[2] = {0x0.0p+0, 0x1.2b80340000000p-1};
static const double DP_L[2] = {0x0.0p+0, 0x1.cfdeb43cfd006p-27};
static const double PI = 0x1.921fb54442d18p+1;
static const double PI_LO = 0x1.1a62633145c07p-53;
static const double ATANHI[4] = {0x1.dac670561bb4fp-2, 0x1.921fb54442d18p-1, 0x1.f730bd281f69bp-1,
                                 0x1.921fb54442d18p+0};
static const double ATANLO[4] = {0x1.a2b7f222f65e2p-56, 0x1.1a62633145c07p-55, 0x1.007887af0cbbdp-56,
                                 0x1.1a62633145c07p-54};
static const double AT[11] = {0x1.555555555550dp-2,  -0x1.999999998ebc4p-3, 0x1.24924920083ffp-3,
                              -0x1.c71c6fe231671p-4, 0x1.745cdc54c206ep-4,  -0x1.3b0f2af749a6dp-4,
                              0x1.10d66a0d03d51p-4,  -0x1.dde2d52defd9ap-5, 0x1.97b4b24760debp-5,
                              -0x1.2b4442c6a6c2fp-5, 0x1.0ad3ae322da11p-6};
static const double O_THRESHOLD = 0x1.62e42fefa39efp+9;
static const double Q1 = -0x1.11111111110f4p-5;
static const double Q2 = 0x1.a01a019fe5585p-10;
static const double Q3 = -0x1.4ce199eaadbb7p-14;
static const double Q4 = 0x1.0cfca86e65239p-18;
static const double Q5 = -0x1.afdb76e09c32dp-23;
static const double SPLIT = 0x1.0000002000000p+27;

static const int32_t ipio2[690] = {
    0xA2F983, 0x6E4E44, 0x1529FC, 0x2757D1, 0xF534DD, 0xC0DB62, 0x95993C, 0x439041, 0xFE5163, 0xABDEBB,
    0xC561B7, 0x246E3A, 0x424DD2, 0xE00649, 0x2EEA09, 0xD1921C, 0xFE1DEB, 0x1CB129, 0xA73EE8, 0x8235F5,
    0x2EBB44, 0x84E99C, 0x7026B4, 0x5F7E41, 0x3991D6, 0x398353, 0x39F49C, 0x845F8B, 0xBDF928, 0x3B1FF8,
    0x97FFDE, 0x05980F, 0xEF2F11, 0x8B5A0A, 0x6D1F6D, 0x367ECF, 0x27CB09, 0xB74F46, 0x3F669E, 0x5FEA2D,
    0x7527BA, 0xC7EBE5, 0xF17B3D, 0x0739F7, 0x8A5292, 0xEA6BFB, 0x5FB11F, 0x8D5D08, 0x560330, 0x46FC7B,
    0x6BABF0, 0xCFBC20, 0x9AF436, 0x1DA9E3, 0x91615E, 0xE61B08, 0x659985, 0x5F14A0, 0x68408D, 0xFFD880,
    0x4D7327, 0x310606, 0x1556CA, 0x73A8C9, 0x60E27B, 0xC08C6B, 0x47C419, 0xC367CD, 0xDCE809, 0x2A8359,
    0xC4768B, 0x961CA6, 0xDDAF44, 0xD15719, 0x053EA5, 0xFF0705, 0x3F7E33, 0xE832C2, 0xDE4F98, 0x327DBB,
    0xC33D26, 0xEF6B1E, 0x5EF89F, 0x3A1F35, 0xCAF27F, 0x1D87F1, 0x21907C, 0x7C246A, 0xFA6ED5, 0x772D30,
    0x433B15, 0xC614B5, 0x9D19C3, 0xC2C4AD, 0x414D2C, 0x5D000C, 0x467D86, 0x2D71E3, 0x9AC69B, 0x006233,
    0x7CD2B4, 0x97A7B4, 0xD55537, 0xF63ED7, 0x1810A3, 0xFC764D, 0x2A9D64, 0xABD770, 0xF87C63, 0x57B07A,
    0xE71517, 0x5649C0, 0xD9D63B, 0x3884A7, 0xCB2324, 0x778AD6, 0x23545A, 0xB91F00, 0x1B0AF1, 0xDFCE19,
    0xFF319F, 0x6A1E66, 0x615799, 0x47FBAC, 0xD87F7E, 0xB76522, 0x89E832, 0x60BFE6, 0xCDC4EF, 0x09366C,
    0xD43F5D, 0xD7DE16, 0xDE3B58, 0x929BDE, 0x2822D2, 0xE88628, 0x4D58E2, 0x32CAC6, 0x16E308, 0xCB7DE0,
    0x50C017, 0xA71DF3, 0x5BE018, 0x34132E, 0x621283, 0x014883, 0x5B8EF5, 0x7FB0AD, 0xF2E91E, 0x434A48,
    0xD36710, 0xD8DDAA, 0x425FAE, 0xCE616A, 0xA4280A, 0xB499D3, 0xF2A606, 0x7F775C, 0x83C2A3, 0x883C61,
    0x78738A, 0x5A8CAF, 0xBDD76F, 0x63A62D, 0xCBBFF4, 0xEF818D, 0x67C126, 0x45CA55, 0x36D9CA, 0xD2A828,
    0x8D61C2, 0x77C912, 0x142604, 0x9B4612, 0xC459C4, 0x44C5C8, 0x91B24D, 0xF31700, 0xAD43D4, 0xE54929,
    0x10D5FD, 0xFCBE00, 0xCC941E, 0xEECE70, 0xF53E13, 0x80F1EC, 0xC3E7B3, 0x28F8C7, 0x940593, 0x3E71C1,
    0xB3092E, 0xF3450B, 0x9C1288, 0x7B20AB, 0x9FB52E, 0xC29247, 0x2F327B, 0x6D550C, 0x90A772, 0x1FE76B,
    0x96CB31, 0x4A1679, 0xE27941, 0x89DFF4, 0x9794E8, 0x84E6E2, 0x973199, 0x6BED88, 0x365F5F, 0x0EFDBB,
    0xB49A48, 0x6CA467, 0x427271, 0x325D8D, 0xB8159F, 0x09E5BC, 0x25318D, 0x3974F7, 0x1C0530, 0x010C0D,
    0x68084B, 0x58EE2C, 0x90AA47, 0x02E774, 0x24D6BD, 0xA67DF7, 0x72486E, 0xEF169F, 0xA6948E, 0xF691B4,
    0x5153D1, 0xF20ACF, 0x339820, 0x7E4BF5, 0x6863B2, 0x5F3EDD, 0x035D40, 0x7F8985, 0x295255, 0xC06437,
    0x10D86D, 0x324832, 0x754C5B, 0xD4714E, 0x6E5445, 0xC1090B, 0x69F52A, 0xD56614, 0x9D0727, 0x50045D,
    0xDB3BB4, 0xC576EA, 0x17F987, 0x7D6B49, 0xBA271D, 0x296996, 0xACCCC6, 0x5414AD, 0x6AE290, 0x89D988,
    0x50722C, 0xBEA404, 0x940777, 0x7030F3, 0x27FC00, 0xA871EA, 0x49C266, 0x3DE064, 0x83DD97, 0x973FA3,
    0xFD9443, 0x8C860D, 0xDE4131, 0x9D3992, 0x8C70DD, 0xE7B717, 0x3BDF08, 0x2B3715, 0xA0805C, 0x93805A,
    0x921110, 0xD8E80F, 0xAF806C, 0x4BFFDB, 0x0F9038, 0x761859, 0x15A562, 0xBBCB61, 0xB989C7, 0xBD4010,
    0x04F2D2, 0x277549, 0xF6B6EB, 0xBB22DB, 0xAA140A, 0x2F2689, 0x768364, 0x333B09, 0x1A940E, 0xAA3A51,
    0xC2A31D, 0xAEEDAF, 0x12265C, 0x4DC26D, 0x9C7A2D, 0x9756C0, 0x833F03, 0xF6F009, 0x8C402B, 0x99316D,
    0x07B439, 0x15200C, 0x5BC3D8, 0xC492F5, 0x4BADC6, 0xA5CA4E, 0xCD37A7, 0x36A9E6, 0x9492AB, 0x6842DD,
    0xDE6319, 0xEF8C76, 0x528B68, 0x37DBFC, 0xABA1AE, 0x3115DF, 0xA1AE00, 0xDAFB0C, 0x664D64, 0xB705ED,
    0x306529, 0xBF5657, 0x3AFF47, 0xB9F96A, 0xF3BE75, 0xDF9328, 0x3080AB, 0xF68C66, 0x15CB04, 0x0622FA,
    0x1DE4D9, 0xA4B33D, 0x8F1B57, 0x09CD36, 0xE9424E, 0xA4BE13, 0xB52333, 0x1AAAF0, 0xA8654F, 0xA5C1D2,
    0x0F3F0B, 0xCD785B, 0x76F923, 0x048B7B, 0x721789, 0x53A6C6, 0xE26E6F, 0x00EBEF, 0x584A9B, 0xB7DAC4,
    0xBA66AA, 0xCFCF76, 0x1D02D1, 0x2DF1B1, 0xC1998C, 0x77ADC3, 0xDA4886, 0xA05DF7, 0xF480C6, 0x2FF0AC,
    0x9AECDD, 0xBC5C3F, 0x6DDED0, 0x1FC790, 0xB6DB2A, 0x3A25A3, 0x9AAF00, 0x9353AD, 0x0457B6, 0xB42D29,
    0x7E804B, 0xA707DA, 0x0EAA76, 0xA1597B, 0x2A1216, 0x2DB7DC, 0xFDE5FA, 0xFEDB89, 0xFDBE89, 0x6C76E4,
    0xFCA906, 0x70803E, 0x156E85, 0xFF87FD, 0x073E28, 0x336761, 0x86182A, 0xEABD4D, 0xAFE7B3, 0x6E6D8F,
    0x396795, 0x5BBF31, 0x48D784, 0x16DF30, 0x432DC7, 0x356125, 0xCE70C9, 0xB8CB30, 0xFD6CBF, 0xA200A4,
    0xE46C05, 0xA0DD5A, 0x476F21, 0xD21262, 0x845CB9, 0x496170, 0xE0566B, 0x015299, 0x375550, 0xB7D51E,
    0xC4F133, 0x5F6E13, 0xE4305D, 0xA92E85, 0xC3B21D, 0x3632A1, 0xA4B708, 0xD4B1EA, 0x21F716, 0xE4698F,
    0x77FF27, 0x80030C, 0x2D408D, 0xA0CD4F, 0x99A520, 0xD3A2B3, 0x0A5D2F, 0x42F9B4, 0xCBDA11, 0xD0BE7D,
    0xC1DB9B, 0xBD17AB, 0x81A2CA, 0x5C6A08, 0x17552E, 0x550027, 0xF0147F, 0x8607E1, 0x640B14, 0x8D4196,
    0xDEBE87, 0x2AFDDA, 0xB6256B, 0x34897B, 0xFEF305, 0x9EBFB9, 0x4F6A68, 0xA82A4A, 0x5AC44F, 0xBCF82D,
    0x985AD7, 0x95C7F4, 0x8D4D0D, 0xA63A20, 0x5F57A4, 0xB13F14, 0x953880, 0x0120CC, 0x86DD71, 0xB6DEC9,
    0xF560BF, 0x11654D, 0x6B0701, 0xACB08C, 0xD0C0B2, 0x485551, 0x0EFB1E, 0xC37295, 0x3B06A3, 0x3540C0,
    0x7BDC06, 0xCC45E0, 0xFA294E, 0xC8CAD6, 0x41F3E8, 0xDE647C, 0xD8649B, 0x31BED9, 0xC397A4, 0xD45877,
    0xC5E369, 0x13DAF0, 0x3C3ABA, 0x461846, 0x5F7555, 0xF5BDD2, 0xC6926E, 0x5D2EAC, 0xED440E, 0x423E1C,
    0x87C461, 0xE9FD29, 0xF3D6E7, 0xCA7C22, 0x35916F, 0xC5E008, 0x8DD7FF, 0xE26A6E, 0xC6FDB0, 0xC10893,
    0x745D7C, 0xB2AD6B, 0x9D6ECD, 0x7B723E, 0x6A11C6, 0xA9CFF7, 0xDF7329, 0xBAC9B5, 0x5100B7, 0x0DB2E2,
    0x24BA74, 0x607DE5, 0x8AD874, 0x2C150D, 0x0C1881, 0x94667E, 0x162901, 0x767A9F, 0xBEFDFD, 0xEF4556,
    0x367ED9, 0x13D9EC, 0xB9BA8B, 0xFC97C4, 0x27A831, 0xC36EF1, 0x36C594, 0x56A8D8, 0xB5A8B4, 0x0ECCCF,
    0x2D8912, 0x34576F, 0x89562C, 0xE3CE99, 0xB920D6, 0xAA5E6B, 0x9C2A3E, 0xCC5F11, 0x4A0BFD, 0xFBF4E1,
    0x6D3B8E, 0x2C86E2, 0x84D4E9, 0xA9B4FC, 0xD1EEEF, 0xC9352E, 0x61392F, 0x442138, 0xC8D91B, 0x0AFC81,
    0x6A4AFB, 0xD81C2F, 0x84B453, 0x8C994E, 0xCC2254, 0xDC552A, 0xD6C6C0, 0x96190B, 0xB8701A, 0x649569,
    0x605A26, 0xEE523F, 0x0F117F, 0x11B5F4, 0xF5CBFC, 0x2DBC34, 0xEEBC34, 0xCC5DE8, 0x605EDD, 0x9B8E67,
    0xEF3392, 0xB817C9, 0x9B5861, 0xBC57E1, 0xC68351, 0x103ED8, 0x4871DD, 0xDD1C2D, 0xA118AF, 0x462C21,
    0xD7F359, 0x987AD9, 0xC0549E, 0xFA864F, 0xFC0656, 0xAE79E5, 0x362289, 0x22AD38, 0xDC9367, 0xAAE855,
    0x382682, 0x9BE7CA, 0xA40D51, 0xB13399, 0x0ED7A9, 0x480569, 0xF0B265, 0xA7887F, 0x974C88, 0x36D1F9,
    0xB39221, 0x4A827B, 0x21CF98, 0xDC9F40, 0x5547DC, 0x3A74E1, 0x42EB67, 0xDF9DFE, 0x5FD45E, 0xA4677B,
    0x7AACBA, 0xA2F655, 0x23882B, 0x55BA41, 0x086E59, 0x862A21, 0x834739, 0xE6E389, 0xD49EE5, 0x40FB49,
    0xE956FF, 0xCA0F1C, 0x8A59C5, 0x2BFA94, 0xC5C1D3, 0xCFC50F, 0xAE5ADB, 0x86C547, 0x624385, 0x3B8621,
    0x94792C, 0x876110, 0x7B4C2A, 0x1A2C80, 0x12BF43, 0x902688, 0x893C78, 0xE4C4A8, 0x7BDBE5, 0xC23AC4,
    0xEAF426, 0x8A67F7, 0xBF920D, 0x2BA365, 0xB1933D, 0x0B7CBD, 0xDC51A4, 0x63DD27, 0xDDE169, 0x19949A,
    0x9529A8, 0x28CE68, 0xB4ED09, 0x209F44, 0xCA984E, 0x638270, 0x237C7E, 0x32B90F, 0x8EF5A7, 0xE75614,
    0x08F121, 0x2A9DB5, 0x4D7E6F, 0x5119A5, 0xABF9B5, 0xD6DF82, 0x61DD96, 0x023616, 0x9F3AC4, 0xA1A283,
    0x6DED72, 0x7A8D39, 0xA9B882, 0x5C326B, 0x5B2746, 0xED3400, 0x7700D2, 0x55F4FC, 0x4D5901, 0x8071E0,
};

// Bit access and exact powers of two.

static uint64_t real_bits(double x) {
    uint64_t bits;
    __builtin_memcpy(&bits, &x, sizeof bits);
    return bits;
}

static double real_from_bits(uint64_t bits) {
    double x;
    __builtin_memcpy(&x, &bits, sizeof x);
    return x;
}

static uint32_t real_high(double x) {
    return (uint32_t)(real_bits(x) >> 32);
}

static uint32_t real_low(double x) {
    return (uint32_t)real_bits(x);
}

static double real_with_high(double x, uint32_t high) {
    return real_from_bits(((uint64_t)high << 32) | (real_bits(x) & 0xffffffffu));
}

static double real_with_low(double x, uint32_t low) {
    return real_from_bits((real_bits(x) & 0xffffffff00000000ull) | low);
}

// 2^n for -1022 <= n <= 1023.
static double real_pow2(int n) {
    return real_from_bits((uint64_t)(n + 1023) << 52);
}

// musl's scalbn, which libm 0.2.16 uses: a scale is split so that the power of two
// fits in a normal binary64 and the product rounds only once.
static double real_scalbn(double x, int n) {
    if (n > 1023) {
        x *= 0x1p1023;
        n -= 1023;
        if (n > 1023) {
            x *= 0x1p1023;
            n -= 1023;
            if (n > 1023) n = 1023;
        }
    } else if (n < -1022) {
        const double mul = 0x1p-969;
        x *= mul;
        n += 969;
        if (n < -1022) {
            x *= mul;
            n += 969;
            if (n < -1022) n = -1022;
        }
    }
    return x * real_pow2(n);
}

// The error of a product, a*b - p, where p is a*b rounded to binary64. It is
// exact and representable when no overflow or underflow happens, so this is the
// value of fma(a, b, -p) for those inputs, computed without a fused operation.
static double real_product_error(double a, double b, double p) {
    const double split = 134217729.0;
    double ca = split * a, ahi = ca - (ca - a), alo = a - ahi;
    double cb = split * b, bhi = cb - (cb - b), blo = b - bhi;
    return ((ahi * bhi - p) + ahi * blo + alo * bhi) + alo * blo;
}

// sin and cos.

static double real_k_sin(double x, double y, int iy) {
    double z = x * x, w = z * z;
    double r = S2 + z * (S3 + z * S4) + z * w * (S5 + z * S6);
    double v = z * x;
    if (iy == 0) return x + v * (S1 + z * r);
    return x - ((z * (0.5 * y - v * r) - y) - v * S1);
}

static double real_k_cos(double x, double y) {
    double z = x * x, w = z * z;
    double r = z * (C1 + z * (C2 + z * C3)) + w * w * (C4 + z * (C5 + z * C6));
    double hz = 0.5 * z;
    w = 1.0 - hz;
    return w + (((1.0 - w) - hz) + (z * r - x * y));
}

struct real_reduction {
    int n;
    double y0, y1;
};

static struct real_reduction real_medium(double x, uint32_t ix) {
    double tmp = x * INV_PIO2 + TO_INT;
    double f_n = tmp - TO_INT;
    int n = (int)f_n;
    double r = x - f_n * PIO2_1;
    double w = f_n * PIO2_1T;
    double y0 = r - w;
    int32_t ey = (int32_t)((real_bits(y0) >> 52) & 0x7ff);
    int32_t ex = (int32_t)(ix >> 20);
    if (ex - ey > 16) {
        double t = r;
        w = f_n * PIO2_2;
        r = t - w;
        w = f_n * PIO2_2T - ((t - r) - w);
        y0 = r - w;
        ey = (int32_t)((real_bits(y0) >> 52) & 0x7ff);
        if (ex - ey > 49) {
            t = r;
            w = f_n * PIO2_3;
            r = t - w;
            w = f_n * PIO2_3T - ((t - r) - w);
            y0 = r - w;
        }
    }
    return (struct real_reduction){n, y0, (r - y0) - w};
}

// x - k*pi/2 for |x| near k*pi/2 with k from 1 to 4, in two rounds.
static struct real_reduction real_near_multiple(double x, int k, int sign) {
    double kp = k * PIO2_1, kt = k * PIO2_1T;
    if (sign == 0) {
        double z = x - kp, y0 = z - kt;
        return (struct real_reduction){k, y0, (z - y0) - kt};
    }
    double z = x + kp, y0 = z + kt;
    return (struct real_reduction){-k, y0, (z - y0) + kt};
}

// Reduces x to y0 + y1 - n*pi/2 with n mod 4 as the quadrant.
static struct real_reduction real_rem_pio2(double x) {
    int sign = (int)(real_bits(x) >> 63);
    uint32_t ix = real_high(x) & 0x7fffffff;
    if (ix <= 0x400f6a7a) {
        if ((ix & 0xfffff) == 0x921fb) return real_medium(x, ix);
        return real_near_multiple(x, ix <= 0x4002d97c ? 1 : 2, sign);
    }
    if (ix <= 0x401c463b) {
        if (ix == 0x4012d97c || ix == 0x401921fb) return real_medium(x, ix);
        return real_near_multiple(x, ix <= 0x4015fdbc ? 3 : 4, sign);
    }
    if (ix < 0x413921fb) return real_medium(x, ix);
    if (ix >= 0x7ff00000) {
        double y0 = x - x;
        return (struct real_reduction){0, y0, y0};
    }
    // z = x scaled by a power of two into [2^23, 2^24), split into three 24-bit parts.
    uint64_t ui = (real_bits(x) & 0x000fffffffffffffull) | ((uint64_t)(0x3ff + 23) << 52);
    double z = real_from_bits(ui);
    double tx[3] = {0};
    for (int i = 0; i < 2; ++i) {
        tx[i] = (double)(int32_t)z;
        z = (z - tx[i]) * 0x1p24;
    }
    tx[2] = z;
    int i = 2;
    while (i != 0 && tx[i] == 0.0)
        --i;
    double ty[2];
    int n = real_rem_pio2_large(tx, i + 1, ty, ((int32_t)ix >> 20) - (0x3ff + 23));
    if (sign != 0) return (struct real_reduction){-n, -ty[0], -ty[1]};
    return (struct real_reduction){n, ty[0], ty[1]};
}

double real_sin(double x) {
    uint32_t ix = real_high(x) & 0x7fffffff;
    if (ix <= 0x3fe921fb) {
        if (ix < 0x3e500000) return x;
        return real_k_sin(x, 0.0, 0);
    }
    if (ix >= 0x7ff00000) return x - x;
    struct real_reduction r = real_rem_pio2(x);
    switch (r.n & 3) {
    case 0: return real_k_sin(r.y0, r.y1, 1);
    case 1: return real_k_cos(r.y0, r.y1);
    case 2: return -real_k_sin(r.y0, r.y1, 1);
    default: return -real_k_cos(r.y0, r.y1);
    }
}

double real_cos(double x) {
    uint32_t ix = real_high(x) & 0x7fffffff;
    if (ix <= 0x3fe921fb) {
        if (ix < 0x3e46a09e && (int)x == 0) return 1.0;
        return real_k_cos(x, 0.0);
    }
    if (ix >= 0x7ff00000) return x - x;
    struct real_reduction r = real_rem_pio2(x);
    switch (r.n & 3) {
    case 0: return real_k_cos(r.y0, r.y1);
    case 1: return -real_k_sin(r.y0, r.y1, 1);
    case 2: return -real_k_cos(r.y0, r.y1);
    default: return real_k_sin(r.y0, r.y1, 1);
    }
}

// Reduction of a large argument: x holds nx parts of the argument, each a 24-bit
// integer scaled by 2^24 from the one before, and e0 is its binary exponent.
// The fraction is multiplied by 2/pi using the digits of IPIO2 that matter, and
// the result is y[0] + y[1] with the quadrant as the return value mod 8.
static int real_rem_pio2_large(const double *x, int nx, double *y, int e0) {
    const int jk = 4, jp = 4;
    double f[20] = {0}, fq[20] = {0}, q[20] = {0};
    int32_t iq[20] = {0};
    double fw, z;
    int jx = nx - 1;
    int jv = (e0 - 3) / 24;
    if (jv < 0) jv = 0;
    int q0 = e0 - 24 * (jv + 1);
    int j = jv - jx;
    int m = jx + jk;
    for (int i = 0; i <= m; ++i) {
        f[i] = j < 0 ? 0.0 : (double)ipio2[j];
        ++j;
    }
    for (int i = 0; i <= jk; ++i) {
        fw = 0.0;
        for (j = 0; j <= jx; ++j)
            fw += x[j] * f[jx + i - j];
        q[i] = fw;
    }
    int jz = jk;
    int ih = 0, n = 0;
    for (;;) {
        // Distill q into iq, from the top term down.
        int i = 0;
        z = q[jz];
        for (j = jz; j >= 1; --j) {
            fw = (double)(int32_t)(0x1p-24 * z);
            iq[i] = (int32_t)(z - 0x1p24 * fw);
            z = q[j - 1] + fw;
            ++i;
        }
        z = real_scalbn(z, q0);
        z -= 8.0 * __builtin_floor(z * 0.125);
        n = (int)z;
        z -= (double)n;
        ih = 0;
        if (q0 > 0) {
            int32_t part = iq[jz - 1] >> (24 - q0);
            n += part;
            iq[jz - 1] -= part << (24 - q0);
            ih = iq[jz - 1] >> (23 - q0);
        } else if (q0 == 0) {
            ih = iq[jz - 1] >> 23;
        } else if (z >= 0.5) {
            ih = 2;
        }
        if (ih > 0) {
            // The fraction is above one half: take 1 - fraction, with the carry of the complement.
            n += 1;
            int carry = 0;
            for (i = 0; i < jz; ++i) {
                int32_t d = iq[i];
                if (carry == 0) {
                    if (d != 0) {
                        carry = 1;
                        iq[i] = 0x1000000 - d;
                    }
                } else {
                    iq[i] = 0xffffff - d;
                }
            }
            if (q0 == 1)
                iq[jz - 1] &= 0x7fffff;
            else if (q0 == 2)
                iq[jz - 1] &= 0x3fffff;
            if (ih == 2) {
                z = 1.0 - z;
                if (carry != 0) z -= real_scalbn(1.0, q0);
            }
        }
        if (z != 0.0) break;
        int32_t bits = 0;
        for (i = jz - 1; i >= jk; --i)
            bits |= iq[i];
        if (bits != 0) break;
        // Cancellation: more terms of 2/pi are needed.
        int k = 1;
        while (iq[jk - k] == 0)
            ++k;
        for (i = jz + 1; i <= jz + k; ++i) {
            f[jx + i] = (double)ipio2[jv + i];
            fw = 0.0;
            for (j = 0; j <= jx; ++j)
                fw += x[j] * f[jx + i - j];
            q[i] = fw;
        }
        jz += k;
    }
    // Chop off zero terms.
    if (z == 0.0) {
        --jz;
        q0 -= 24;
        while (iq[jz] == 0) {
            --jz;
            q0 -= 24;
        }
    } else {
        z = real_scalbn(z, -q0);
        if (z >= 0x1p24) {
            fw = (double)(int32_t)(0x1p-24 * z);
            iq[jz] = (int32_t)(z - 0x1p24 * fw);
            ++jz;
            q0 += 24;
            iq[jz] = (int32_t)fw;
        } else {
            iq[jz] = (int32_t)z;
        }
    }
    // Turn the integer chunks into floating-point values, from the top.
    fw = real_pow2(q0);
    for (int i = jz; i >= 0; --i) {
        q[i] = fw * (double)iq[i];
        fw *= 0x1p-24;
    }
    for (int i = jz; i >= 0; --i) {
        fw = 0.0;
        for (int k = 0; k <= jp && k <= jz - i; ++k)
            fw += PIO2[k] * q[i + k];
        fq[jz - i] = fw;
    }
    fw = 0.0;
    for (int i = jz; i >= 0; --i)
        fw += fq[i];
    y[0] = ih == 0 ? fw : -fw;
    fw = fq[0] - fw;
    for (int i = 1; i <= jz; ++i)
        fw += fq[i];
    y[1] = ih == 0 ? fw : -fw;
    return n & 7;
}

// exp, expm1, log.

double real_exp(double x) {
    uint32_t hx = real_high(x);
    int sign = (int)(hx >> 31);
    hx &= 0x7fffffff;
    if (hx >= 0x4086232b) {
        if (x != x) return x;
        if (x > 0x1.62e42fefa39efp+9) return x * 0x1p1023;
        if (x < -0x1.6232bdd7abcd2p+9 && x < -0x1.74910d52d3051p+9) return 0.0;
    }
    double hi, lo;
    int k;
    if (hx > 0x3fd62e42) {
        if (hx >= 0x3ff0a2b2)
            k = (int)(INVLN2 * x + HALF[sign]);
        else
            k = 1 - sign - sign;
        hi = x - (double)k * LN2HI;
        lo = (double)k * LN2LO;
        x = hi - lo;
    } else if (hx > 0x3e300000) {
        k = 0;
        hi = x;
        lo = 0.0;
    } else {
        return 1.0 + x;
    }
    double xx = x * x;
    double c = x - xx * (P1 + xx * (P2 + xx * (P3 + xx * (P4 + xx * P5))));
    double y = 1.0 + (x * c / (2.0 - c) - lo + hi);
    return k == 0 ? y : real_scalbn(y, k);
}

double real_expm1(double x) {
    uint64_t ui = real_bits(x);
    uint32_t hx = (uint32_t)((ui >> 32) & 0x7fffffff);
    int sign = (int)(ui >> 63);
    if (hx >= 0x4043687a) {
        if (x != x) return x;
        if (sign != 0) return -1.0;
        if (x > O_THRESHOLD) return x * 0x1p1023;
    }
    double hi, lo, c, t;
    int k;
    if (hx > 0x3fd62e42) {
        if (hx < 0x3ff0a2b2) {
            if (sign == 0) {
                hi = x - LN2_HI;
                lo = LN2_LO;
                k = 1;
            } else {
                hi = x + LN2_HI;
                lo = -LN2_LO;
                k = -1;
            }
        } else {
            k = (int)(INVLN2 * x + (sign != 0 ? -0.5 : 0.5));
            t = (double)k;
            hi = x - t * LN2_HI;
            lo = t * LN2_LO;
        }
        x = hi - lo;
        c = (hi - x) - lo;
    } else if (hx < 0x3c900000) {
        return x;
    } else {
        c = 0.0;
        k = 0;
    }
    double hfx = 0.5 * x;
    double hxs = x * hfx;
    double r1 = 1.0 + hxs * (Q1 + hxs * (Q2 + hxs * (Q3 + hxs * (Q4 + hxs * Q5))));
    t = 3.0 - r1 * hfx;
    double e = hxs * ((r1 - t) / (6.0 - x * t));
    if (k == 0) return x - (x * e - hxs);
    e = x * (e - c) - c;
    e -= hxs;
    if (k == -1) return 0.5 * (x - e) - 0.5;
    if (k == 1) {
        if (x < -0.25) return -2.0 * (e - (x + 0.5));
        return 1.0 + 2.0 * (x - e);
    }
    double twopk = real_from_bits((uint64_t)(0x3ff + k) << 52);
    if (!(k >= 0 && k <= 56)) {
        double y = x - e + 1.0;
        if (k == 1024)
            y = y * 2.0 * 0x1p1023;
        else
            y = y * twopk;
        return y - 1.0;
    }
    double uf = real_from_bits((uint64_t)(0x3ff - k) << 52);
    if (k < 20) return (x - e + (1.0 - uf)) * twopk;
    return (x - (e + uf) + 1.0) * twopk;
}

double real_log(double x) {
    uint64_t ui = real_bits(x);
    uint32_t hx = (uint32_t)(ui >> 32);
    int k = 0;
    if (hx < 0x00100000 || (hx >> 31) != 0) {
        if ((ui << 1) == 0) return -1.0 / (x * x);
        if (hx >> 31 != 0) return (x - x) / 0.0;
        k -= 54;
        x *= 0x1p54;
        ui = real_bits(x);
        hx = (uint32_t)(ui >> 32);
    } else if (hx >= 0x7ff00000) {
        return x;
    } else if (hx == 0x3ff00000 && (ui << 32) == 0) {
        return 0.0;
    }
    // Reduce x into [sqrt(2)/2, sqrt(2)).
    hx += 0x3ff00000 - 0x3fe6a09e;
    k += (int)(hx >> 20) - 0x3ff;
    hx = (hx & 0x000fffff) + 0x3fe6a09e;
    ui = ((uint64_t)hx << 32) | (ui & 0xffffffff);
    x = real_from_bits(ui);
    double f = x - 1.0;
    double hfsq = 0.5 * f * f;
    double s = f / (2.0 + f);
    double z = s * s;
    double w = z * z;
    double t1 = w * (LG2 + w * (LG4 + w * LG6));
    double t2 = z * (LG1 + w * (LG3 + w * (LG5 + w * LG7)));
    double r = t2 + t1;
    double dk = (double)k;
    return s * (hfsq + r) + dk * LN2_LO - hfsq + f + dk * LN2_HI;
}

// pow, with the sign of the result and the odd-integer test of y.

static double real_pow_with_high(double y, double s, double t1, double t2);

double real_pow(double x, double y) {
    int32_t hx = (int32_t)real_high(x), hy = (int32_t)real_high(y);
    uint32_t lx = real_low(x), ly = real_low(y);
    int32_t ix = hx & 0x7fffffff, iy = hy & 0x7fffffff;
    if (((uint32_t)iy | ly) == 0) return 1.0;
    if (hx == 0x3ff00000 && lx == 0) return 1.0;
    if (ix > 0x7ff00000 || (ix == 0x7ff00000 && lx != 0) || iy > 0x7ff00000 || (iy == 0x7ff00000 && ly != 0))
        return x + y;
    // yisint: 0 when y is not an integer, 1 when it is odd, 2 when it is even.
    int yisint = 0;
    if (hx < 0) {
        if (iy >= 0x43400000) {
            yisint = 2;
        } else if (iy >= 0x3ff00000) {
            int k = (iy >> 20) - 0x3ff;
            if (k > 20) {
                uint32_t j = ly >> (52 - k);
                if ((j << (52 - k)) == ly) yisint = 2 - (int)(j & 1);
            } else if (ly == 0) {
                uint32_t j = (uint32_t)iy >> (20 - k);
                if ((j << (20 - k)) == (uint32_t)iy) yisint = 2 - (int)(j & 1);
            }
        }
    }
    if (ly == 0) {
        if (iy == 0x7ff00000) {
            if ((((uint32_t)ix - 0x3ff00000u) | lx) == 0) return 1.0;
            if (ix >= 0x3ff00000) return hy >= 0 ? y : 0.0;
            return hy >= 0 ? 0.0 : -y;
        }
        if (iy == 0x3ff00000) return hy >= 0 ? x : 1.0 / x;
        if (hy == 0x40000000) return x * x;
        if (hy == 0x3fe00000 && hx >= 0) return __builtin_sqrt(x);
    }
    double ax = __builtin_fabs(x);
    if (lx == 0 && (ix == 0x7ff00000 || ix == 0 || ix == 0x3ff00000)) {
        double z = ax;
        if (hy < 0) z = 1.0 / z;
        if (hx < 0) {
            if (((ix - 0x3ff00000) | yisint) == 0)
                z = (z - z) / (z - z);
            else if (yisint == 1)
                z = -z;
        }
        return z;
    }
    double s = 1.0;
    if (hx < 0) {
        if (yisint == 0) return (x - x) / (x - x);
        if (yisint == 1) s = -1.0;
    }
    double t1, t2;
    if (iy > 0x41e00000) {
        if (iy > 0x43f00000) {
            if (ix <= 0x3fefffff) return hy < 0 ? HUGE * HUGE : TINY * TINY;
            if (ix >= 0x3ff00000) return hy > 0 ? HUGE * HUGE : TINY * TINY;
        }
        if (ix < 0x3fefffff) return hy < 0 ? s * HUGE * HUGE : s * TINY * TINY;
        if (ix > 0x3ff00000) return hy > 0 ? s * HUGE * HUGE : s * TINY * TINY;
        // |1 - x| is tiny: log(x) by x - x^2/2 + x^3/3 - x^4/4.
        double t = ax - 1.0;
        double w = (t * t) * (0.5 - t * (0.3333333333333333333333 - t * 0.25));
        double u = IVLN2_H * t;
        double v = t * IVLN2_L - w * IVLN2;
        t1 = real_with_low(u + v, 0);
        t2 = v - (t1 - u);
    } else {
        int32_t n = 0;
        if (ix < 0x00100000) {
            ax *= TWO53;
            n -= 53;
            ix = (int32_t)real_high(ax);
        }
        n += (ix >> 20) - 0x3ff;
        int32_t j = ix & 0x000fffff;
        ix = j | 0x3ff00000;
        int k;
        if (j <= 0x3988e) {
            k = 0;
        } else if (j < 0xbb67a) {
            k = 1;
        } else {
            k = 0;
            n += 1;
            ix -= 0x00100000;
        }
        ax = real_with_high(ax, (uint32_t)ix);
        double u = ax - BP[k];
        double v = 1.0 / (ax + BP[k]);
        double ss = u * v;
        double s_h = real_with_low(ss, 0);
        double t_h =
            real_with_high(0.0, (((uint32_t)ix >> 1) | 0x20000000) + 0x00080000 + ((uint32_t)k << 18));
        double t_l = ax - (t_h - BP[k]);
        double s_l = v * ((u - s_h * t_h) - s_h * t_l);
        double s2 = ss * ss;
        double r = s2 * s2 * (L1 + s2 * (L2 + s2 * (L3 + s2 * (L4 + s2 * (L5 + s2 * L6)))));
        r += s_l * (s_h + ss);
        s2 = s_h * s_h;
        t_h = real_with_low(3.0 + s2 + r, 0);
        t_l = r - ((t_h - 3.0) - s2);
        u = s_h * t_h;
        v = s_l * t_h + t_l * ss;
        double p_h = real_with_low(u + v, 0);
        double p_l = v - (p_h - u);
        double z_h = CP_H * p_h;
        double z_l = CP_L * p_h + p_l * CP + DP_L[k];
        double t = (double)n;
        t1 = real_with_low(((z_h + z_l) + DP_H[k]) + t, 0);
        t2 = z_l - (((t1 - t) - DP_H[k]) - z_h);
    }
    return real_pow_with_high(y, s, t1, t2);
}

// The rest of pow, once log2(|x|) is known as t1 + t2.
static double real_pow_with_high(double y, double s, double t1, double t2) {
    double y1 = real_with_low(y, 0);
    double p_l = (y - y1) * t1 + y * t2;
    double p_h = y1 * t1;
    double z = p_l + p_h;
    int32_t j = (int32_t)(real_bits(z) >> 32);
    int32_t i = (int32_t)real_bits(z);
    if (j >= 0x40900000) {
        if ((((uint32_t)j - 0x40900000u) | (uint32_t)i) != 0) return s * HUGE * HUGE;
        if (p_l + OVT > z - p_h) return s * HUGE * HUGE;
    } else if ((j & 0x7fffffff) >= 0x4090cc00) {
        if ((((uint32_t)j - 0xc090cc00u) | (uint32_t)i) != 0) return s * TINY * TINY;
        if (p_l <= z - p_h) return s * TINY * TINY;
    }
    // Split off the integer part n of z, then 2^n times 2^(z - n).
    int32_t ii = j & 0x7fffffff;
    int k = (ii >> 20) - 0x3ff;
    int32_t n = 0;
    if (ii > 0x3fe00000) {
        n = (int32_t)((uint32_t)j + (0x00100000u >> (k + 1)));
        k = ((n & 0x7fffffff) >> 20) - 0x3ff;
        double t = real_with_high(0.0, (uint32_t)n & ~(0x000fffffu >> k));
        n = ((n & 0x000fffff) | 0x00100000) >> (20 - k);
        if (j < 0) n = -n;
        p_h -= t;
    }
    double t = real_with_low(p_l + p_h, 0);
    double u = t * LG2_H;
    double v = (p_l - (t - p_h)) * POW_LG2 + t * LG2_L;
    z = u + v;
    double w = v - (z - u);
    t = z * z;
    double t1b = z - t * (P1 + t * (P2 + t * (P3 + t * (P4 + t * P5))));
    double r = (z * t1b) / (t1b - 2.0) - (w + z * w);
    z = 1.0 - (r - z);
    j = (int32_t)real_high(z);
    j = (int32_t)((uint32_t)j + ((uint32_t)n << 20));
    if ((j >> 20) <= 0)
        z = real_scalbn(z, n);
    else
        z = real_with_high(z, (uint32_t)j);
    return s * z;
}

// atan, atan2, hypot.

static double real_atan(double x) {
    uint64_t bits = real_bits(x);
    uint32_t ix = (uint32_t)(bits >> 32);
    uint32_t sign = ix >> 31;
    ix &= 0x7fffffff;
    if (ix >= 0x44100000) {
        if (x != x) return x;
        double z = ATANHI[3] + 0x1p-120;
        return sign != 0 ? -z : z;
    }
    int id;
    if (ix < 0x3fdc0000) {
        if (ix < 0x3e400000) return x;
        id = -1;
    } else {
        x = __builtin_fabs(x);
        if (ix < 0x3ff30000) {
            if (ix < 0x3fe60000) {
                x = (2.0 * x - 1.0) / (2.0 + x);
                id = 0;
            } else {
                x = (x - 1.0) / (x + 1.0);
                id = 1;
            }
        } else if (ix < 0x40038000) {
            x = (x - 1.5) / (1.0 + 1.5 * x);
            id = 2;
        } else {
            x = -1.0 / x;
            id = 3;
        }
    }
    double z = x * x;
    double w = z * z;
    // The even and odd terms of the series, summed separately.
    double s1 = z * (AT[0] + w * (AT[2] + w * (AT[4] + w * (AT[6] + w * (AT[8] + w * AT[10])))));
    double s2 = w * (AT[1] + w * (AT[3] + w * (AT[5] + w * (AT[7] + w * AT[9]))));
    if (id < 0) return x - x * (s1 + s2);
    z = ATANHI[id] - (x * (s1 + s2) - ATANLO[id] - x);
    return sign != 0 ? -z : z;
}

double real_atan2(double y, double x) {
    if (x != x || y != y) return x + y;
    uint32_t ix = (uint32_t)(real_bits(x) >> 32);
    uint32_t lx = real_low(x);
    uint32_t iy = (uint32_t)(real_bits(y) >> 32);
    uint32_t ly = real_low(y);
    if (((ix - 0x3ff00000u) | lx) == 0) return real_atan(y);
    // m = 2*sign(x) + sign(y)
    uint32_t m = ((iy >> 31) & 1) | ((ix >> 30) & 2);
    ix &= 0x7fffffff;
    iy &= 0x7fffffff;
    if ((iy | ly) == 0) {
        switch (m) {
        case 0:
        case 1: return y;
        case 2: return PI;
        default: return -PI;
        }
    }
    if ((ix | lx) == 0) return (m & 1) != 0 ? -PI / 2.0 : PI / 2.0;
    if (ix == 0x7ff00000) {
        if (iy == 0x7ff00000) {
            switch (m) {
            case 0: return PI / 4.0;
            case 1: return -PI / 4.0;
            case 2: return 3.0 * PI / 4.0;
            default: return -3.0 * PI / 4.0;
            }
        }
        switch (m) {
        case 0: return 0.0;
        case 1: return -0.0;
        case 2: return PI;
        default: return -PI;
        }
    }
    // |y/x| > 2^64
    if (ix + (64u << 20) < iy || iy == 0x7ff00000) return (m & 1) != 0 ? -PI / 2.0 : PI / 2.0;
    double z;
    if ((m & 2) != 0 && iy + (64u << 20) < ix)
        z = 0.0;
    else
        z = real_atan(__builtin_fabs(y / x));
    switch (m) {
    case 0: return z;
    case 1: return -z;
    case 2: return PI - (z - PI_LO);
    default: return (z - PI_LO) - PI;
    }
}

static double real_sq_hi(double x, double *lo) {
    double xc = x * SPLIT;
    double xh = x - xc + xc;
    double xl = x - xh;
    double hi = x * x;
    *lo = xh * xh - hi + 2.0 * xh * xl + xl * xl;
    return hi;
}

double real_hypot(double x, double y) {
    const double big = 0x1p700, small = 0x1p-700;
    uint64_t uxi = real_bits(x) & (~0ull >> 1);
    uint64_t uyi = real_bits(y) & (~0ull >> 1);
    if (uxi < uyi) {
        uint64_t t = uxi;
        uxi = uyi;
        uyi = t;
    }
    int64_t ex = (int64_t)(uxi >> 52);
    int64_t ey = (int64_t)(uyi >> 52);
    x = real_from_bits(uxi);
    y = real_from_bits(uyi);
    if (ey == 0x7ff) return y;
    if (ex == 0x7ff || uyi == 0) return x;
    if (ex - ey > 64) return x + y;
    double z = 1.0;
    if (ex > 0x3ff + 510) {
        z = big;
        x *= small;
        y *= small;
    } else if (ey < 0x3ff - 450) {
        z = small;
        x *= big;
        y *= big;
    }
    double lx, ly;
    double hx = real_sq_hi(x, &lx);
    double hy = real_sq_hi(y, &ly);
    return z * __builtin_sqrt(ly + lx + hy + hx);
}

// cbrt, after core-math's binary64 cbrt as libm 0.2.16 ports it, rounding to nearest.

double real_cbrt(double x) {
    static const double escale[3] = {1.0, 0x1.428a2f98d728bp+0, 0x1.965fea53d6e3dp+0};
    static const double poly[4] = {0x1.1b0babccfef9cp-1, 0x1.2c9a3e94d1da5p-1, -0x1.4dc30b1a1ddbap-3,
                                   0x1.7a8d3e4ec9b07p-6};
    const double u0 = 0x1.5555555555555p-2, u1 = 0x1.c71c71c71c71cp-3;
    const double rsc[6] = {1.0, -1.0, 0.5, -0.5, 0.25, -0.25};
    const double off = 0x1p-53;
    uint64_t hx = real_bits(x);
    uint64_t mant = hx & 0x000fffffffffffffull;
    uint64_t sign = hx >> 63;
    uint32_t e = (uint32_t)(hx >> 52) & 0x7ff;
    if (((e + 1) & 0x7ff) < 2) {
        uint64_t ix = hx & ~(1ull << 63);
        // Zero, infinity and NaN return x + x, which keeps a signaling NaN's exception.
        if (e == 0x7ff || ix == 0) return x + x;
        // Subnormal: normalize the significand.
        uint32_t nz = (uint32_t)__builtin_clzll(ix) - 11;
        mant <<= nz;
        mant &= 0x000fffffffffffffull;
        e -= nz - 1;
    }
    e += 3072;
    uint64_t cvt1 = mant | (0x3ffull << 52);
    uint64_t cvt5 = cvt1;
    uint32_t et = e / 3;
    uint32_t it = e % 3;
    // 2^(3k+it) <= x < 2^(3k+it+1), with 0 <= it <= 2.
    cvt5 += (uint64_t)it << 52;
    cvt5 |= sign << 63;
    double zz = real_from_bits(cvt5);
    uint64_t cvt2 = real_bits(escale[it]) | (sign << 63);
    double z = real_from_bits(cvt1);
    // cbrt(zz) = cbrt(z) * 2^(it/3) with 1 <= z < 2.
    double r = 1.0 / z;
    double rr = r * rsc[(it << 1) | (uint32_t)sign];
    double z2 = z * z;
    double c0 = poly[0] + z * poly[1];
    double c2 = poly[2] + z * poly[3];
    double y = c0 + z2 * c2;
    double y2 = y * y;
    // One cubic Newton step on f(y) = 1 - z/y^3.
    double h = y2 * (y * r) - 1.0;
    y -= (h * y) * (u0 - u1 * h);
    y *= real_from_bits(cvt2);
    // A linear Newton step with y^2 and y^3 in double-double form.
    y2 = y * y;
    double y2l = real_product_error(y, y, y2);
    double y3 = y2 * y;
    double y3l = real_product_error(y, y2, y3) + y * y2l;
    h = ((y3 - zz) + y3l) * rr;
    double dy = h * (y * u0);
    double y1 = y - dy;
    dy = (y - y1) - dy;
    double ady = __builtin_fabs(dy);
    double ady0 = __builtin_fabs(ady - off);
    double ady1 = __builtin_fabs(ady - (0x1p-52 + off));
    if (ady0 < 0x1p-75 || ady1 < 0x1p-75) {
        y2 = y1 * y1;
        y2l = real_product_error(y1, y1, y2);
        y3 = y2 * y1;
        y3l = real_product_error(y1, y2, y3) + y1 * y2l;
        h = ((y3 - zz) + y3l) * rr;
        dy = h * (y1 * u0);
        y = y1 - dy;
        dy = (y1 - y) - dy;
        y1 = y;
        ady = __builtin_fabs(dy);
        ady0 = __builtin_fabs(ady - off);
        ady1 = __builtin_fabs(ady - (0x1p-52 + off));
        if (ady0 < 0x1p-98 || ady1 < 0x1p-98) {
            double azz = __builtin_fabs(zz);
            if (azz == 0x1.9b78223aa307cp+1) y1 = __builtin_copysign(0x1.79d15d0e8d59cp+0, zz);
            if (azz == 0x1.a202bfc89ddffp+2) y1 = __builtin_copysign(0x1.de87aa837820fp+0, zz);
        }
    }
    uint64_t cvt3 = real_bits(y1);
    cvt3 += (uint64_t)(uint32_t)(et - 342u - 1023u) << 52;
    uint64_t m0 = cvt3 << 30;
    uint64_t m1 = m0 >> 63;
    if ((m0 ^ m1) <= (1ull << 30)) {
        uint64_t cvt4 = (real_bits(y1) + (164ull << 15)) & 0xffffffffffff0000ull;
        if (__builtin_fabs((real_from_bits(cvt4) - y1) - dy) < 0x1p-60 || __builtin_fabs(zz) == 1.0)
            cvt3 = (cvt3 + (1ull << 15)) & 0xffffffffffff0000ull;
    }
    return real_from_bits(cvt3);
}
